#include "vp.hpp"
#include <windows.h>

namespace vp {
namespace {
// SteamRooms.Enter is shared by the lobby owner and joining players.
using Enter=void(*)(O,uint64_t,O,int,O);
Enter originalEnter;
void (*originalPresence)(O,O);
void (*originalLeave)(O,O);
constexpr char cheerKey[]="vp_cheer";
struct CheerState {
    uint64_t lobby{},lastPoll{};
    bool owner{};
    std::string seen;
};
CheerState cheerState;

struct Steam {
    bool owner(O rooms) const {return fn<bool(*)(O,O)>(0x2B45DE0)(rooms,nullptr);}
    int limit(uint64_t id) const {return fn<int(*)(uint64_t,O)>(0x527110)(id,nullptr);}
    bool setLimit(uint64_t id,int n) const {
        return fn<bool(*)(uint64_t,int,O)>(0x527A20)(id,n,nullptr);
    }
    bool setData(uint64_t id,const char* key,const char* value) const {
        return fn<bool(*)(uint64_t,O,O,O)>(0x5275C0)(id,str(key),str(value),nullptr);
    }
    std::string data(uint64_t id,const char* key) const {
        return utf8(fn<O(*)(uint64_t,O,O)>(0x526D70)(id,str(key),nullptr));
    }
    bool presence(const char* key,const char* value) const {
        return fn<bool(*)(O,O,O)>(0x5054D0)(str(key),str(value),nullptr);
    }
};

template<class Api>
bool tickCheer(Api& steam,CheerState& room,uint64_t now,bool trigger) {
    if(!room.lobby) return false;
    if(room.owner) {
        if(trigger && !steam.setData(room.lobby,cheerKey,std::to_string(now).c_str()))
            log("Lobby celebration was only played locally");
        return false;
    }
    if(now-room.lastPoll<250) return false;
    room.lastPoll=now;
    const auto value=steam.data(room.lobby,cheerKey);
    if(value.empty() || value==room.seen || value.size()>20 ||
       value.find_first_not_of("0123456789")!=std::string::npos) return false;
    room.seen=value;
    return true;
}

template<class Api>
void publishStatus(Api& steam,O rooms,int limit) {
    if(limit<2 || limit>8) return;
    std::string status=at<bool>(rooms,0x3c) ? "In a match" : "In a room";
    status+=" ("+std::to_string(limit)+" seats)";
    if(!steam.presence("status",status.c_str())) log("Steam room status unavailable");
}

void onPresence(O rooms,O method) {
    originalPresence(rooms,method);
    // SteamRooms refreshes status on entry, member changes and match transitions.
    // Preserve the game's connect string, group ID and real member count.
    const uint64_t lobby=at<uint64_t>(rooms,0x40);
    Steam steam;
    if(lobby) publishStatus(steam,rooms,steam.limit(lobby));
}

template<class Api>
void publishCapacity(Api& steam,O rooms,uint64_t lobby,int requested) {
    if(!lobby || !rooms || at<uint64_t>(rooms,0x40)!=lobby) return;
    const bool host=steam.owner(rooms);
    int limit=steam.limit(lobby);
    // CreateLobby already receives the requested count. Check what Steam
    // accepted. Only the lobby owner may correct it or publish metadata.
    if(host && limit!=requested) {
        if(!steam.setLimit(lobby,requested)) {
            log("Steam declined the lobby limit %d (reported %d)",requested,limit);
            return;
        }
        limit=requested;
        publishStatus(steam,rooms,limit);
    }
    if(limit<2 || limit>8) {
        log("Steam has not reported a valid lobby capacity");
        return;
    }
    constexpr char key[]="vp_max_players";
    const char value[]={char('0'+limit),0};
    if(host && !steam.setData(lobby,key,value)) log("Steam lobby capacity metadata unavailable");
    // The game's steam_player_group_size remains the real member count.
    // SteamRooms.Leave clears the additional Rich Presence key as well.
    bool sent=steam.presence(key,value);
    log("Steam %s, lobby capacity %d, capacity presence %s",
        host?"host":"guest",limit,sent?"published":"unavailable");
}
void onEnter(O rooms,uint64_t lobby,O code,int mode,O info) {
    originalEnter(rooms,lobby,code,mode,info);
    Steam steam;
    publishCapacity(steam,rooms,lobby,capacity());
    if(lobby && at<uint64_t>(rooms,0x40)==lobby) {
        // Baseline on entry so joining a room doesn't replay a past cheer.
        cheerState={lobby,GetTickCount64(),steam.owner(rooms),steam.data(lobby,cheerKey)};
    }
}
void onLeaveSteam(O rooms,O info) {
    cheerState={};
    originalLeave(rooms,info);
}
}
void steamCheer(bool hostTriggered) {
    Steam steam;
    if(tickCheer(steam,cheerState,GetTickCount64(),hostTriggered)) showCelebration();
}
void installSteam() {
    hook(0x2B44CE0,onEnter,originalEnter);
    hook(0x2B45210,onLeaveSteam,originalLeave);
    hook(0x2B457F0,onPresence,originalPresence);
}
}
