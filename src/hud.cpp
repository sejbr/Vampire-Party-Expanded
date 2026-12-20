#include "vp.hpp"
#include "simteams.hpp"

namespace vp {
namespace {
// References follow the named fields resolved at startup, including builds
// where the HUD's leave prompt shifted the level array, UI and simulation.
const int &handDevice=addr::MatchHud_handDevice, &handPos=addr::MatchHud_handPos;
const int &handPlaced=addr::MatchHud_handPlaced, &handModels=addr::MatchHud_handModels;
const int &lastLevels=addr::MatchHud_lastLevels, &hudUi=addr::MatchHud_ui;
const int &boundSim=addr::MatchHud_boundSim;
constexpr int tally = 0x78, results = 0x80, cursors = 0x98;
constexpr int tallyRows = 0x70, gains = 0x80, resultRows = 0x50;
constexpr int platePool = 0xA8, poolItems = 0x20, portraitImage = 0x58;
constexpr int teamMode = 0x244, fighterSlot = 0x10;

int playerCount(O sim) {
    // MatchSim.get_PlayerSlots excludes the optional guest fighter.
    return len(obj(obj(sim, 0x140), 0x18));
}

int teamPlayers(O sim) {
    const int n = playerCount(sim);
    return n >= 2 && n <= 8 && at<bool>(sim, teamMode) ? n : 0;
}

int sideOf(int n, int slot) {
    // The setup has already compacted disabled party seats out of the roster.
    return n >= 2 && slot >= 0 && slot < n ? int(slot >= team::split(n)) : -1;
}

bool customTeams(O sim) {
    const int n = teamPlayers(sim);
    return n && (n != 4 || team::split(n) != 2);
}

int combatSide(int slot) {
    const int n = team::combatPlayers();
    if (!n) return -1;
    // MatchController.Begin and Stop toggle FighterView.Teams independently
    // of the last simulation. Don't reinterpret menu seats after a match.
    static O type = klass("VampireParty.Gameplay.dll", "VampireParty.Gameplay.Match", "FighterView");
    O statics = obj(type, 0xB8);
    return statics && at<bool>(statics, 0x10) ? sideOf(n, slot) : -1;
}

// These presentation callbacks run synchronously on the Unity main thread.
template <class T> struct ScopedValue {
    T& value;
    T previous;
    ScopedValue(T& target, T replacement) : value(target), previous(target) { value = replacement; }
    ~ScopedValue() { value = previous; }
};

// Keep the original red/blue/gold/green seats. These are violet, cyan,
// orange and pink, each with a darker plate fill and a high-contrast rim.
struct SlotColours { Color fill, edge; };
struct Swatch { SlotColours ui; Color plate; };
constexpr Color rgb(unsigned v) {
    return {float((v >> 16) & 255) / 255, float((v >> 8) & 255) / 255,
            float(v & 255) / 255, 1};
}
constexpr Swatch extra[] = {
    {{rgb(0x7331bb), rgb(0xbc84ff)}, rgb(0x492177)},
    {{rgb(0x00849b), rgb(0x3feaff)}, rgb(0x065466)},
    {{rgb(0xc4580c), rgb(0xff913c)}, rgb(0x773608)},
    {{rgb(0xb22d83), rgb(0xff73c9)}, rgb(0x741d53)}
};
static_assert(sizeof(SlotColours) == 32 && sizeof(Color) == 16);

SlotColours (*player)(O, int, int, O);
Color (*slotFill)(O, int, O);
Color (*teamColour)(int, O);
void (*ghostInit)(O);
void (*ghostPaint)(O, int, float, O);
O (*posePreview)(O, int, O);
void (*bind)(O, O, O);
bool (*showStage)(O, O, O);
int (*hudTeamOf)(O, int, O);
void (*bindRow)(O, O, O, O, O, bool, O);
void (*playTally)(O, O, O, O, O);
void (*tickTally)(O, float, float, O);
void (*fillResults)(O, O, O);
void (*showHeader)(O, O, O, O, O);
int (*place)(O, O, O);
int (*sortKey)(O, O, O);
int (*matchTotal)(O, int, O);

bool extraSeat(int slot) {
    return slot >= 4 && slot < 8 && slot < capacity();
}

SlotColours onPlayer(O palette, int slot, int team, O method) {
    if (team < 0 && extraSeat(slot)) return extra[slot - 4].ui;
    // Bind, DrawHands, LevelUp and both Row paths inline slot / 2.
    // All of them still pass the real slot through to UiPaletteDef.Player.
    if (team >= 0) {
        const int side = combatSide(slot);
        if (side >= 0) team = side;
    }
    return player(palette, slot, team, method);
}

int onHudTeamOf(O hud, int slot, O method) {
    O sim = obj(hud, boundSim);
    if (int n = teamPlayers(sim)) return sideOf(n, slot);
    return hudTeamOf(hud, slot, method);
}

Color onSlotFill(O def, int slot, O method) {
    if (extraSeat(slot)) return extra[slot - 4].plate;
    return slotFill(def, slot, method);
}

int ghostSide = -1;

Color onTeamColour(int slot, O method) {
    // Shared by fighter previews, player rings, aim, grab and ghost effects.
    const int side = ghostSide >= 0 ? ghostSide : combatSide(slot);
    if (side >= 0) return teamColour(side * 2, method); // native teams use slot / 2
    if (extraSeat(slot)) return extra[slot - 4].ui.edge;
    return teamColour(slot, method);
}

O onPosePreview(O model, int slot, O method) {
    // FighterPreviews.Pose uses the slot only for the material. The menu
    // palette indexes red/blue directly and party seats can have gaps.
    const int side = team::side(field(front(), "<Party>k__BackingField"), slot);
    return posePreview(model, side < 0 ? slot : side, method);
}

void onGhostPaint(O ghost, int slot, float opacity, O method) {
    // Paint indexes the body palette directly, then calls TeamColour with
    // that same index. Keep the emitted glow on the same side as the body.
    ScopedValue side(ghostSide, combatSide(slot));
    ghostPaint(ghost, ghostSide < 0 ? slot : ghostSide, opacity, method);
}

void onGhostInit(O method) {
    ghostInit(method);
    // GhostView.Paint also uses a separate Color32[][] for body materials.
    // Resolve the class after the original static constructor sets the palette.
    O type = klass("VampireParty.Gameplay.dll", "VampireParty.Gameplay.Match", "GhostView");
    O statics = obj(type, 0xB8);
    O palettes = obj(statics, 0x10);
    if (len(palettes) != 4 || len(item(palettes, 0)) != 6) return;
    O expanded = resize(palettes, 8);
    if (len(expanded) != 8) return;
    // Light, mid-tone, shadow, trim. Keep the two shared highlight colours.
    constexpr unsigned shades[4][4] = {
        {0xd9baff, 0x7949b6, 0x401967, 0xa264ec},
        {0x98f8ff, 0x25889f, 0x0b4352, 0x34bfd9},
        {0xffcc98, 0xc36a20, 0x723208, 0xfa9743},
        {0xffb7e5, 0xb83f8e, 0x69164e, 0xe76bb9}
    };
    struct Rgba32 { uint8_t r, g, b, a; };
    for (int i = 0; i < 4; ++i) {
        O row = newArray(item(palettes, 0), 6);
        if (len(row) != 6) return;
        for (int j = 0; j < 4; ++j) {
            unsigned c = shades[i][j];
            item<Rgba32>(row, j) = {uint8_t(c >> 16), uint8_t(c >> 8), uint8_t(c), 255};
        }
        for (int j = 4; j < 6; ++j) item<Rgba32>(row, j) = item<Rgba32>(item(palettes, 0), j);
        setItem(expanded, i + 4, row);
    }
    put(statics, 0x10, expanded);
}

void prepareHands(O hud, O ui, int n) {
    O hands = obj(ui, cursors);
    const int count = std::max(n, 4);
    if (len(hands) < 4) return;
    if (len(hands) < count) {
        O all = resize(hands, count);
        if (len(all) != count) return;
        for (int i = len(hands); i < count; ++i) {
            O copy = clone(item(hands, i - 4));
            if (!copy) {
                log("Could not create HUD cursor %d", i + 1);
                return;
            }
            active(copy, false);
            setItem(all, i, copy);
        }
        put(ui, cursors, all);
        hands = all;
    }
    // A rematch can reuse this HUD. Retain the spare clones for future games.
    for (int i = count; i < len(hands); ++i) {
        active(item(hands, i), false);
        if (O models = obj(hud, handModels))
            fn<void (*)(O, int, O)>(addr::PlayerHands_Hide)(models, i, nullptr); // PlayerHands.Hide
    }
    if (len(obj(hud, handDevice)) == count) return;
    // Bind ends in ResetHands. Replace all three buffers together beforehand.
    O devices = newArray(obj(hud, handDevice), count);
    O positions = newArray(obj(hud, handPos), count);
    O placed = newArray(obj(hud, handPlaced), count);
    if (len(devices) != count || len(positions) != count || len(placed) != count) return;
    put(hud, handDevice, devices);
    put(hud, handPos, positions);
    put(hud, handPlaced, placed);
}

void layoutRows(O ui, int n, bool teams) {
    // In level1, Rows and Gains have the same top-left origin. Keep their
    // transforms aligned while Play and Tick animate the individual children.
    O board = obj(ui, tally);
    const float h = n * 105.f - 12.f; // 93-unit rows and 12-unit gaps
    const float fit = std::min(1.f, 560.f / h);
    for (int offset : {tallyRows, gains}) {
        if (O root = obj(board, offset)) {
            scale(root, fit, fit);
            // Keep the score column under TOTAL, just left of the gain heading.
            anchor(root, 1000.f + 602.f * (1.f - fit), -222.f);
        }
    }

    O screen = obj(ui, results);
    if (O labels = field(screen, "labels")) active(labels, n <= 4);
    if (O rows = obj(screen, resultRows)) {
        // Above the rematch message, centered in the 1920-wide results frame.
        const float total = n * 102.f - 9.f;
        // The native RED / BLUE score bar spans y=165..237. Keep team
        // rows in the original 255..815 rectangle even at eight players.
        const float s = std::min(1.f, (teams ? 560.f : 620.f) / total);
        V2 delta{1230.f, n > 4 ? total : 560.f};
        invoke(rows, "set_sizeDelta", {&delta});
        scale(rows, s, s);
        const float center = teams ? 535.f : 500.f;
        anchor(rows, 960.f - 615.f * s, n > 4 ? -center + total * s / 2.f : -255.f);
    }
}

void fitStaticPortraits(O ui, int n) {
    // MatchHud.Bind fills UiPool<UiHudPlate>.items in player order. Only
    // P1–P4 have cameras with transparent margins in the 304×171 viewport.
    O items = obj(obj(ui, platePool), poolItems);
    O plates = obj(items, 0x10); // List<UiHudPlate>._items
    const int count = std::min({n, 8, len(items), len(plates)});
    for (int i = 4; i < count; ++i) {
        O image = obj(item(plates, i), portraitImage);
        O rect = transform(image);
        if (!rect) continue;
        // All shipped fallback sprites are square. The portrait uses a
        // top-left pivot inside a 360×150 plate. The heart starts at x=124.
        V2 size{108.f, 108.f};
        invoke(rect, "set_sizeDelta", {&size});
        anchor(image, 10.f, -21.f);
    }
}

void onBind(O hud, O sim, O method) {
    const int n = playerCount(sim);
    O ui = obj(hud, hudUi);
    if (ui && n > 0 && n <= 8 && (n > 4 || len(obj(ui, cursors)) > 4)) {
        prepareHands(hud, ui, n);
        // The ctor initializes lastLevels from a four-int constant. Both the
        // inlined and out-of-line level-up paths use this array's length.
        O old = obj(hud, lastLevels);
        if (len(old) < n) {
            O levels = newArray(old, n);
            if (len(levels) == n) {
                for (int i = 0; i < n; ++i) item<int>(levels, i) = -1;
                put(hud, lastLevels, levels);
            }
        }
        layoutRows(ui, n, teamPlayers(sim) > 0);
    }
    bind(hud, sim, method);
    if (ui && n > 4) fitStaticPortraits(ui, n);
}

// FillTally sorts by the previous round's score. Capture the fighter for
// each displayed row before the inlined Entry construction discards its
// slot. Entry.rank is the animation destination, not a player ID.
struct TallyEntry { int start, place, bonus, team, rank; };
static_assert(sizeof(TallyEntry) == 20);
struct TallyOrder {
    int captured{};
    int sides[8]{};
};
TallyOrder order;

void onRow(O hud, O view, O fighter, O rank, O score, bool live, O method) {
    const int n = teamPlayers(obj(hud, boundSim));
    if (n && fighter) {
        const int index = len(obj(hud, addr::MatchHud_tallyEntries));
        if (index == 0) order.captured = 0;
        const int side = sideOf(n, at<int>(fighter, fighterSlot));
        if (index == order.captured && index < n && side >= 0)
            order.sides[order.captured++] = side;
    }
    bindRow(hud, view, fighter, rank, score, live, method);
}

void onPlayTally(O screen, O entries, O titles, O audio, O method) {
    // Both calls in FillTally supply List<Entry>. Play copies this into
    // its own list, and Tick only counts team 0 or 1 towards the two bars.
    const int n = len(entries);
    O items = obj(entries, 0x10);
    if (screen && at<bool>(screen, 0xC8) && n >= 2 && n == order.captured && len(items) >= n)
        for (int i = 0; i < n; ++i) item<TallyEntry>(items, i).team = order.sides[i];
    order.captured = 0;
    playTally(screen, entries, titles, audio, method);
}

void onTickTally(O screen, float elapsed, float window, O method) {
    const int n = len(obj(screen, 0x90)); // TallyScreen.entries
    O motion = obj(screen, 0x48);
    if (!motion || n <= 4 || n > 8) return tickTally(screen, elapsed, window, method);
    // Fit n-1 transitions in the original three gaps. Tick and its nested
    // gain, heading and sound callbacks read these fields synchronously.
    // Restore the shared asset on return. Hold time, score merging and the
    // simulation's round-end window keep their native duration.
    const float factor = 3.f / (n - 1);
    auto& rows = at<float>(motion, 0x1C);
    auto& gainsStep = at<float>(motion, 0x38);
    auto& exitStep = at<float>(motion, 0x60);
    ScopedValue rowGap(rows, rows * factor);
    ScopedValue gainGap(gainsStep, gainsStep * factor);
    ScopedValue exitGap(exitStep, exitStep * factor);
    tickTally(screen, elapsed, window, method);
}

struct TeamResults {
    O sim, header;
    int n;
    int scores[8]{};
    int points[2]{};

