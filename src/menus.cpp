#include "teams.hpp"
#include <cstdio>

namespace vp {
namespace {
// FrontEndUi and its four serialized screens, build 27518159.
constexpr int kUi = 0x328, kMembers = 0x50, kHands = 0x60, kTokens = 0x68;
constexpr int kPlayers = 0xC0, kArena = 0xC8, kFighters = 0xD0, kWeapons = 0xD8;
constexpr int kSetupCards = 0x38, kTeamLabels = 0x40, kSelectCards = 0x68;
constexpr int kMemberRows = 0x20, kCardBaseScale = 0xE0;
constexpr int kParty = 0x360, kSlots = 0x10, kTeams = 0x20, kCardRow = 0x70;
constexpr int kSeats = 8;

struct Placement { float x, y, scale; };

// The frame is 1920x1080 in UI units. Leave room for the title through y=192
// and the join prompt at y=837. Keep the four original centers exactly.
constexpr Placement placement(int count, int i, bool selection) {
    if (count <= 4) {
        const float first = count == 4 ? 255.f : 960.f - 235.5f * (count - 1);
        return {first + 471.f * i, -522.f, 1.f};
    }
    const int split = (count + 1) / 2;
    const bool lower = i >= split;
    const int n = lower ? count - split : split;
    const int column = lower ? i - split : i;
    const float relative = column - 0.5f * (n - 1);
    if (selection)
        return {960.f + relative * 212.f, lower ? -190.f : 0.f, 0.475f};
    return {960.f + relative * 264.f, lower ? -674.f : -354.f, 0.50f};
}

// Keep each side together, in active slot order, even for a 1v7 split.
// Up to four cards fit across. Larger teams wrap independently, centering
// the second row below their own heading instead of mixing the two colors.
struct TeamLayout {
    int count, red;
    bool selection;

