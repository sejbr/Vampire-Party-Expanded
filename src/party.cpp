#include "teams.hpp"

namespace vp {
namespace {
// FrontEnd fields, build 27518159. Sizes here are IL2CPP array element sizes,
// not the size of the reference in FrontEnd.
constexpr int handSet = 0x90, holding = 0xA8, heldBy = 0xB0, menuDevice = 0x110;
constexpr int slotHands = 0x138, arenaVote = 0x298, party = 0x360;
constexpr int page = 0x3A8, previousPage = 0x3AC;
constexpr int partySlots = 0x10, partyTeams = 0x20;
enum class Kind { value, reference, index };
struct SeatArray { int offset, stride; Kind kind = Kind::value; };
constexpr SeatArray seatArrays[] = {
    {0x88, 8}, {handSet, 1}, {0x98, 1}, {0xA0, 1}, // hand positions, set, overTile, overLocked
    {holding, 4, Kind::index}, {heldBy, 4, Kind::index}, {0xB8, 4, Kind::index},
    {0xC0, 1}, {0xC8, 1}, {0xD0, 1},               // fighter, weapon and arena placed
    {0xD8, 8, Kind::reference},                     // visible cards
    {menuDevice, 8, Kind::reference}, {0x118, 4}, {0x120, 4, Kind::index},
    {0x1F8, 12},                                    // Nullable<Vector2> remoteHand
    {0x230, 1}, {0x238, 8}, {0x240, 4}, {0x248, 1}, // chip state
    {0x250, 1}, {0x258, 4}, {0x260, 8, Kind::reference}, // previous lock, kind, weapon
    {0x268, 4}, {0x270, 4}, {0x278, 4},             // animation start times
    {arenaVote, 4, Kind::index}
};

using Action = void (*)(O, O);
Action resetSlots, showFighterSelect;
O (*keepMenuHands)(O, O);
int (*originalTeam)(O,int,O);

void clearExtraVotes(O fe) {
    // Both methods explicitly write votes 0..3, including in two-seat rooms.
    O votes = obj(fe, arenaVote);
    for (int i = 4; i < len(votes); ++i) item<int>(votes, i) = -1;
}

void onReset(O fe, O method) {
    clearExtraVotes(fe);
    resetSlots(fe, method);
}
void onShowFighters(O fe, O method) {
    clearExtraVotes(fe);
    showFighterSelect(fe, method);
}

O onKeepHands(O fe, O method) {
    // Only the menu-to-menu branch of KeepMenuHands is unrolled. The other
    // branches move devices between slots and must retain the game's ownership rules.
    const int next = at<int>(fe, page);
    const int count = capacity();
    if (count == 4 || (next >= 4 && next <= 6) ||
        at<int>(fe, previousPage) == 0 || at<bool>(fe, slotHands))
        return keepMenuHands(fe, method);
    O placed = obj(fe, handSet), devices = obj(fe, menuDevice);
    O keep = newArray(placed, count);
    for (int i = 0; i < count; ++i)
        item<bool>(keep, i) = item<bool>(placed, i) && item(devices, i);
    return keep;
}

int teamForSeat(O config,int slot,O) {return team::side(config,slot);}
} // namespace

void partyChanged(O fe) {
    O config = obj(fe, party);
    O oldSlots = obj(config, partySlots);
    const int count = capacity(), oldCount = len(oldSlots);
    if (!oldCount) return;
    if (count == oldCount) return;
    at<bool>(config, partyTeams) = false;

    // Use real PartySlot objects so new seats have the game's normal CPU
    // defaults and can be joined, disabled or configured like seats 1..4.
    O slots = resize(oldSlots, count);
    for (int i = oldCount; i < count; ++i)
        setItem(slots, i, construct(item(oldSlots, 0)));
    put(config, partySlots, slots);
    for (const auto& spec : seatArrays) {
        O from = obj(fe, spec.offset);
        const int n = spec.offset == arenaVote ? std::max(count, 4) : count;
        if (len(from) == n) continue;
        O to = resize(from, n, spec.stride, spec.kind == Kind::reference);
        if (spec.kind == Kind::index)
            for (int i = len(from); i < n; ++i) item<int>(to, i) = -1;
        put(fe, spec.offset, to);
    }

    // Drop references to removed indices if a guest changes to a smaller room.
    if (count < oldCount) {
        for (int f : {holding, heldBy}) {
            O indices = obj(fe, f);
            for (int i = 0; i < count; ++i)
                if (item<int>(indices, i) >= count) item<int>(indices, i) = -1;
        }
        for (int f : {0x13C, 0x144, 0x170}) // scrollHand, listHand, listReleased
            if (at<int>(fe, f) >= count) at<int>(fe, f) = -1;
    }
    at<bool>(fe, 0x13A) = true; // menuDirty
    log("FrontEnd party size %d -> %d", oldCount, count);
}

void installParty() {
    // Immediate-byte sites verified against the linked FrontEnd methods.
    // Leave page IDs, vanilla mode IDs, and input binding counts alone.
    constexpr Rva seats[] = {
        0x2B7A981,                                        // get_Ready: Range
        0x2B5CA12, 0x2B5CA29, 0x2B5CA40, 0x2B5CBAF, 0x2B5CDE3, // EnterHands
        0x2B6097D, 0x2B5D251, 0x2B6765D,                 // Hands, FirstLocalMan, MoveHands
        0x2B50D4F, 0x2B5F414, 0x2B73A57,                 // AnyHandOn, HandHolding, TokenNear
        0x2B61E05, 0x2B6B2D1,                            // HoveredHere, RandomButton
        0x2B5F77E, 0x2B5F885, 0x2B545D5,                 // HandIndex and ClearMenuHands
        0x2B63686, 0x2B63780, 0x2B6384C,                 // KeepMenuHands
        0x2B6EF1F, 0x2B6F5B3, 0x2B664B3,                 // SpawnHand, SyncRemoteMenuHands, MenuHands
        0x2B5A2DC, 0x2B6A047, 0x2B60E79, 0x2B53135,      // draw, place, hide, card hit tests
        0x2B6D2F6, 0x2B6D30D, 0x2B6D324,                 // ResetSlots
        0x2B5CF45, 0x2B61B78, 0x2B53D70, 0x2B53F17,      // EnterSelect, HoverTiles and Cards
        0x2B542E0, 0x2B54378, 0x2B543E9, 0x2B76A53,      // Chips, VotedArena
        0x2B722CA, 0x2B711A8, 0x2B708F6, 0x2B70F1F,      // TickSelect, TickIcons, TickChips
        0x2B6CA81, 0x2B5B8B7,                            // Refresh, DrawPlayerPage
        0x2B6E537, 0x2B6E54E, 0x2B6E565,                 // ShowFighterSelect
        0x2B5DCA5, 0x2B5E23D, 0x2B6CC78,                 // Go, ReleaseDevices
        // Continue is a separate target immediately after the final seat.
        0x2B5BBC4, 0x2B5470C, 0x2B6558D                  // DrawPlayerPage, Click, MenuGrabAt
    };
    for (Rva r : seats) limitByte(r, 4);
    limitByte(0x2B6CF80, 3, -1); // RemoteHands permits tokens 0..capacity-1
    // These are maximum disabled-seat counts. Preserve the existing
    // minimum of two fighters and the original survival-mode adjustment.
    limitByte(0x2B7A7E6, 2, -2); // get_PlayersReady
    limitByte(0x2B5BB89, 2, -2); // DrawPlayerPage's inlined readiness check
    hook(0x2B6D250, onReset, resetSlots);
    hook(0x2B6E520, onShowFighters, showFighterSelect);
    hook(0x2B63650, onKeepHands, keepMenuHands);
    // Keep the native Teams button, host authority and FillCpus behavior.
    hook(0x2B8E800, teamForSeat, originalTeam);
    // MatchSim..ctor checks setup.teams, the roster size and survival.
    // Reject counts below two. The existing survival guard stays in place.
    patch(0x2AD7CED,4,2);
    patch(0x2AD7CEE,0x75,0x7C);
}
} // namespace vp
