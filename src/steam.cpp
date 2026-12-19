#include "vp.hpp"
#include "discovery.hpp"
#include "join_guard.hpp"
#include <windows.h>

namespace vp {
namespace {
// SteamRooms.Enter is shared by the lobby owner and joining players.
using Enter=void(*)(O,uint64_t,O,int,O);
Enter originalEnter;
void (*originalPresence)(O,O);
void (*originalLeave)(O,O);
void (*originalListing)(O,bool,O,int,int,O);
int (*originalQuality)(O,O);
constexpr char cheerKey[]="vp_cheer";
struct CheerState {
    uint64_t lobby{},lastPoll{};
    bool owner{};
    std::string seen;
};
CheerState cheerState;

// SteamRooms grew search and listing fields in 1.0.7. Read by name so an
// unrelated new field cannot turn a search object into a lobby ID.
uint64_t currentLobby(O rooms) {
    const int lobby=offset(rooms,"<Lobby>k__BackingField");
    return lobby>=0 ? at<uint64_t>(rooms,lobby) : 0;
}

struct Steam {
    bool owner(O rooms) const {return fn<bool(*)(O,O)>(addr::SteamRooms_get_IsOwner)(rooms,nullptr);}
    int limit(uint64_t id) const {return fn<int(*)(uint64_t,O)>(addr::SteamMatchmaking_GetLobbyMemberLimit)(id,nullptr);}
    bool setLimit(uint64_t id,int n) const {
        return fn<bool(*)(uint64_t,int,O)>(addr::SteamMatchmaking_SetLobbyMemberLimit)(id,n,nullptr);
    }
    bool setData(uint64_t id,const char* key,const char* value) const {
        return fn<bool(*)(uint64_t,O,O,O)>(addr::SteamMatchmaking_SetLobbyData)(id,str(key),str(value),nullptr);
    }
    std::string data(uint64_t id,const char* key) const {
        return utf8(fn<O(*)(uint64_t,O,O)>(addr::SteamMatchmaking_GetLobbyData)(id,str(key),nullptr));
    }
    bool presence(const char* key,const char* value) const {
        return fn<bool(*)(O,O,O)>(addr::SteamFriends_SetRichPresence)(str(key),str(value),nullptr);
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
    const int inMatch=offset(rooms,"inMatch");
    if(inMatch<0) return;
    std::string status=at<bool>(rooms,inMatch) ? "In a match" : "In a room";
    status+=" ("+std::to_string(limit)+" seats)";
    if(!steam.presence("status",status.c_str())) log("Steam room status unavailable");
}

template<class Api>
int advertisedSeats(Api& steam,uint64_t lobby) {
    // Public rooms can have one extra Steam slot solely for discovery.
    const auto cap=steam.data(lobby,"vp_max_players");
    return cap.size()==1 && cap[0]>='2' && cap[0]<='8' ? cap[0]-'0' : steam.limit(lobby);
}

void onPresence(O rooms,O method) {
    originalPresence(rooms,method);
    // SteamRooms refreshes status on entry, member changes and match transitions.
    // Preserve the game's connect string, group ID and real member count.
    const uint64_t lobby=currentLobby(rooms);
    Steam steam;
    if(lobby) publishStatus(steam,rooms,advertisedSeats(steam,lobby));
}

template<class Api>
void publishCapacity(Api& steam,O rooms,uint64_t lobby,int requested) {
    if(!lobby || currentLobby(rooms)!=lobby) return;
    const bool host=steam.owner(rooms);
    int limit=host ? steam.limit(lobby) : advertisedSeats(steam,lobby);
    // Enter can publish the listing before returning. Preserve a discovery
    // slot only when Steam and the game's own listing agree it was reserved.
    if(host && addr::listingLimits && limit==requested+1) {
        O listing=field(rooms,"listing");
        int cached=offset(listing,"memberLimit");
        if(cached>=0 && at<int>(listing,cached)==limit) limit=requested;
    }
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
    if(lobby && currentLobby(rooms)==lobby) {
        // Baseline on entry so joining a room doesn't replay a past cheer.
        cheerState={lobby,GetTickCount64(),steam.owner(rooms),steam.data(lobby,cheerKey)};
    }
}
void onLeaveSteam(O rooms,O info) {
    cheerState={};
    originalLeave(rooms,info);
}

// The game already subtracts reserved seats from the free count. Include
// reservations on the occupied side too, so capacity stays constant while
// a new guest is still choosing a slot. Steam member counts are independent.
void onListing(O rooms,bool visible,O host,int players,int freeSeats,O method) {
    if(visible && freeSeats>=0 && freeSeats<=capacity() && players>=0)
        players=std::max(players,capacity()-freeSeats);
    originalListing(rooms,visible,host,players,freeSeats,method);
}

int onQuality(O listing,O method) {
    browser::Page::capture(listing);
    return originalQuality(listing,method);
}
}
void steamCheer(bool hostTriggered) {
    Steam steam;
    if(tickCheer(steam,cheerState,GetTickCount64(),hostTriggered)) showCelebration();
}
void installSteam() {
    discovery::install();
    join_guard::install();
    // Accept a larger listing even if our own host
    // preference is lower, while preserving the original validation.
    patch(addr::PublicRoom_Count_site1,0x34,0x38); // PublicRoom.Count: ASCII '4' -> '8'
    patch(addr::PublicRoom_Read_site1,0x34,0x38); // PublicRoom.Read: players
    patch(addr::PublicRoom_Read_site2,0x34,0x38); // PublicRoom.Read: free seats
    patch(addr::PublicRoom_Read_site3,4,8);       // PublicRoom.Read: players + free
    hook(addr::SteamRooms_Enter,onEnter,originalEnter);
    hook(addr::SteamRooms_SetListing,onListing,originalListing);
    hook(addr::SteamRooms_Leave,onLeaveSteam,originalLeave);
    hook(addr::SteamRooms_UpdatePresence,onPresence,originalPresence);
    hook(addr::PublicRoom_get_QualityIndex,onQuality,originalQuality);
    if(addr::listingLimits) {
        // Old listings use two constants. New listings add the public
        // discovery slot at runtime. Both keep the in-game count at N.
        if(addr::separateFullLimit) limitByte(addr::SteamListing_full,5,1);
        limitByte(addr::SteamListing_open,4);
        limitByte(addr::SteamListing_limit,4);
        limitByte(addr::SteamRooms_limit,4);
        // A guest has not received the host's seat count at this point.
        patch(addr::SteamRooms_joinLimit,4,8);
        patch(addr::SteamRooms_codeLimit,4,8);
    }
}
}
