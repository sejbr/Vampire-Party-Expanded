#include "../src/network.cpp"
#include <cassert>
#include <cstdio>

namespace vp {
// Offline fixtures. The only native lookup executed is mapped to localPeer.
uintptr_t base;
int seats = 4;
bool failResize;
int capacity() { return seats; }
int preference() { return 4; }
void setCapacity(int n) { if (!failResize) seats = n; }
void registerHook(Rva, O, O*) {}
void patch(Rva, uint8_t, uint8_t) {}
void limitByte(Rva, uint8_t, int) {}
void put(O o, int off, O p) { at<O>(o, off) = p; }
O front() { return nullptr; }

using Block = std::array<uint64_t, 40>;
using Bytes = std::vector<uint8_t>;
Bytes decoded;
O newArray(O, int size) {
    decoded.assign(0x20 + size, 0);
    at<int>(decoded.data(), 0x18) = size;
    return decoded.data();
}
Block oldSlots, newSlots;
std::array<Block, 8> slotObjects;
int initialized;
O construct(O) {
    O slot = slotObjects[initialized++].data();
    at<int>(slot, 0x10) = 1; // CPU
    return slot;
}
O resize(O src, int size, int stride, bool refs) {
    assert(stride == 8 && refs);
    O dest = newSlots.data();
    at<int>(dest, 0x18) = size;
    for (int i = 0; i < std::min(len(src), size); ++i) setItem(dest, i, item(src, i));
    return dest;
}
void initRoom(O room, O) {
    initialized = 0;
    O slots = oldSlots.data();
    at<int>(slots, 0x18) = 4;
    for (int i = 0; i < 4; ++i) setItem(slots, i, construct(nullptr));
    put(room, roomSlots, slots);
}

Bytes packet(int count, int split = 0, bool teamsEnabled = false, bool isPublic = false) {
    Bytes b{uint8_t(0x80 | (split << 4) | count), 0};
    auto addText = [&](const char* s) {
        if (!s) { b.push_back(0); return; }
        const auto n = std::strlen(s);
        b.insert(b.end(), {1, uint8_t(n), 0, 0, 0});
        b.insert(b.end(), s, s + n);
    };
    addText("R00M");
    b.push_back(0);
    addText("Arena 2");
    b.insert(b.end(), {3, 1, 1, uint8_t(teamsEnabled), 1, 0, 0, 0, 255});
    for (int i = 0; i < 8; ++i) {
        addText(i < count ? "Player" : nullptr);
        b.insert(b.end(), {uint8_t(i), 0, 0, 0});
    }
    b.push_back(2);
    addText("Secret");
    addText("Yard");
    for (int i = 0; i < count; ++i) {
        b.insert(b.end(), {0, uint8_t(i), 0});
        addText("Hero");
        addText("Weapon");
        b.insert(b.end(), {0, 15, 0});
    }
    if (isPublic) b.push_back(1);
    return b;
}

void checkFormat(int n) {
    auto b = packet(n);
    assert(announcedCapacity(b.data(), b.size()) == n);
    for (size_t i = 0; i < b.size(); ++i)
        assert(!announcedCapacity(b.data(), i));
    b[0] = 4; // stock room format
    assert(!announcedCapacity(b.data(), b.size()));
    b[0] = uint8_t(0x40 + n); // protocol 110
    assert(!announcedCapacity(b.data(), b.size()));
    b[0] = 0xF1;
    assert(!announcedCapacity(b.data(), b.size()));
    b[0] = uint8_t(0x80 + n);
    b[6] = 0xFF; // invalid room code length
    assert(!announcedCapacity(b.data(), b.size()));
    b[6] = 0;
    b.push_back(0);
    assert(!announcedCapacity(b.data(), b.size()));
    b.back() = 1;
    assert(announcedCapacity(b.data(), b.size()) == n);
    b.back() = 2;
    assert(!announcedCapacity(b.data(), b.size()));
    b.back() = 1;
    b.push_back(1);
    assert(!announcedCapacity(b.data(), b.size()));
}

void checkCodec(int n) {
    setCapacity(n);
    assert(protocol == 112);
    writeRoom = [](O bytes, O) { return bytes; };
    readRoom = [](O bytes, O) { return bytes; };
    for (bool scaling : {false,true}) for (bool isPublic : {false, true}) for (bool enabled : {false, true}) {
        for (int desired = 0; desired <= 7; ++desired) {
            auto wire = packet(n, desired, enabled, isPublic);
            if(!scaling) wire[0]+=7;
            mapScale::enabled=scaling;
            Bytes data(0x20 + wire.size());
            O buffer = data.data();
            at<int>(buffer, 0x18) = int(wire.size());
            std::memcpy(&item<uint8_t>(buffer, 0), wire.data(), wire.size());
            item<uint8_t>(buffer, 0) = 4;
            team::requested = desired;
            assert(onWriteRoom(buffer, nullptr) == buffer);
            assert(std::memcmp(&item<uint8_t>(buffer, 0), wire.data(), wire.size()) == 0);
            // Reading an edit must preserve the team's host setting. Verify
            // that the native copy retains all fields including teamsEnabled.
            const int host = (desired + 1) % 8;
            team::requested = host;
            mapScale::enabled=!scaling;
            O copy = onReadRoom(buffer, nullptr);
            assert(copy && copy != buffer && item<uint8_t>(copy, 0) == 4);
            assert(std::memcmp(&item<uint8_t>(copy, 1), wire.data() + 1, wire.size() - 1) == 0);
            assert(team::requested == host && item<uint8_t>(buffer, 0) == wire[0]);
            assert(mapScale::enabled==!scaling);
            setCapacity(n == 2 ? 3 : 2);
            assert(!onReadRoom(buffer, nullptr));
            setCapacity(n);
        }
    }
}

void checkSeats(int n) {
    Block room{}, names{}, proposal{}, requestedSlots{}, extraDevice{};
    setCapacity(n);
    roomCtor = initRoom;
    onRoomCtor(room.data(), nullptr);
    O slots = obj(room.data(), roomSlots);
    assert(len(slots) == n);
    at<int>(names.data(), 0x18) = 8;
    put(room.data(), roomNames, names.data());
    at<int>(requestedSlots.data(), 0x18) = n;
    put(proposal.data(), roomSlots, requestedSlots.data());
    for (int i = 0; i < n; ++i) {
        O slot = item(slots, i);
        assert(slot && at<int>(slot, 0x10) == 1);
        setItem(names.data(), i, &n);
        setItem(requestedSlots.data(), i, slot);
        at<int>(slot, 0x10) = 0;
        at<int>(slot, 0x14) = i;
    }
    assert(Seats(room.data()).total == n);
    applyEdit = [](O, O, int, O) { return true; };
    assert(onApplyEdit(room.data(), proposal.data(), n - 1, nullptr));
    assert(!onApplyEdit(room.data(), proposal.data(), n, nullptr));
    assert(!onApplyEdit(room.data(), proposal.data(), 0, nullptr));
    at<int>(item(slots, 0), 0x10) = 1;
    assert(Seats(room.data()).total == n); // unseated host keeps a reservation
    at<int>(extraDevice.data(), 0x14) = n - 1;
    setItem(requestedSlots.data(), 0, extraDevice.data());
    assert(!onApplyEdit(room.data(), proposal.data(), n - 1, nullptr));
    if (n > 2) {
        setItem(names.data(), 1, nullptr);
        at<int>(item(slots, 1), 0x10) = 1;
        assert(Seats(room.data()).total == n - 1);
        assert(onApplyEdit(room.data(), proposal.data(), n - 1, nullptr));
    }
}

uint64_t localPeer(O, O) { return 9; }
int applied;
void checkGuest(int n, bool scaling) {
    mapScale::saved=mapScale::enabled=!scaling;
    team::requested = team::saved = 3;
    auto b = packet(n, 7, true);
    if(!scaling) b[0]+=7;
    Bytes buffer(b.size() + 0x20, 0);
    std::memcpy(buffer.data() + 0x20, b.data(), b.size());
    at<int>(buffer.data(), 0x18) = int(b.size());
    Block session{}, members{};
    at<int>(members.data(), 0x18) = n;
    for (int i = 0; i < n; ++i)
        item<Member>(members.data(), i) = {i == n - 1 ? 9u : unsigned(i + 1), i, 1};
    Message msg{members.data(), buffer.data()};
    base = uintptr_t(&localPeer) - addr::NetSession_get_LocalPeer;
    applyRoom = [](O, Message*, O) { ++applied; };
    exitRoom = [](O, O, bool, O) {};
    applied = 0;
    setCapacity(n == 2 ? 3 : 2);
    auto receive = [&]() { onApplyRoom(session.data(), &msg, nullptr); };
    at<uint64_t>(session.data(), sessionHost) = 1;
    roomThread = false;
    receive();
    assert(!applied && capacity() != n && team::requested == 3);
    roomThread = true;
    at<uint64_t>(session.data(), sessionHost) = 9;
    receive();
    assert(!applied && capacity() != n && team::requested == 3);
    at<uint64_t>(session.data(), sessionHost) = 1;
    failResize = true;
    receive();
    assert(!applied && team::requested == 3);
    failResize = false;
    assert(mapScale::enabled==!scaling);
    receive();
    assert(applied == 1 && capacity() == n);
    assert(mapScale::enabled==scaling && mapScale::saved==!scaling);
    assert(team::requested == 7 && team::split(n) == n - 1);
    put(session.data(), sessionState, buffer.data());
    // The host can change the split after joining, including back to Auto.
    for (int desired = 6; desired >= 0; --desired) {
        buffer[0x20] = uint8_t(0x80 | (desired << 4) | (n+(scaling?0:7)));
        receive();
        assert(applied == 8 - desired && team::requested == desired);
        assert(team::split(n) == (desired ? std::min(n - 1, desired) : (n + 1) / 2));
        assert(team::saved == 3);
    }
    buffer[0x20] = uint8_t(0x40 | n); // old format must not change the active split
    receive();
    assert(applied == 8 && team::requested == 0);
    buffer[0x20] = uint8_t(0x90 | n);
    item<Member>(members.data(), 1).index = 0;
    receive();
    assert(applied == 8 && team::requested == 0);
    item<Member>(members.data(), 1).index = 1;
    setCapacity(n == 2 ? 3 : 2);
    receive();
    assert(applied == 8 && team::requested == 0);
    setCapacity(n);
    onExitRoom(nullptr, nullptr, false, nullptr);
    assert(capacity() == preference());
    assert(mapScale::enabled==!scaling && mapScale::saved==!scaling);
    assert(team::requested == 3 && team::saved == 3);
}
}

int main() {
    for (int n = 2; n <= 8; ++n) {
        vp::checkFormat(n);
        vp::checkCodec(n);
        vp::checkSeats(n);
        vp::checkGuest(n,true);
        vp::checkGuest(n,false);
    }
    puts("Public and private room formats, team splits, guest capacity, member reservations and leave passed for 2..8");
}
