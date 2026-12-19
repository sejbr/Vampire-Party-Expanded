#include "vp.hpp"
#include "teams.hpp"

namespace vp {
namespace {
// Build 27531002. Keep the roster indexed by connection ID separate from
// the array of playable seats. One connection may own several seats.
constexpr int maxMembers = 8;
const int& roomNames = addr::RoomState_names, &roomSlots = addr::RoomState_slots;
const int& online = addr::FrontEnd_online, &localMember = addr::FrontEnd_localIndex, &currentRoom = addr::FrontEnd_room;
const int& sessionHost = addr::NetSession_HostPeer, &sessionState = addr::NetSession_RoomState;
constexpr uint8_t protocol = 112; // Expanded rooms with host map and team settings.
constexpr uint8_t nativeFormat = 4;
constexpr uint8_t roomTag = 0x80;
// Seven possible capacities fit twice in the low nibble. 2..8 retain
// scaling, 9..15 mean original size at capacities 2..8. 0 and 1 are invalid.
constexpr int scaleOffBias=maxMembers-1;
constexpr bool hasScaling(uint8_t tag) { return (tag&15)<=maxMembers; }

struct Member { uint64_t peer; int index, localPlayers; };
struct Message { O members, state; };
static_assert(sizeof(Member) == 16 && sizeof(Message) == 16);

void (*roomCtor)(O, O);
O (*writeRoom)(O, O);
O (*readRoom)(O, O);
bool (*applyEdit)(O, O, int, O);
void (*join)(O, O, int, O);
void (*addMember)(O, uint64_t, int, O);
void (*applyRoom)(O, Message*, O);
void (*begin)(O, O, uint64_t, O, int, O);
void (*exitRoom)(O, O, bool, O);
thread_local bool roomThread;

void onRoomCtor(O room, O method) {
    roomCtor(room, method);
    // The original constructor initializes indices 0..3 explicitly. Resize
    // afterwards so a two-seat room works as well as an eight-seat one.
    O old = obj(room, roomSlots);
    const int count = capacity();
    if (len(old) == count) return;
    O slots = resize(old, count);
    for (int i = len(old); i < count; ++i)
        setItem(slots, i, construct(item(old, 0)));
    put(room, roomSlots, slots);
}

// Check the variable-length portions before adopting a new host setting.
// NetWriter encodes each nullable string as a presence flag, then a
// little-endian 32-bit byte count and UTF-8 bytes when present.
int announcedCapacity(const uint8_t* bytes, size_t size) {
    if (!bytes || size < 2 || !(bytes[0] & roomTag)) return 0;
    const int n = (bytes[0]&15) - (hasScaling(bytes[0])?0:scaleOffBias);
    if (n < 2 || n > maxMembers) return 0;
    size_t pos = 2; // format, mode
    auto skip = [&](size_t count) {
        if (count > size - pos) return false;
        pos += count;
        return true;
    };
    auto stringField = [&]() {
        if (!skip(1)) return false;
        if (!bytes[pos - 1]) return true;
        if (!skip(4)) return false;
        uint32_t length;
        std::memcpy(&length, bytes + pos - 4, sizeof(length));
        return skip(length);
    };
    // code, page, arena, rounds, difficulty, timer, teams, sequence, back holders
    if (!stringField() || !skip(1) || !stringField() || !skip(9)) return 0;
    for (int i = 0; i < maxMembers; ++i)
        if (!stringField() || !skip(4)) return 0; // name and acknowledgement
    if (!skip(1)) return 0;
    const int locked = bytes[pos - 1];
    for (int i = 0; i < locked; ++i) if (!stringField()) return 0;
    for (int i = 0; i < n; ++i) {
        if (!skip(3)) return 0; // kind, owner, local device
        if (bytes[pos - 3] > 2 || (bytes[pos - 3] == 0 && bytes[pos - 2] >= n)) return 0;
        if (!stringField() || !stringField() || !skip(3)) return 0;
    }
    // Since 1.0.7, ToBytes appends a single true flag for public rooms.
    // Private rooms still end immediately after the final slot.
    if (pos == size) return n;
    return size - pos == 1 && bytes[pos] == 1 ? n : 0;
}

// Bit 7 identifies this format. Bits 4..6 hold the desired size of team A
// (zero means automatic). Bits 0..3 hold capacity and scaling. Keep the requested value
// even while fewer players are seated. The native teams flag still controls
// whether the game uses teams at all.
O onWriteRoom(O room, O method) {
    O bytes = writeRoom(room, method);
    if (len(bytes) > 0) {
        const int requested = std::clamp(team::requested, 0, 7);
        const int roomSize=capacity()+(mapScale::enabled?0:scaleOffBias);
        item<uint8_t>(bytes, 0) = uint8_t(roomTag | (requested << 4) | roomSize);
    }
    return bytes;
}

O onReadRoom(O bytes, O method) {
    const int size = len(bytes);
    if (size < 2 || announcedCapacity(&item<uint8_t>(bytes, 0), size) != capacity()) return nullptr;
    // NetSession retains the tagged bytes. Present a private copy to the
    // native reader, which expects format 4. Client proposals are read here
    // too, so adopting a split here would let a guest override the host.
    O copy = newArray(bytes, size);
    if (!copy) return nullptr;
    item<uint8_t>(copy, 0) = nativeFormat;
    std::memcpy(&item<uint8_t>(copy, 1), &item<uint8_t>(bytes, 1), size_t(size - 1));
    return readRoom(copy, method);
}

void onBegin(O onlineRoom, O transport, uint64_t host, O code, int mode, O method) {
    // OnlineRoom.Begin and its Unity Update/Poll callbacks run on the game
    // thread. Never resize FrontEnd in a transport callback on another thread.
    roomThread = true;
    begin(onlineRoom, transport, host, code, mode, method);
}

void onApplyRoom(O session, Message* message, O method) {
    // Dispatch reaches ApplyRoom only for a host message on a client.
    // RoomEdit proposals follow a separate path and never set room settings.
    if (!roomThread || !message || len(message->state) < 2) return;
    const uint64_t local = fn<uint64_t (*)(O, O)>(addr::NetSession_get_LocalPeer)(session, nullptr);
    const uint64_t host = at<uint64_t>(session, sessionHost);
    if (host == local) return;
    const int n = announcedCapacity(&item<uint8_t>(message->state, 0), len(message->state));
    if (!n || len(message->members) > n) return;
    bool foundLocal = false, foundHost = false;
    unsigned seen = 0;
    for (int i = 0; i < len(message->members); ++i) {
        const auto& m = item<Member>(message->members, i);
        if (m.index < 0 || m.index >= n || (seen & (1u << m.index))) return;
        seen |= 1u << m.index;
        if (m.peer == local && m.index != 0) foundLocal = true;
        if (m.peer == host && m.index == 0) foundHost = true;
    }
    if (!foundLocal || !foundHost) return;
    // Freeze the size after the first valid room snapshot, including during
    // rematches. The original handler deserializes immediately in OnRoom.
    if (capacity() != n) {
        if (len(obj(session, sessionState))) return;
        setCapacity(n);
        if (capacity() != n) return; // the menu may have rolled back the resize
    }
    const auto tag=item<uint8_t>(message->state,0);
    team::requested = (tag >> 4) & 7;
    mapScale::enabled=hasScaling(tag);
    applyRoom(session, message, method);
}

// ExitRoom is shared by Leave, disconnects, invitations and quick play.
void onExitRoom(O onlineRoom, O message, bool flag, O method) {
    exitRoom(onlineRoom, message, flag, method);
    if (!roomThread) return;
    roomThread = false;
    team::requested = team::saved;
    mapScale::enabled=mapScale::saved;
    if (capacity() != preference()) setCapacity(preference());
}

// Reserve a first seat for each connected member, including those still
// picking a device. CPU and disabled seats are replaceable on the setup page.
// Count additional devices by owner rather than assuming one per Steam ID.
struct Seats {
    int total = 0;
    std::array<int, maxMembers> human{};
    explicit Seats(O room) {
        O slots = obj(room, roomSlots), names = obj(room, roomNames);
        for (int i = 0; i < len(slots); ++i) {
            O slot = item(slots, i);
            if (!slot || at<int>(slot, 0x10) != 0) continue;
            int owner = at<int>(slot, 0x14);
            if (owner >= 0 && owner < maxMembers) ++human[owner];
        }
        for (int i = 0; i < maxMembers; ++i)
            total += std::max(human[i], int(i < len(names) && item(names, i) != nullptr));
    }
};

void onAddMember(O session, uint64_t peer, int players, O method) {
    // Dispatch already checks the protocol, member limit and joinability.
    // A group of local players can fill the room before the member limit.
    O room = obj(front(), currentRoom);
    if (players < 1 || players > capacity() - Seats(room).total) {
        // Same reliable Send<LeaveMessage>(Full) as the game uses in Dispatch.
        // Its generic method info has already been resolved in Dispatch.
        using SendLeave = void (*)(O, uint64_t, uint8_t, bool, O);
        fn<SendLeave>(addr::NetSession_SendLeave)(session, peer, 1, true, *fn<O*>(addr::NetSession_SendLeave_info));
        return;
    }
    addMember(session, peer, players, method);
}

void onJoin(O fe, O device, int slot, O method) {
    if (at<bool>(fe, online) && obj(fe, currentRoom)) {
        const int member = at<int>(fe, localMember);
        if (member < 0 || member >= capacity()) return;
        // Capture includes joins made earlier in this frame, before SyncRoom.
        O snapshot = fn<O (*)(O, O)>(addr::FrontEnd_Capture)(fe, nullptr);
        Seats seats(snapshot);
        if (seats.human[member] && seats.total >= capacity()) return;
    }
    join(fe, device, slot, method);
}

bool onApplyEdit(O room, O proposal, int member, O method) {
    const int count = capacity();
    O slots = obj(proposal, roomSlots);
    if (member < 1 || member >= count || len(slots) != count ||
        len(obj(room, roomSlots)) != count) return false;
    const Seats current(room), requested(proposal);
    const int previous = std::max(1, current.human[member]);
    if (current.total - previous + requested.human[member] > count) return false;
    // Preserve the game's own per-slot ownership, page and sequence checks.
    return applyEdit(room, proposal, member, method);
}
} // namespace

void installNetwork() {
    // Steam discovery, the Hello handshake and its host-side check must
    // agree even for four-seat games. Vanilla does not read eight name records.
    patch(addr::RoomCode_VersionString_site1, addr::nativeProtocol, protocol);
    patch(addr::NetSession_OnConnected_site1, addr::nativeProtocol, protocol);
    patch(addr::NetSession_Dispatch_site1, addr::nativeProtocol, protocol);
    limitByte(addr::SteamRooms_RollCodeCallback_site1, 4);       // SteamRooms.RollCode -> CreateLobby
    limitByte(addr::NetSession_Dispatch_site2, 4);       // NetSession.Dispatch member count
    limitByte(addr::RoomState_Apply_site1, 2, -2);   // RoomState.Apply: member - 1 <= count - 2
    patch(addr::OnlineRoom_Names_site1, 4, maxMembers); // OnlineRoom.Names
    // CheckConnections indexes links by peer ID, even when some of the
    // original four peers have left. Reserve one entry per possible ID.
    if(addr::connectionLinks) patch(addr::LockstepInput_links,4,maxMembers);
    patch(addr::RoomState_ctor_site1, 4, maxMembers); // RoomState names
    patch(addr::RoomState_ctor_site2, 4, maxMembers); // RoomState acknowledgements
    patch(addr::RoomState_ToBytes_site1, 4, maxMembers); // RoomState.ToBytes roster
    patch(addr::RoomState_FromBytes_site1, 4, maxMembers); // RoomState.FromBytes roster
    hook(addr::RoomState_ToBytes, onWriteRoom, writeRoom);
    hook(addr::RoomState_FromBytes, onReadRoom, readRoom);
    hook(addr::RoomState_ctor, onRoomCtor, roomCtor);
    hook(addr::RoomState_Apply, onApplyEdit, applyEdit);
    hook(addr::FrontEnd_Join, onJoin, join);
    hook(addr::NetSession_AddMember, onAddMember, addMember);
    hook(addr::NetSession_ApplyRoom, onApplyRoom, applyRoom);
    hook(addr::OnlineRoom_Begin, onBegin, begin);
    hook(addr::OnlineRoom_ExitRoom, onExitRoom, exitRoom);
}
} // namespace vp
