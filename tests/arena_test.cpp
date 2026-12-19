#include "../src/arena_math.hpp"
#include <cassert>
#include <cstdio>

using namespace vp;

int main() {
    static_assert(arena::factor(2, false) == 1.f);
    static_assert(arena::factor(4, false) == 1.f);
    static_assert(arena::factor(5, false) == 1.25f);
    static_assert(arena::factor(6, false) == 1.5f);
    static_assert(arena::factor(7, false) == 1.5f);
    static_assert(arena::factor(8, false) == 1.5f);
    static_assert(arena::factor(8, true) == 1.f);
    assert(mapScale::enabled && mapScale::saved);
    for (int n=2; n<=8; ++n) {
        assert(arena::factor(n,false,false)==1.f);
        assert(arena::factor(n,true,false)==1.f);
        assert(arena::factor(n,false,true)==arena::factor(n,false));
    }
    static_assert(std::size(arena::extras) == 13);
    static_assert(!arena::findSpawns("unknown"));
    for (const auto& map : arena::extras) {
        assert(arena::findSpawns(map.id) == &map);
        for (int i = 0; i < 4; ++i) {
            const auto& s = map.slots[i];
            assert(s.yaw >= 0 && s.yaw < 360);
            for (int j = 0; j < i; ++j) {
                const auto& p = map.slots[j].position;
                assert(std::hypot(p.x - s.position.x, p.z - s.position.z) > 1.f);
            }
        }
    }

    // Both normals and surfaces must stretch together while elevations stay put.
    for (float k : {1.f, 1.25f, 1.5f}) {
        arena::Triangle slope{{0,0,0},{0,0,1},{1,1,0},{-.70710678f,.70710678f,0}};
        arena::expand(slope, k);
        assert(slope.b.z == k && slope.c.x == k && slope.c.y == 1.f);
        const auto n = slope.normal;
        assert(std::abs(n.x * slope.c.x + n.y * slope.c.y) < .00001f);
        assert(std::abs(std::hypot(n.x, n.y) - 1.f) < .00001f);
        arena::Triangle flat{{1,2,-3},{0,2,1},{1,2,0},{0,1,0}};
        arena::expand(flat, k);
        assert(flat.normal.y == 1.f && flat.a.y == 2.f && flat.a.z == -3.f * k);
    }
    std::puts("Arena scaling, normals and 52 added spawn records passed.");
}
