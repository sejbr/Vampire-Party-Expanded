#include "arena_math.hpp"

namespace vp {
void installStageProps();

namespace {
// Build 27531002. MatchSim builds collision, spawn data, blockers and the camera
// synchronously before it starts round one. Neither the room limit nor the
// optional guest should influence the scale of these per-match objects.
const int& SimSetup = addr::MatchSim_setup;
const int& SimArenaDef = addr::MatchSim_ArenaDef;
const int& SetupFighters = addr::MatchSetup_fighters;
const int& SetupLobby = addr::MatchSetup_lobby;
const int& ControllerSim = addr::MatchController_sim;
const int& ControllerArena = addr::MatchController_arenaInstance;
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
    return arena::factor(len(obj(setup, SetupFighters)), at<bool>(setup, SetupLobby),mapScale::enabled);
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
        log("Arena collision storage did not match build 27531002");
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
            O tr = fn<O (*)(O, O)>(addr::GameObject_get_transform)(root, nullptr);
            if (tr) {
                const V3 authored = fn<V3 (*)(O, O)>(addr::Transform_get_localScale)(tr, nullptr);
                fn<void (*)(O, V3, O)>(addr::Transform_set_localScale)(tr, arena::stretch(authored, k), nullptr);
            }
        }
    }
    originalMark(root, method);
}
} // namespace

void installArena() {
    hook(addr::MatchSim_ctor, createSim, originalSim);
    hook(addr::ArenaCollision_ctor, createCollision, originalCollision);
    hook(addr::ArenaDef_Spawns, spawns, originalSpawns);
    hook(addr::MatchCamera_ReadStage, readStage, originalReadStage);
    hook(addr::MatchSim_Relaunch, relaunch, originalRelaunch);
    hook(addr::MatchController_Begin, begin, originalBegin);
    hook(addr::StageRendering_Mark, mark, originalMark);
    installStageProps();
}
} // namespace vp
