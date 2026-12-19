#pragma once
#include "teams.hpp"

namespace vp::team {
// FighterView.TeamColour only receives a slot. Keep just the count for the
// presentation path. Combat and scores always consult the individual sim.
inline int currentCombatPlayers = 0;
inline int combatPlayers() { return currentCombatPlayers; }

// IL2CPP Body #9188 (build 27518159): Slot at +10, bool Exists at +14,
// three unused bytes, then Vector3 Position at +18. Keep the existing bit
// test for sides without changing the slot used by inputs or object IDs.
constexpr int sideByte = 0x15;
constexpr uint8_t secondSide = 2;
} // namespace vp::team