    TeamResults(O match, O title, int count) : sim(match), header(title), n(count) {
        for (int i = 0; i < n; ++i) {
            scores[i] = matchTotal(sim, i, nullptr);
            points[sideOf(n, i)] += scores[i];
        }
    }
    const char* heading() const {
        if (points[0] == points[1]) return "DRAW";
        return points[0] > points[1] ? "RED WINS" : "BLUE WINS";
    }
    int rank(int side) const {
        return points[side] < points[1-side] ? 2 : 1;
    }
    int key(int slot) const {
        // OrderByDescending: winner first (red first on a draw), then
        // individual score within each side. Equal scores keep slot order.
        const int first = int(points[1] > points[0]);
        int k = sideOf(n, slot) == first ? n : 0;
        for (int i = 0; i < n; ++i) k += scores[i] < scores[slot];
        return k;
    }
};

// Only the synchronous FillResults call uses this snapshot. No managed
// references survive a frame, and the shared tally sort remains untouched.
TeamResults* showing = nullptr;

void onFillResults(O hud, O sim, O method) {
    if (!customTeams(sim)) return fillResults(hud, sim, method);
    O screen = obj(obj(hud, hudUi), results);
    TeamResults outcome(sim, obj(screen, 0x38), playerCount(sim));
    ScopedValue current(showing, &outcome);
    fillResults(hud, sim, method);
}

void onShowHeader(O header, O title, O letters, O symbols, O method) {
    if (showing && header && header == showing->header)
        title = str(showing->heading());
    showHeader(header, title, letters, symbols, method);
}

int onSortKey(O closure, O fighter, O method) {
    // The tally and results sort keys share the same native address.
    if (showing && obj(closure, 0x10) == showing->sim && fighter) {
        const int slot = at<int>(fighter, fighterSlot);
        if (slot >= 0 && slot < showing->n) return showing->key(slot);
    }
    return sortKey(closure, fighter, method);
}

int onPlace(O sim, O fighter, O method) {
    // Native Place calls TeamTotal(slot / 2) and TeamTotal(1 - slot / 2).
    if (showing && sim == showing->sim && fighter) {
        const int side = sideOf(showing->n, at<int>(fighter, fighterSlot));
        if (side >= 0) return showing->rank(side);
    }
    return place(sim, fighter, method);
}

bool onShowStage(O hud, O sim, O method) {
    const bool useStage = playerCount(sim) <= 4 && !customTeams(sim);
    O labels = field(obj(obj(hud, hudUi), results), "labels");
    if (labels) active(labels, useStage);
    if (useStage) return showStage(hud, sim, method);
    // ResultsStage has four pedestals and ResultsPlaces assumes 2v2.
    // Returning false uses the native list, totals, buttons and online UI.
    fn<void (*)(O, O)>(addr::MatchHud_CloseStage)(hud, nullptr); // MatchHud.CloseStage
    return false;
}
} // namespace

void installHud() {
    matchTotal = fn<decltype(matchTotal)>(addr::MatchSim_Total); // MatchSim.Total
    // Both loops also check MatchSim.PlayerSlots on each iteration.
    patch(addr::MatchHud_ResetHands_site1, 4, 8); // MatchHud.ResetHands
    patch(addr::MatchHud_ShowPlayersHands_site1, 4, 8); // MatchHud.ShowPlayersHands
    hook(addr::MatchHud_Bind, onBind, bind);
    hook(addr::MatchHud_TeamOf, onHudTeamOf, hudTeamOf);
    hook(addr::MatchHud_Row, onRow, bindRow);
    hook(addr::TallyScreen_Play, onPlayTally, playTally);
    hook(addr::TallyScreen_Tick, onTickTally, tickTally);
    hook(addr::MatchHud_FillResults, onFillResults, fillResults);
    hook(addr::UiHeader3D_Show, onShowHeader, showHeader);
    hook(addr::MatchHud_CompareTeamTotals, onSortKey, sortKey);
    hook(addr::MatchHud_Place, onPlace, place);
    hook(addr::MatchHud_ShowStage, onShowStage, showStage);
    hook(addr::UiPaletteDef_Player, onPlayer, player);
    hook(addr::HudPlateDef_SlotFill, onSlotFill, slotFill);
    hook(addr::FighterView_TeamColour, onTeamColour, teamColour);
    hook(addr::FighterPreviews_Pose, onPosePreview, posePreview);
    hook(addr::GhostView_Paint, onGhostPaint, ghostPaint);
    hook(addr::GhostView_cctor, onGhostInit, ghostInit);
}
} // namespace vp
