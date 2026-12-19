#include "arena_math.hpp"

namespace vp {
float stageFactor();
float stageFactor(O sim);

namespace {
// Arena prefab data stays in authored units. Translate the per-match copies
// made by the game, leaving gravity, heights and movable objects' sizes alone.
void widen(V3& point, float factor) { point = arena::stretch(point, factor); }

void (*readPlacedOriginal)(O, O);
void readPlaced(O sim, O method) {
    readPlacedOriginal(sim, method);
    const float factor = stageFactor();
    if (factor == 1.f) return;

    // Called once after shuffling and before StartRound creates any objects.
    // MatchSim.placedObjects is a List<PlacedObject> (reference type).
    O placed = obj(sim, 0xc0);
    O entries = obj(placed, 0x10);
    const int count = std::min(len(entries), len(placed));
    for (int i = 0; i < count; ++i) {
        if (O entry = item(entries, i))
            widen(at<V3>(entry, 0x20), factor);
    }
    auto& idle = at<V2>(sim, 0x1e4);
    idle.x *= factor;
    idle.y *= factor;
}

void (*blockerOriginal)(O, int, V3, float, float, O);
void blocker(O self, int slot, V3 point, float height, float radius, O method) {
    // Both PrefabPillars and CreateBlockers pass the unscaled pillar here.
    const float factor = stageFactor();
    widen(point, factor);
    blockerOriginal(self, slot, point, height, radius * factor, method);
}

V2 (*randomSpawnOriginal)(O, float, O);
V2 randomSpawn(O sim, float margin, O method) {
    const float factor = stageFactor(sim);
    // RandomArenaPoint already uses the enlarged ArenaCollision. Only the
    // custom rectangle/circle path reads unscaled SpawnerSettings.
    if (factor == 1.f || !fn<bool (*)(O, O)>(addr::MatchSim_get_CustomSpawnArea)(sim, nullptr))
        return randomSpawnOriginal(sim, margin, method);
    const V2 point = randomSpawnOriginal(sim, margin / factor, method);
    return {point.x * factor, point.y * factor};
}

// Each train line stores its own origin, unit vectors and heading. Leave
// directions and the 100-unit offscreen travel range unchanged.
void (*lineOriginal)(O, O, O, O);
void line(O self, O root, O track, O method) {
    lineOriginal(self, root, track, method);
    widen(at<V3>(self, 0x10), stageFactor());
}

using CreateRules = O (*)(O, O, O);
CreateRules generatorOriginal, driftOriginal, milkOriginal;

struct ContainerPart {
    O def;
    V3 offset;
    float yaw;
};
static_assert(sizeof(ContainerPart) == 24);

O generatorRules(O generator, O sim, O method) {
    O rules = generatorOriginal(generator, sim, method);
    const float factor = stageFactor();
    if (!rules || factor == 1.f) return rules;
    widen(at<V3>(rules, 0x20), factor); // spawnPosition
    // Fresh ContainerPart[][] built by ReadContainers for this simulation.
    O templates = obj(rules, 0x18);
    for (int i = 0; i < len(templates); ++i) {
        O parts = item(templates, i);
        for (int j = 0; j < len(parts); ++j)
            widen(item<ContainerPart>(parts, j).offset, factor);
    }
    return rules;
}
O driftRules(O drift, O sim, O method) {
    O rules = driftOriginal(drift, sim, method);
    // The looping belt moves in local units under the scaled scene root.
    // Match its world speed so hazards clear the stage before disabling.
    if (rules) widen(at<V3>(rules, 0x18), stageFactor());
    return rules;
}
O milkRules(O milk, O sim, O method) {
    O rules = milkOriginal(milk, sim, method);
    if (rules) widen(at<V3>(rules, 0x20), stageFactor()); // centre
    return rules;
}

void (*milkReturnOriginal)(O, O, int, O);
void milkReturn(O rules, O fighter, int side, O method) {
    const float factor = stageFactor(obj(rules, 0x10));
    const float oldZ = at<V3>(fighter, 0x18).z;
    milkReturnOriginal(rules, fighter, side, method);
    if (factor == 1.f) return;
    // Mazerella's return arc uses authored X coordinates at both ends.
    // Keep its flight ticks, vertical motion and one-unit edge clearance.
    const V3 centre = at<V3>(rules, 0x20);
    const float half = std::max(0.f, at<float>(obj(rules, 0x18), 0x58) * factor - 1.f);
    auto& position = at<V3>(fighter, 0x18);
    position.x = centre.x + (position.x - centre.x) * factor;
    position.z = std::clamp(oldZ, centre.z - half, centre.z + half);
    at<V3>(fighter, 0x24).x *= factor;
}

// HalfXAt and get_RingHalf have no sim parameter. Only scale calls from
// their gameplay owners. The underlying MonoBehaviours are shared assets
// and must never carry an accumulated factor across matches or previews.
thread_local float localFactor = 1.f;
struct Scope {
    float saved = localFactor;
    explicit Scope(O sim) { localFactor = stageFactor(sim); }
    ~Scope() { localFactor = saved; }
};

float (*halfXOriginal)(O, float, O);
float halfX(O wrap, float z, O method) {
    // Tiny Bridge slopes outwards with Z. Convert to authored Z first.
    return halfXOriginal(wrap, z / localFactor, method) * localFactor;
}
void (*wrapBodyOriginal)(O, O, O);
void wrapBody(O sim, O body, O method) {
    Scope scope(sim);
    wrapBodyOriginal(sim, body, method);
}
V3 (*wrappedOriginal)(O, V3, O);
V3 wrapped(O sim, V3 point, O method) {
    Scope scope(sim);
    return wrappedOriginal(sim, point, method);
}
V3 (*sameLapOriginal)(O, V3, V3, O);
V3 sameLap(O sim, V3 point, V3 reference, O method) {
    Scope scope(sim);
    return sameLapOriginal(sim, point, reference, method);
}

V2 (*ringOriginal)(O, O);
V2 ring(O penguin, O method) {
    const V2 half = ringOriginal(penguin, method);
    return {half.x * localFactor, half.y * localFactor};
}
void (*spawnedOriginal)(O, O, O, O);
void spawned(O penguin, O sim, O body, O method) {
    Scope scope(sim);
    spawnedOriginal(penguin, sim, body, method);
}
bool (*stepOriginal)(O, O, O, O);
bool step(O penguin, O sim, O body, O method) {
    Scope scope(sim);
    return stepOriginal(penguin, sim, body, method);
}
} // namespace

void installStageProps() {
    hook(addr::MatchSim_ReadPlacedObjects, readPlaced, readPlacedOriginal);
    hook(addr::Blocker_ctor, blocker, blockerOriginal);
    hook(addr::MatchSim_RandomSpawnPoint, randomSpawn, randomSpawnOriginal);
    hook(addr::TrainTrack_Line_ctor, line, lineOriginal);
    hook(addr::ObjectsGenerator_CreateRules, generatorRules, generatorOriginal);
    hook(addr::GroundDrift_CreateRules, driftRules, driftOriginal);
    hook(addr::MilkCurrent_CreateRules, milkRules, milkOriginal);
    hook(addr::MilkCurrent_Rules_Respawn, milkReturn, milkReturnOriginal);
    hook(addr::ArenaWrap_HalfXAt, halfX, halfXOriginal);
    hook(addr::MatchSim_WrapX, wrapBody, wrapBodyOriginal);
    hook(addr::MatchSim_WrappedX, wrapped, wrappedOriginal);
    hook(addr::MatchSim_SameLap, sameLap, sameLapOriginal);
    hook(addr::PenguinBehaviour_get_RingHalf, ring, ringOriginal);
    hook(addr::PenguinBehaviour_Spawned, spawned, spawnedOriginal);
    hook(addr::PenguinBehaviour_Step, step, stepOriginal);
}
} // namespace vp
