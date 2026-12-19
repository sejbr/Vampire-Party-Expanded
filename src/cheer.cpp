#include "cheer.hpp"
#include <windows.h>

namespace vp {
namespace {
void (*gameUpdate)(O,O);
cheer::Combo combo;
bool hostOrLocal(O flow) {
    O session=obj(obj(flow,addr::GameFlow_Online),addr::OnlineRoom_Session); // OnlineRoom.Session
    if(!session) session=obj(obj(flow,addr::GameFlow_playing),addr::OnlineMatch_session); // OnlineMatch.Session
    O fe=front();
    return cheer::canTrigger(session!=nullptr,session && fn<bool(*)(O,O)>(addr::NetSession_get_IsHost)(session,nullptr),
                             fe && at<bool>(fe,addr::FrontEnd_online),fe && at<bool>(fe,addr::FrontEnd_roomHost));
}
bool checkCode(O flow) {
    // Unity Input System reads the focused game's keyboard. No OS keyboard
    // hooks, text capture or per-key messages are needed.
    const auto focused=fn<bool(*)(O)>(addr::Application_get_isFocused);
    if(!focused(nullptr) || !hostOrLocal(flow)) {combo={};return false;}
    O keyboard=fn<O(*)(O)>(addr::Keyboard_get_current)(nullptr);
    if(!keyboard) {combo={};return false;}
    const auto pressed=fn<bool(*)(O,O)>(addr::ButtonControl_get_wasPressedThisFrame);
    const Rva controls[]={addr::Keyboard_get_upArrowKey,addr::Keyboard_get_downArrowKey,addr::Keyboard_get_leftArrowKey,addr::Keyboard_get_rightArrowKey,addr::Keyboard_get_bKey,addr::Keyboard_get_aKey};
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
        O any=fn<O(*)(O,O)>(addr::Keyboard_get_anyKey)(keyboard,nullptr);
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
void installCheer() {hook(addr::GameFlow_Update,updateGame,gameUpdate);}
}
