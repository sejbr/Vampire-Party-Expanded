#include "teams.hpp"
#include "browser.hpp"

namespace vp {
namespace {
// FrontEnd in Steam build 27531002. Section 0 is Gameplay.
const int& online = addr::FrontEnd_online;
const int& settingsSection = addr::FrontEnd_settingsSection;
constexpr int listItems = 0x10;
constexpr int listSize = 0x18;
constexpr int rowAction = 0x20;
constexpr int invokeImpl = 0x18;
constexpr int onlineLayout = 1;
constexpr int onlineBetaLayout = 3;

using Rows = O (*)(O, O);
using DrawList = void (*)(O, O, O, O, int, O);
using Step = void (*)(O, int, O);
using Shortcut = O (*)(O, int, O, O, O);
Rows originalRows = nullptr;
DrawList originalDrawList = nullptr;
Shortcut originalShortcut = nullptr;

O showShortcut(O fe,int index,O token,O label,O method) {
    // Both the controller shortcut and the pointer use this button.
    O party=obj(fe,addr::FrontEnd_Party);
    if(index==0 && at<int>(fe,addr::FrontEnd_page)==3 && party && at<bool>(party,0x20)) {
        const int n=team::activeCount(party), first=team::split(n);
        const std::string mode=std::to_string(first)+" VS "+std::to_string(n-first);
        label=str(mode.c_str());
    }
    return originalShortcut(fe,index,token,label,method);
}

void stepPlayers(O, int direction, O) {
    O fe = front();
    if (!fe || !direction || at<bool>(fe, online)) return;
    const int next = std::clamp(preference() + (direction > 0 ? 1 : -1), 2, 8);
    if (next != preference()) setPreference(next);
}
void stepTeams(O,int direction,O) {
    O fe=front();
    if(!fe || !direction || at<bool>(fe,online)) return;
    const int n=preference();
    setTeamSplit((team::saved+(direction>0?1:n-1))%n);
}
void stepMapScaling(O,int direction,O) {
    O fe=front();
    if(fe && direction && !at<bool>(fe,online)) setMapScaling(!mapScale::saved);
}

O optionRows(O fe, O method) {
    O rows = originalRows(fe, method);
    if (at<int>(fe, settingsSection) != 0 || !rows || at<bool>(fe, online)) return rows;
    O entries = obj(rows, listItems);
    int count = at<int>(rows, listSize);
    if (count < 1 || count > len(entries)) return rows;

    // Both Handle (inlined) and RowsInput call
    // Row.change.invoke_impl(target, dx, method) then refresh the page.
    // Copy the Rounds delegate so the stock arrow, focus and input paths
    // work for this row without changing Rounds or the native save format.
    O rounds = obj(item(entries, 0), rowAction);
    if (!rounds) return rows;
    using MemberwiseClone = O (*)(O, O);
    using Cycle = O (*)(O, O, O, O);
    auto option=[&](const char* label,const std::string& value,Step step)->O {
        O action = fn<MemberwiseClone>(addr::Object_MemberwiseClone)(rounds, nullptr);
        if (!action || action == rounds) return nullptr;
        at<Step>(action, invokeImpl) = step;
        return fn<Cycle>(addr::FrontEnd_Cycle)(str(label),str(value.c_str()),action,nullptr);
    };
    const int n=preference(), first=team::split(n);
    std::string value=team::saved?"":"Auto ";
    value+=std::to_string(first)+"v"+std::to_string(n-first);
    const std::array<O,3> extra{
        option("Max Players",std::to_string(n),stepPlayers),
        option("Team Split",value,stepTeams),
        option("Map Scaling",mapScale::saved?"On":"Off",stepMapScaling)
    };
    if(std::find(extra.begin(),extra.end(),nullptr)!=extra.end()) return rows;

    // Use the same closed List<Row>.Add as OptionRows, including its
    // initialized MethodInfo. Add may grow the backing array.
    using AddRow = void (*)(O, O, O);
    for(O row:extra)
        fn<AddRow>(addr::List_AddRow)(rows,row,*fn<O*>(addr::List_AddRow_info));
    entries = obj(rows, listItems);
    for (int i=count-1;i>=0;--i) setItem(entries,i+int(extra.size()),item(entries,i));
    for (int i=0;i<int(extra.size());++i) setItem(entries,i,extra[i]);
    return rows;
}

void drawList(O fe, O title, O items, O message, int layout, O method) {
    // DrawOnline builds ValueTuple<string,string,bool>[] with Host first
    // in the classic layout. OnlineBeta starts with Quick Play, then Host
    // and Host Public. Keep Quick Play and Browse unchanged.
    // Newer browsers can add Host Public Game next to Refresh.
    const bool browseHost=(layout==0 || layout==4) && len(items)==2 &&
        addr::hasBrowseHost && browser::Page::active;
    if (layout == onlineLayout || layout == onlineBetaLayout || browseHost) {
        const int first = layout == onlineLayout ? 0 : 1;
        const int last = layout == onlineBetaLayout ? 2 : first;
        for (int i = first; i <= last && i < len(items); ++i) {
            const int value = 0x28 + i * 0x18;
            if (!obj(items, value)) {
                const std::string seats = "(" + std::to_string(capacity()) + "P)";
                put(items, value, str(seats.c_str()));
            }
        }
    }
    originalDrawList(fe, title, items, message, layout, method);
}
}

void installSettings() {
    hook(addr::FrontEnd_ShowShortcut,showShortcut,originalShortcut);
    hook(addr::FrontEnd_OptionRows, optionRows, originalRows);
    hook(addr::FrontEnd_DrawList, drawList, originalDrawList);
}
}
