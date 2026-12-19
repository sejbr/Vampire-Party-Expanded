#pragma once
#include "vp.hpp"
#include <cmath>
#include <string_view>

namespace vp::arena {

// MatchSetup.fighters is the filtered roster. It excludes empty seats and the guest.
constexpr float factor(int fighters, bool lobby, bool scaling=true) {
    return !scaling || lobby || fighters <= 4 ? 1.f : fighters == 5 ? 1.25f : 1.5f;
}

constexpr V3 stretch(V3 p, float k) {
    return {p.x * k, p.y, p.z * k};
}

// In-memory ArenaCollision.Triangle value type. Slopes change when Y stays fixed.
struct Triangle {
    V3 a, b, c, normal;
};
static_assert(sizeof(Triangle) == 48);

inline void expand(Triangle& t, float k) {
    t.a = stretch(t.a, k);
    t.b = stretch(t.b, k);
    t.c = stretch(t.c, k);
    // Inverse transpose of diag(k,1,k), multiplied by k before normalization.
    V3 n{t.normal.x, t.normal.y * k, t.normal.z};
    float length = std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z);
    if (length > 0.f) t.normal = {n.x / length, n.y / length, n.z / length};
}

struct Spawn {
    V3 position;
    float yaw;
};
static_assert(sizeof(Spawn) == 16);

struct Extras {
    std::string_view id;
    Spawn slots[4];
};

// New positions, in arena-local metres before horizontal scaling. Checked against
// the walkable triangles and navigation cells of all 12 maps in build 27531002.
// Y is floor elevation. Fighter.ResetForRound projects the final point to the floor.
inline constexpr Extras extras[] = {
    {"arena.plain", {{{-9,0,0},90}, {{9,0,0},270}, {{0,0,-9},0}, {{0,0,9},180}}},
    {"arena.library", {{{0,0,-9},0}, {{0,3.00071f,8},180},
                       {{-5.4f,0,-1},79.51f}, {{5.4f,0,-1},280.49f}}},
    {"arena.cb_beach", {{{0,0,-8},0}, {{0,0,8},180}, {{-8.5f,0,0},90}, {{8.5f,0,0},270}}},
    {"arena.biggus_discus", {{{-2,0,-6},90}, {{-2,0,6},90}, {{-2,0,-2},90}, {{-2,0,2},90}}},
    {"arena.coop", {{{-4,0,5},141.34f}, {{4,0,5},218.66f},
                    {{-4.5f,0,-7.5f},30.96f}, {{4.5f,0,-7.5f},329.04f}}},
    {"arena.whiteout", {{{-10,.94187f,0},90}, {{10,.94187f,0},270},
                        {{0,.94187f,-8.5f},0}, {{0,.94187f,8.5f},180}}},
    {"arena.laborratory", {{{-9,0,0},90}, {{9,0,0},270}, {{0,0,-9},0}, {{0,0,9},180}}},
    {"arena.space54", {{{-3,0,-8},20.56f}, {{3,0,-8},339.44f},
                       {{-9,.9f,.5f},93.18f}, {{9.5f,.9f,.9f},264.59f}}},
    {"arena.molise", {{{-5.5f,0,-7},38.16f}, {{1,1,6.6f},188.62f},
                      {{-6.9f,0,7.3f},136.61f}, {{5,0,-7},324.46f}}},
    {"arena.westwoods", {{{-8,0,0},90}, {{8,0,0},270}, {{0,0,-8},0}, {{0,0,8},180}}},
    {"arena.mazerella", {{{-5,.47317f,0},90}, {{5,.47317f,0},270},
                         {{-10.5f,.47317f,-.5f},90}, {{10.5f,.47317f,-.5f},270}}},
    {"arena.tiny_bridge", {{{-8,0,1.5f},90}, {{8,0,-1.5f},270},
                           {{-16,0,1.5f},90}, {{16,0,-1.5f},270}}},
    {"BazaarRoom", {{{-3.75f,0,-5.5f},0}, {{3.75f,0,-5.5f},0},
                    {{-5.25f,0,-5.5f},0}, {{5.25f,0,-5.5f},0}}}
};

constexpr const Extras* findSpawns(std::string_view id) {
    for (auto& map : extras) if (map.id == id) return &map;
    return nullptr;
}

} // namespace vp::arena
