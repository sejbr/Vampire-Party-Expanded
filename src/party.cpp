#include "teams.hpp"

namespace vp {
namespace {
// FrontEnd fields are bound before the first Init hook. Sizes here are IL2CPP array element sizes,
// not the size of the reference in FrontEnd.
const int& handSet = addr::FrontEnd_handSet, &holding = addr::FrontEnd_holding, &heldBy = addr::FrontEnd_heldBy, &menuDevice = addr::FrontEnd_menuDevice;
const int& slotHands = addr::FrontEnd_slotHands, &arenaVote = addr::FrontEnd_arenaVote, &party = addr::FrontEnd_Party;
const int& page = addr::FrontEnd_page, &previousPage = addr::FrontEnd_pageBefore;
constexpr int partySlots = 0x10, partyTeams = 0x20;
enum class Kind { value, reference, index };
struct SeatArray { const int& offset; int stride; Kind kind = Kind::value; };
const SeatArray seatArrays[] = {
    {addr::FrontEnd_handPos, 8}, {handSet, 1}, {addr::FrontEnd_overTile, 1}, {addr::FrontEnd_overLocked, 1}, // hand positions, set, overTile, overLocked
    {holding, 4, Kind::index}, {heldBy, 4, Kind::index}, {addr::FrontEnd_placedTile, 4, Kind::index},
    {addr::FrontEnd_fighterPlaced, 1}, {addr::FrontEnd_weaponPlaced, 1}, {addr::FrontEnd_arenaPlaced, 1},               // fighter, weapon and arena placed
    {addr::FrontEnd_cards, 8, Kind::reference},                     // visible cards
    {menuDevice, 8, Kind::reference}, {addr::FrontEnd_menuHandUsed, 4}, {addr::FrontEnd_menuHover, 4, Kind::index},
    {addr::FrontEnd_remoteHand, 12},                                    // Nullable<Vector2> remoteHand
    {addr::FrontEnd_chips, 1}, {addr::FrontEnd_chipPos, 8}, {addr::FrontEnd_chipSize, 4}, {addr::FrontEnd_chipPlaced, 1}, // chip state
    {addr::FrontEnd_wasLocked, 1}, {addr::FrontEnd_wasKind, 4}, {addr::FrontEnd_wasWeapon, 8, Kind::reference}, // previous lock, kind, weapon
    {addr::FrontEnd_lockAt, 4}, {addr::FrontEnd_kindAt, 4}, {addr::FrontEnd_weaponAt, 4},             // animation start times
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
        for (int f : {addr::FrontEnd_scrollHand,
        addr::FrontEnd_listHand,
        addr::FrontEnd_listReleased}) // scrollHand, listHand, listReleased
            if (at<int>(fe, f) >= count) at<int>(fe, f) = -1;
    }
    at<bool>(fe,
        addr::FrontEnd_menuDirty) = true; // menuDirty
    log("FrontEnd party size %d -> %d", oldCount, count);
}

void installParty() {
    // Immediate-byte sites verified against the linked FrontEnd methods.
    // Leave page IDs, vanilla mode IDs, and input binding counts alone.
    const Rva seats[] = {
        addr::FrontEnd_get_Ready_site1,
        addr::FrontEnd_EnterHands_site1,
        addr::FrontEnd_EnterHands_site2,
        addr::FrontEnd_EnterHands_site3,
        addr::FrontEnd_EnterHands_site4,
        addr::FrontEnd_EnterHands_site5,
        addr::FrontEnd_Hands_site1,
        addr::FrontEnd_FirstLocalMan_site1,
        addr::FrontEnd_MoveHands_site1,
        addr::FrontEnd_AnyHandOn_site1,
        addr::FrontEnd_HandHolding_site1,
        addr::FrontEnd_TokenNear_site1,
        addr::FrontEnd_HoveredHere_site1,
        addr::FrontEnd_RandomButton_site1,
        addr::FrontEnd_HandIndex_site1,
        addr::FrontEnd_HandIndex_site2,
        addr::FrontEnd_ClearMenuHands_site1,
        addr::FrontEnd_KeepMenuHands_site1,
        addr::FrontEnd_KeepMenuHands_site2,
        addr::FrontEnd_KeepMenuHands_site3,
        addr::FrontEnd_SpawnHand_site1,
        addr::FrontEnd_SyncRemoteMenuHands_site1,
        addr::FrontEnd_MenuHands_site1,
        addr::FrontEnd_DrawMenuHands_site1,
        addr::FrontEnd_PlaceMenuHands_site1,
        addr::FrontEnd_HideHands_site1,
        addr::FrontEnd_CardAt_site1,
        addr::FrontEnd_ResetSlots_site1,
        addr::FrontEnd_ResetSlots_site2,
        addr::FrontEnd_ResetSlots_site3,
        addr::FrontEnd_EnterSelect_site1,
        addr::FrontEnd_HoverTiles_site1,
        addr::FrontEnd_Cards_site1,
        addr::FrontEnd_Cards_site2,
        addr::FrontEnd_Chips_site1,
        addr::FrontEnd_Chips_site2,
        addr::FrontEnd_Chips_site3,
        addr::FrontEnd_VotedArena_site1,
        addr::FrontEnd_TickSelect_site1,
        addr::FrontEnd_TickIcons_site1,
        addr::FrontEnd_TickChips_site1,
        addr::FrontEnd_TickChips_site2,
        addr::FrontEnd_Refresh_site1,
        addr::FrontEnd_DrawPlayerPage_site1,
        addr::FrontEnd_ShowFighterSelect_site1,
        addr::FrontEnd_ShowFighterSelect_site2,
        addr::FrontEnd_ShowFighterSelect_site3,
        addr::FrontEnd_Go_site1,
        addr::FrontEnd_Go_site2,
        addr::FrontEnd_ReleaseDevices_site1,
        // Continue is a separate target immediately after the final seat.
        addr::FrontEnd_DrawPlayerPage_site3,
        addr::FrontEnd_Click_site1,
        addr::FrontEnd_MenuGrabAt_site1
    };
    for (Rva r : seats) limitByte(r, 4);
    limitByte(addr::FrontEnd_RemoteHands_site1, 3, -1); // RemoteHands permits tokens 0..capacity-1
    // These are maximum disabled-seat counts. Preserve the existing
    // minimum of two fighters and the original survival-mode adjustment.
    limitByte(addr::FrontEnd_get_PlayersReady_site1, 2, -2); // get_PlayersReady
    limitByte(addr::FrontEnd_DrawPlayerPage_site2, 2, -2); // DrawPlayerPage's inlined readiness check
    hook(addr::FrontEnd_ResetSlots, onReset, resetSlots);
    hook(addr::FrontEnd_ShowFighterSelect, onShowFighters, showFighterSelect);
    hook(addr::FrontEnd_KeepMenuHands, onKeepHands, keepMenuHands);
    // Keep the native Teams button, host authority and FillCpus behavior.
    hook(addr::PartyConfig_TeamOf, teamForSeat, originalTeam);
    // MatchSim..ctor checks setup.teams, the roster size and survival.
    // Reject counts below two. The existing survival guard stays in place.
    patch(addr::MatchSim_ctor_site2,4,2);
    patch(addr::MatchSim_ctor_site3,0x75,0x7C);
}
} // namespace vp
