#include "cheer.hpp"
#include <windows.h>

namespace vp {
namespace {
void (*gameUpdate)(O,O);
cheer::Combo combo;
bool hostOrLocal(O flow) {
    O session=obj(obj(flow,0xC8),0x50); // OnlineRoom.Session
    if(!session) session=obj(obj(flow,0xD8),0x40); // OnlineMatch.Session
    O fe=front();
    return cheer::canTrigger(session!=nullptr,session && fn<bool(*)(O,O)>(0x2B3C9E0)(session,nullptr),
                             fe && at<bool>(fe,0x1C8),fe && at<bool>(fe,0x1C9));
}
bool checkCode(O flow) {
    // Unity Input System reads the focused game's keyboard. No OS keyboard
    // hooks, text capture or per-key messages are needed.
    const auto focused=fn<bool(*)(O)>(0x25A1D70);
    if(!focused(nullptr) || !hostOrLocal(flow)) {combo={};return false;}
    O keyboard=fn<O(*)(O)>(0x1FE4B50)(nullptr);
    if(!keyboard) {combo={};return false;}
    const auto pressed=fn<bool(*)(O,O)>(0x1F3D070);
    constexpr Rva controls[]={0x1FE5290,0x1FE4C50,0x1FE4F00,0x1FE51D0,0x1FE4AD0,0x1FE4A60};
    int current=-1;
    for(int i=0;i<6;++i) {
        O key=fn<O(*)(O,O)>(controls[i])(keyboard,nullptr);
        if(key && pressed(key,nullptr)) {
            if(current!=-1) {combo={};return false;}
            current=i;
        }
    }
    if(current!=-1) return combo.press(cheer::Button(current),GetTickCount64());
    if(combo.cursor) {
        O any=fn<O(*)(O,O)>(0x1F1C3F0)(keyboard,nullptr);
        if(any && pressed(any,nullptr)) combo={};
    }
    return false;
}
void updateGame(O flow,O info) {
    gameUpdate(flow,info);
    const bool trigger=checkCode(flow);
    if(trigger) showCelebration();
    steamCheer(trigger);
    tickCelebration();
}
}
void installCheer() {hook(0x2A26440,updateGame,gameUpdate);}
}
