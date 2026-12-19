#include "arena_math.hpp"

namespace vp {
void installStageProps();

namespace {
// Build 27518159. MatchSim builds collision, spawn data, blockers and the camera
// synchronously before it starts round one. Neither the room limit nor the
// optional guest should influence the scale of these per-match objects.
constexpr int SimSetup = 0x140;
constexpr int SimArenaDef = 0x208;
constexpr int SetupFighters = 0x18;
constexpr int SetupLobby = 0x40;
constexpr int ControllerSim = 0x128;
constexpr int ControllerArena = 0x168;
thread_local O buildingSetup = nullptr;
thread_local O buildingController = nullptr;

struct Scope {
    O& slot;
    O previous;
    Scope(O& target, O value) : slot(target), previous(target) { slot = value; }
    ~Scope() { slot = previous; }
};

float scaleForSetup(O setup) {
    if (!setup) return 1.f;
    // Bazaar shop interaction points are independent of arena geometry.
    return arena::factor(len(obj(setup, SetupFighters)), at<bool>(setup, SetupLobby));
}
} // namespace

float stageFactor() { return scaleForSetup(buildingSetup); }
float stageFactor(O sim) { return scaleForSetup(obj(sim, SimSetup)); }

namespace {
using Constructor = void (*)(O, O, O);
Constructor originalSim, originalCollision;
void createSim(O sim, O setup, O method) {
    Scope scope(buildingSetup, setup);
    originalSim(sim, setup, method);
}

void createCollision(O collision, O definition, O method) {
    originalCollision(collision, definition, method);
    const float k = stageFactor();
    if (k == 1.f) return;

    // The constructor materializes List<Triangle> for queries and a separate
    // Triangle[] for rebuilding after group changes. The prefab stays untouched.
    auto fixed = obj(collision, 0x10);
    auto list = obj(collision, 0x18);
    auto live = obj(list, 0x10);
    const int count = len(fixed);
    if (!list || count != len(list) || count > len(live)) {
        log("Arena collision storage did not match build 27518159");
        return;
    }
    for (int i = 0; i < count; ++i) {
        auto& t = item<arena::Triangle>(fixed, i);
        arena::expand(t, k);
        item<arena::Triangle>(live, i) = t;
    }
    auto& half = at<V2>(collision, 0x30);
    half.x *= k;
    half.y *= k;
    at<float>(collision, 0x38) *= k; // circular bounds
    // NavGrid..ctor skips its original-size navigation bake on nonzero Version.
    // It sizes the new grid from the collision extents and rebuilds from triangles.
    ++at<int>(collision, 0x28);
}

O (*originalSpawns)(O, O);
O spawns(O definition, O method) {
    O list = originalSpawns(definition, method);
    const int players = len(obj(buildingSetup, SetupFighters));
    if (players <= 4 || players > 8 || !definition || !list) return list;
    const bool lobby = at<bool>(buildingSetup, SetupLobby);
    const auto id = lobby ? std::string("BazaarRoom") : utf8(obj(definition, 0x18));
    const auto* map = arena::findSpawns(id);
    O oldItems = obj(list, 0x10);
    if (!map || len(list) != 4 || len(oldItems) < 4) {
        log("Missing expanded spawn layout for %s", id.c_str());
        return list;
    }
    const float k = stageFactor();
    // List<ArenaSpawn> holds references. Each invocation returns fresh records.
    for (int i = 0; i < 4; ++i) if (!item(oldItems, i)) return list;
    O entries = resize(oldItems, players);
    if (!entries) return list;
    for (int i = 4; i < players; ++i) {
        O extra = construct(item(oldItems, 0));
        if (!extra) return list;
        auto spawn = map->slots[i - 4];
        spawn.position.y += .01f;
        at<arena::Spawn>(extra, 0x10) = spawn;
        setItem(entries, i, extra);
    }
    for (int i = 0; i < players; ++i) {
        auto& p = at<V3>(item(entries, i), 0x10);
        p = arena::stretch(p, k);
    }
    put(list, 0x10, entries);
    at<int>(list, 0x18) = players;
    ++at<int>(list, 0x1c);
    log("Arena %s: %d spawns, XZ scale %.2f", id.c_str(), players, k);
    return list;
}

bool (*originalReadStage)(O, O);
bool readStage(O camera, O method) {
    const float k = stageFactor(obj(camera, 0x10));
    if (k == 1.f) return originalReadStage(camera, method);
    // ReadStage always reloads distance from ArenaDef. Preserve its change
    // detection on subsequent frames so the camera can still follow the action.
    auto& distance = at<int>(camera, 0x18);
    const int old = distance;
    const int oldHeight = at<int>(camera, 0x1c);
    const int oldPitch = at<int>(camera, 0x20);
    originalReadStage(camera, method);
    distance = static_cast<int>(distance * k + .5f);
    return distance != old || oldHeight != at<int>(camera, 0x1c) ||
           oldPitch != at<int>(camera, 0x20);
}

bool (*originalRelaunch)(O, O, O);
bool relaunch(O sim, O body, O method) {
    const float k = stageFactor(sim);
    O def = obj(sim, SimArenaDef);
    if (!def || k == 1.f) return originalRelaunch(sim, body, method);
    // Space 54 uses a circular return area on top of its arena bounds.
    auto& radius = at<float>(def, 0x38);
    struct Restore {
        float& field;
        float original;
        ~Restore() { field = original; }
    } restore{radius, radius};
    radius *= k;
    return originalRelaunch(sim, body, method);
}

void (*originalBegin)(O, O);
void begin(O controller, O method) {
    Scope scope(buildingController, controller);
    originalBegin(controller, method);
}

void (*originalMark)(O, O);
void mark(O root, O method) {
    // MatchController.Begin calls StageRendering.Mark once on the fresh scene
    // instance, before any floor extension. Never scale the presentation parent,
    // which also owns characters, effects and simulated props.
    if (root && root == obj(buildingController, ControllerArena)) {
        const float k = stageFactor(obj(buildingController, ControllerSim));
        if (k != 1.f) {
            O tr = fn<O (*)(O, O)>(0x26017A0)(root, nullptr);
            if (tr) {
                const V3 authored = fn<V3 (*)(O, O)>(0x26452E0)(tr, nullptr);
                fn<void (*)(O, V3, O)>(0x2645ED0)(tr, arena::stretch(authored, k), nullptr);
            }
        }
    }
    originalMark(root, method);
}
} // namespace

void installArena() {
    hook(0x2AD61B0, createSim, originalSim);
    hook(0x2A808B0, createCollision, originalCollision);
    hook(0x2A665B0, spawns, originalSpawns);
    hook(0x2AAF260, readStage, originalReadStage);
    hook(0x2ACCAF0, relaunch, originalRelaunch);
    hook(0x2AB14A0, begin, originalBegin);
    hook(0x2AFE3D0, mark, originalMark);
    installStageProps();
}
} // namespace vp