    int size(bool blue) const { return blue ? count-red : red; }
    int columns(bool blue) const {
        return count > 4 ? (size(blue)+1)/2 : size(blue);
    }
    float step() const {
        if (selection) return count > 4 ? 212.f : 450.f;
        return count > 4 ? 248.f : 471.f;
    }
    float center(bool blue) const {
        const float mid = !selection && count == 4 ? 961.5f : 960.f;
        const float gap = count > 4 ? 84.f : 0.f;
        return mid + (blue ? .5f : -.5f)*(columns(!blue)*step()+gap);
    }
    float soloOffset(bool blue) const {
        if (count <= 4 || size(blue) != 1) return 0.f;
        return selection ? -95.f : -157.f;
    }
    Placement card(int i) const {
        const bool blue = i >= red;
        const int col = blue ? i-red : i;
        const int width = columns(blue);
        const bool lower = col >= width;
        const int row = lower ? size(blue)-width : width;
        const float x = center(blue) + step()*(col-(lower ? width : 0)-.5f*(row-1));
        if (count <= 4) return {x,selection ? 0.f : -522.f,1.f};
        const float top = selection ? 0.f : -360.f;
        const float bottom = selection ? -190.f : -674.f;
        return {x,(lower ? bottom : top)+soloOffset(blue),selection ? .475f : .49f};
    }
    Placement label(bool blue) const {
        const float s = selection || count > 4 ? .8f : 1.f;
        return {center(blue)-225.f*s,(selection ? 50.f : -165.f)+soloOffset(blue),s};
    }
};

O slotParent(O card) {
    O rect = transform(card);
    return rect ? fn<O(*)(O,O)>(0x2642EB0)(rect, nullptr) : nullptr; // Transform.parent
}

// The two stock UiText labels have the game's red and blue tints. Move
// them with the current panel so KeepCards also fades them with the cards.
void headings(O players, O panel, const TeamLayout& layout) {
    O labels = obj(players,kTeamLabels);
    if (!panel || len(labels)<2) return;
    for (int i=0; i<2; ++i) {
        O label = item(labels,i);
        if (!label) continue;
        if (slotParent(label) != panel) {
            bool keepWorld = false;
            invoke(transform(label),"SetParent",{panel,&keepWorld});
        }
        int center = 2; // TMPro.HorizontalAlignmentOptions.Center
        invoke(invoke(label,"get_Label"),"set_horizontalAlignment",{&center});
        const auto place = layout.label(i!=0);
        scale(label,place.scale,place.scale);
        anchor(label,place.x,place.y);
        active(label,true);
    }
}

// Each select card lives inside a separate RectTransform. SpreadCards moves
// that parent. Duplicating only its child would stack the two cards together.
O cloneSelectSlot(O card) {
    O parent = slotParent(card);
    if (!parent) return nullptr;
    O slot = clone(parent);
    if (!slot) return nullptr;
    const auto getType = fn<O(*)(O)>(0x355EB0);       // il2cpp_class_get_type
    const auto typeObject = fn<O(*)(O)>(0x46BAD0);    // il2cpp_type_get_object
    O type = typeObject(getType(obj(card,0)));
    // Component.GetComponentInChildren(Type, includeInactive)
    O copy = type ? fn<O(*)(O,O,bool,O)>(0x25FAF10)(slot,type,true,nullptr) : nullptr;
    if (!copy) active(slot,false);
    return copy;
}

// Keep clones in the game's own managed arrays. Hiding excess entries lets
// the same objects survive returning to the options screen or leaving a room.
bool extend(O owner, int fieldOffset, int target, bool wrapped = false) {
    O a = obj(owner,fieldOffset);
    if (len(a) < 4) return false;
    while (len(a) < target) {
        const int i = len(a);
        O source = item(a,i % 4);
        if (!source) return false;
        O copy = wrapped ? cloneSelectSlot(source) : clone(source);
        if (!copy) return false;
        active(copy,false);
        O grown = resize(a,i+1);
        if (!grown) return false;
        setItem(grown,i,copy);
        put(owner,fieldOffset,grown);
        a = grown;
    }
    return true;
}

void hideUnused(O a, int used) {
    for (int i = used; i < len(a); ++i) active(item(a,i),false);
}

void layoutSetup(O players, int count, O config) {
    O cards = obj(players,kSetupCards);
    if (len(cards)<count) return;
    const int playing = config && at<bool>(config,kTeams) ? team::activeCount(config) : 0;
    const TeamLayout layout{playing,team::split(playing),false};
    const bool grouped = playing>=2;
    O slots = obj(config,kSlots);
    hideUnused(cards,count);
    int rank = 0;
    for (int i = 0; i < count; ++i) {
        O card = item(cards,i);
        if (grouped && (i>=len(slots) || !team::active(item(slots,i)))) {
            active(card,false);
            continue;
        }
        const auto place = grouped ? layout.card(rank++) : placement(count,i,false);
        // UiPlayerCard.Update multiplies this cached base by the pop animation.
        at<V3>(card,kCardBaseScale) = {place.scale,place.scale,1.f};
        scale(card,place.scale,place.scale);
        anchor(card,place.x,place.y);
        active(card,true);
    }
    if (grouped) headings(players,slotParent(item(cards,0)),layout);
    else hideUnused(obj(players,kTeamLabels),0);
}

void (*originalPlayerPage)(O,O);
void drawPlayerPage(O fe, O method) {
    // Both the host toggle and guest snapshots invalidate the page. Position
    // the cards before the game binds their arrows and input targets.
    layoutSetup(obj(obj(fe,kUi),kPlayers),capacity(),obj(fe,kParty));
    originalPlayerPage(fe,method);
}

using Spread = void(*)(O,O,O);
Spread originalSpread;
void spreadCards(O screen, O shown, O method) {
    originalSpread(screen,shown,method);
    // The original method sets a top-center pivot on each visible slot.
    // It also handles the gap and centering correctly for four or fewer.
    if (!at<bool>(screen,0x60)) return; // Arena voting has no card row.
    O fe = front();
    O config = obj(fe,kParty);
    O players = obj(obj(fe,kUi),kPlayers);
    const bool teams = config && at<bool>(config,kTeams);
    // A guest can receive the selection page without seeing setup first.
    if (!teams) hideUnused(obj(players,kTeamLabels),0);
    if (capacity() <= 4 && !teams) return;
    O cards = obj(screen,kSelectCards);
    const int n = std::min({len(cards),len(shown),kSeats});
    std::array<O,kSeats> visible{};
    int count = 0;
    for (int i = 0; i < n; ++i) {
        if (!item<bool>(shown,i)) continue;
        if (O slot = slotParent(item(cards,i))) visible[count++] = slot;
    }
    const bool grouped = teams && count >= 2;
    const TeamLayout layout{count,team::split(count),true};
    if (grouped) headings(players,obj(screen,kCardRow),layout);
    for (int i = 0; i < count; ++i) {
        const auto place = grouped ? layout.card(i) : placement(count,i,true);
        scale(visible[i],place.scale,place.scale);
        if (grouped || count > 4) anchor(visible[i],place.x,place.y);
    }
}

// TickChips uses this point both to draw the token and to find it for a grab.
// Keep the first four in their normal positions when everyone votes together.
struct Tile { float x,y,width,height; };
using Corner = V2(*)(int,int,Tile,float,float,O);
Corner originalCorner;
V2 tokenCorner(int index,int total,Tile tile,float size,float outset,O method) {
    if (total <= 4) return originalCorner(index,total,tile,size,outset,method);
    if (index < 4) return originalCorner(index,4,tile,size,outset,method);
    V2 pos = originalCorner(index-4,total-4,tile,size,outset,method);
    pos.y += std::clamp(tile.height-size,0.5f*size,size);
    return pos;
}

using Members = void(*)(O,O,int,O,O);
Members originalMembers;
void showMembers(O view, O names, int host, O hostTag, O method) {
    originalMembers(view,names,host,hostTag,method);
    O rows = obj(view,kMemberRows);
    if (len(rows) != kSeats+1) return;
    // A connected member can be unseated or control several local characters.
    const int seats = team::activeCount(obj(front(),kParty));
    int members = 0;
    for (int i = 0; i < len(names); ++i) {
        O name = item(names,i);
        if (name && at<int>(name,0x10) > 0) ++members;
    }
    char text[64];
    std::snprintf(text,sizeof(text),"%d/%d SEATS   %d ONLINE",seats,capacity(),members);
    O footer = item(rows,kSeats);
    active(footer,true);
    fn<void(*)(O,int,O)>(0x2BC40E0)(footer,1,nullptr); // UiText.Tone.Gold
    fn<void(*)(O,O,O)>(0x2BC4140)(footer,str(text),nullptr);
}
} // namespace

void menusChanged(O fe) {
    O ui = obj(fe,kUi);
    if (!ui) return;
    const int count = capacity();
    O players = obj(ui,kPlayers);
    O members = obj(ui,kMembers);
    const std::array<O,3> screens{obj(ui,kArena),obj(ui,kFighters),obj(ui,kWeapons)};
    const int size = count > 4 ? kSeats : 4;
    bool ready = extend(ui,kHands,size) && extend(ui,kTokens,size)
              && extend(players,kSetupCards,size);
    for (O screen : screens) ready = ready && extend(screen,kSelectCards,size,true);
    if (!ready) {
        log("Unable to populate %d menu slots. Check the installed UI assets.",count);
        if (count > 4) setCapacity(4);
        return;
    }
    O hands = obj(ui,kHands);
    hideUnused(hands,count);
    // The cursor pivot is its input tip. Scale around it so extra hands
    // obscure less of the compact controls without changing the hit target.
    const float cursorScale = count > 4 ? 0.8f : 1.f;
    for (int i = 0; i < count; ++i) scale(item(hands,i),cursorScale,cursorScale);
    hideUnused(obj(ui,kTokens),count);
    layoutSetup(players,count,obj(fe,kParty));
    for (O screen : screens) {
        O cards = obj(screen,kSelectCards);
        hideUnused(cards,count);
        if (count <= 4 && len(cards) > 4) {
            for (int i = 0; i < count; ++i) {
                if (O slot = slotParent(item(cards,i))) scale(slot,1.f,1.f);
            }
        }
    }
    // The layout group and content fitter handle inactive rows automatically.
    if (extend(members,kMemberRows,kSeats+1)) {
        // All nine lines fit below the arena tiles at native text size.
        const float factor = count > 4 ? 1.f : 0.8f;
        scale(members,factor,factor);
    } else {
        log("Unable to expand online member list.");
        if (count > 4) setCapacity(4);
    }
}

void installMenus() {
    patch(0x2B805CD,4,8); // FighterPreviews.rigs
    patch(0x2B96AA1,4,8); // PlayerHands.rigs, also used in matches
    hook(0x2B5B1D0,drawPlayerPage,originalPlayerPage);
    hook(0x2BAFF50,spreadCards,originalSpread);
    hook(0x2B9C040,tokenCorner,originalCorner);
    hook(0x2BC2560,showMembers,originalMembers);
}
} // namespace vp
