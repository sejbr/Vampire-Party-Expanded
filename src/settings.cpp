#include "teams.hpp"

namespace vp {
namespace {
// FrontEnd in Steam build 27518159. Section 0 is Gameplay.
constexpr int online = 0x1C8;
constexpr int settingsSection = 0x2C0;
constexpr int listItems = 0x10;
constexpr int listSize = 0x18;
constexpr int rowAction = 0x20;
constexpr int invokeImpl = 0x18;
constexpr int onlineLayout = 1;

using Rows = O (*)(O, O);
using DrawList = void (*)(O, O, O, O, int, O);
using Step = void (*)(O, int, O);
using Shortcut = O (*)(O, int, O, O, O);
Rows originalRows = nullptr;
DrawList originalDrawList = nullptr;
Shortcut originalShortcut = nullptr;

O showShortcut(O fe,int index,O token,O label,O method) {
    // Both the controller shortcut and the pointer use this button.
    O party=obj(fe,0x360);
    if(index==0 && at<int>(fe,0x3A8)==3 && party && at<bool>(party,0x20)) {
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

O optionRows(O fe, O method) {
    O rows = originalRows(fe, method);
    if (at<int>(fe, settingsSection) != 0 || !rows || at<bool>(fe, online)) return rows;
    O entries = obj(rows, listItems);
    int count = at<int>(rows, listSize);
    if (count < 1 || count > len(entries)) return rows;

    // Both Handle (#91745, inlined) and RowsInput (#91762) call
    // Row.change.invoke_impl(target, dx, method) then refresh the page.
    // Copy the Rounds delegate so the stock arrow, focus and input paths
    // work for this row without changing Rounds or the native save format.
    O rounds = obj(item(entries, 0), rowAction);
    if (!rounds) return rows;
    using MemberwiseClone = O (*)(O, O);
    using Cycle = O (*)(O, O, O, O);
    auto option=[&](const char* label,const std::string& value,Step step)->O {
        O action = fn<MemberwiseClone>(0x17C7BF0)(rounds, nullptr);
        if (!action || action == rounds) return nullptr;
        at<Step>(action, invokeImpl) = step;
        return fn<Cycle>(0x2B55C60)(str(label),str(value.c_str()),action,nullptr);
    };
    const int n=preference(), first=team::split(n);
    std::string value=team::saved?"":"Auto ";
    value+=std::to_string(first)+"v"+std::to_string(n-first);
    O row=option("Max Players",std::to_string(n),stepPlayers);
    O splitRow=option("Team Split",value,stepTeams);
    if(!row || !splitRow) return rows;

    // Use the same closed List<Row>.Add as OptionRows, including its
    // initialized MethodInfo. Add may grow the backing array.
    using AddRow = void (*)(O, O, O);
    fn<AddRow>(0x1C1D0)(rows, row, *fn<O*>(0x3896490));
    fn<AddRow>(0x1C1D0)(rows, splitRow, *fn<O*>(0x3896490));
    entries = obj(rows, listItems);
    for (int i = count-1; i >= 0; --i) setItem(entries, i+2, item(entries,i));
    setItem(entries, 0, row);
    setItem(entries, 1, splitRow);
    return rows;
}

void drawList(O fe, O title, O items, O message, int layout, O method) {
    // DrawOnline builds a fresh ValueTuple<string,string,bool>[] with
    // Host first. DrawList displays the optional second string after the
    // translated label. The one-mode Steam build skips the Host submenu.
    if (layout == onlineLayout && len(items) > 0 && !obj(items, 0x28)) {
        const std::string seats = "(" + std::to_string(capacity()) + "P)";
        put(items, 0x28, str(seats.c_str()));
    }
    originalDrawList(fe, title, items, message, layout, method);
}
}

void installSettings() {
    hook(0x2B6E810,showShortcut,originalShortcut);
    hook(0x2B684E0, optionRows, originalRows);
    hook(0x2B59CB0, drawList, originalDrawList);
}
}
