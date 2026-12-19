#include "simteams.hpp"

namespace vp {
namespace {
// MatchSim and MatchSetup offsets for Steam build 27531002.
const int& kSetup = addr::MatchSim_setup;
const int& kSetupFighters = addr::MatchSetup_fighters;
const int& kSandbox = addr::MatchSetup_sandbox;
const int& kLobby = addr::MatchSetup_lobby;
const int& kFighters = addr::MatchSim_Fighters;
const int& kTeams = addr::MatchSim_Teams;
const int& kScoring = addr::MatchSim_Scoring;
const int& kPointsByPlace = addr::ScoringDef_pointsByPlace;
const int& kKoCount = addr::MatchSim_koCount;

// Each row runs from first to last. Keep the original top and bottom
// awards and give each intermediate place a distinct integer value.
constexpr int placePoints[4][8] = {
    {12, 8, 6, 4, 2},
    {12, 9, 7, 5, 3, 2},
    {12, 9, 7, 5, 4, 3, 2},
    {12, 9, 7, 6, 5, 4, 3, 2}
};

using StartRound = void (*)(O, int, O);
StartRound originalStartRound;
using Total = int (*)(O, int, O);
Total originalTeamTotal;

void assignSides(O sim, int players, bool combat) {
    O fighters = obj(sim, kFighters);
    const bool teams = combat && players >= 2 && players <= 8 &&
                       at<bool>(sim, kTeams) && len(fighters) >= players;
    team::currentCombatPlayers = teams ? players : 0;
    if (!teams) return;

    const int split = team::split(players);
    for (int i = 0; i < players; ++i) {
        O fighter = item(fighters, i);
        if (fighter) at<uint8_t>(fighter, team::sideByte) = i < split ? 0 : team::secondSide;
    }
}

int teamTotal(O sim, int side, O method) {
    if (!at<bool>(sim, kTeams)) return originalTeamTotal(sim, side, method);
    const int players = len(obj(obj(sim, kSetup), kSetupFighters));
    O fighters = obj(sim, kFighters);
    if ((side != 0 && side != 1) || players < 2 || players > 8 || len(fighters) < players)
        return 0;
    // MatchSim.Total includes both accumulated damage and placement points.
    // Only the active roster counts, even when the optional guest is present.
    const auto total = fn<Total>(addr::MatchSim_Total);
    int result = 0;
    for (int i = 0; i < players; ++i) {
        O fighter = item(fighters, i);
        if (fighter && at<uint8_t>(fighter, team::sideByte) == side * team::secondSide)
            result += total(sim, i, nullptr);
    }
    return result;
}

void installSideChecks() {
    // IL2CPP inlines SameTeam at most call sites. In each pair, read
    // cl/al from the side byte instead of ecx/eax from the player slot.
    // The following ANDs discard every other bit. The guest checks, friendly
    // damage policy, KO rules and winner selection all stay in native code.
    // RVAs point at the MOV opcode, after the REX prefix where present.
    const Rva loads[][2] = {
        {addr::MatchSim_SameTeam_site1, addr::MatchSim_SameTeam_site2}, // SameTeam, also used by CpuBrain.SameSide
        {addr::MatchSim_RoundEnds_site1, addr::MatchSim_RoundEnds_site2}, // RoundEnds
        {addr::MatchSim_Celebrates_site1, addr::MatchSim_Celebrates_site2}, // Celebrates, including the victory camera
        {addr::MatchSim_LiftHit_site1, addr::MatchSim_LiftHit_site2}, // LiftHit
        {addr::MatchSim_HitWithCount_site1, addr::MatchSim_HitWithCount_site2}, // HitWithCount
        {addr::MatchSim_CountHit_site1, addr::MatchSim_CountHit_site2}, // CountHit
        {addr::MatchSim_CountHitBy_site1, addr::MatchSim_CountHitBy_site2}, // CountHitBy
        {addr::MatchSim_PlayerFellOut_site1, addr::MatchSim_PlayerFellOut_site2}, // PlayerFellOut
        {addr::MatchSim_VoidStep_site1, addr::MatchSim_VoidStep_site2}, // VoidStep, first path
        {addr::MatchSim_VoidStep_site3, addr::MatchSim_VoidStep_site4}, // VoidStep, second path
    };
    for (const auto& pair : loads) {
        for (Rva op : pair) {
            patch(op, 0x8B, 0x8A);
            patch(op + 2, 0x10, team::sideByte);
        }
    }
}

// Keep the shared ScoringDef asset intact. MatchSim uses this same instance
// for knockout points, surviving players and ties, including later rounds.
void prepareScoring(O sim, int players) {
    O scoring = obj(sim, kScoring);
    O points = obj(scoring, kPointsByPlace);
    if (len(points) == players) return;
    if (!points || !obj(scoring, 0x10)) {
        log("Expanded scoring unavailable for %d fighters (missing ScoringDef)", players);
        return;
    }

    O expanded = newArray(points, players);
    if (len(expanded) != players) {
        log("Could not allocate placement points for %d fighters", players);
        return;
    }
    for (int i = 0; i < players; ++i)
        item<int>(expanded, i) = placePoints[players - 5][i];

    // UnityEngine.Object.Instantiate(Object), the ScriptableObject
    // overload without a Transform parent.
    O copy = fn<O (*)(O, O)>(addr::Object_InstantiateCopy)(scoring, nullptr);
    if (!copy || copy == scoring) {
        log("Could not clone ScoringDef for %d fighters", players);
        return;
    }
    put(copy, kPointsByPlace, expanded);
    put(sim, kScoring, copy);
}

void startRound(O sim, int round, O method) {
    O setup = obj(sim, kSetup);
    // The setup excludes the optional guest and any empty party seats.
    const int players = len(obj(setup, kSetupFighters));
    const bool combat = setup && !at<bool>(setup, kSandbox) && !at<bool>(setup, kLobby);
    assignSides(sim, players, combat);
    const bool expanded = players >= 5 && players <= 8 && combat;
    if (expanded) prepareScoring(sim, players);
    originalStartRound(sim, round, method);

    // Native StartRound writes 4 - players. PointsForKo indexes the table
    // backwards, so the first knockout should start at its last entry.
    if (expanded && len(obj(obj(sim, kScoring), kPointsByPlace)) == players)
        at<int>(sim, kKoCount) = 0;
}
} // namespace

void installSim() {
    // Both RaiseGhost and the inlined PlayerDamage path index ghosts by slot.
    patch(addr::MatchSim_ctor_site1, 4, 8); // MatchSim..ctor, new PlayerGhost[8]
    // Fighter slots 0..7, optional guest 8, then up to 48 ordinary objects
    // and 48 coins. Blocker IDs begin at 150 and monster IDs at 200.
    patch(addr::MatchSim_AddObject_site1, 5, 9); // MatchSim.AddObject, first free body slot
    installSideChecks();
    hook(addr::MatchSim_TeamTotal, teamTotal, originalTeamTotal);
    hook(addr::MatchSim_StartRound, startRound, originalStartRound);
}
} // namespace vp
