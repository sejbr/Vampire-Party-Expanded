#pragma once
#include "vp.hpp"
#include <unordered_set>

namespace vp::discovery {
// A manual Browse request and Quick Play use the same SteamRooms.Discover
// machinery. The delegate attached to that particular request distinguishes
// them, including when a queued request starts after the menu has changed.
enum class Search { automatic, first, continued };
inline Search searchKind(O request) {
    O done=field(request,"done");
    if(!done) return Search::automatic;
    O callback=fn<O>(addr::OnlineRoom_BrowseCallback);
    if(field(done,"method_ptr")==callback) return Search::first;
    // BrowseSearch can now accumulate several batches before invoking the
    // final delegate. A Quick Play callback must never widen its filters.
    O target=field(done,"m_target");
    const int pass=target?offset(target,"pass"):-1;
    if(pass<0) return Search::automatic;
    O finalCallback=field(target,"done");
    if(!finalCallback || field(finalCallback,"method_ptr")!=callback) return Search::automatic;
    return at<int>(target,pass)>0 ? Search::continued : Search::first;
}

inline std::string modVersion() {
    return utf8(fn<O(*)(O)>(addr::RoomCode_get_CurrentVersion)(nullptr));
}
inline std::string stockFor(const std::string& version) {
    // Keep the installed game version and runtime. An unknown protocol
    // or format must leave the game's normal discovery filters intact.
    constexpr char suffix[]="-IL2CPP-p112";
    if(version.size()<sizeof(suffix) || !version.ends_with(suffix)) return {};
    return version.substr(0,version.size()-3)+std::to_string(addr::nativeProtocol);
}
inline std::string stockVersion() {return stockFor(modVersion());}
inline bool checkVersion() {return !stockVersion().empty();}

// Unity processes lobby results and the browser UI on the game thread.
// Keep only IDs from the latest manual search, never managed references.
inline thread_local std::unordered_set<uint64_t> stockRooms;
inline void clear() {stockRooms.clear();}
inline bool isUnmodded(uint64_t lobby) {return stockRooms.contains(lobby);}
inline bool recordVersion(uint64_t lobby,const std::string& version) {
    if(lobby && !version.empty() && version==stockVersion()) {
        stockRooms.insert(lobby);
        return true;
    }
    stockRooms.erase(lobby);
    return false;
}

enum class Phase { normal, request, results, reading };
struct Context {
    Phase phase{};
    uint64_t lobby{};
};
inline thread_local Context active;
struct Scope {
    Context saved=active;
    explicit Scope(Phase phase,uint64_t lobby=0) {active={phase,lobby};}
    ~Scope() {active=saved;}
};

inline void (*request)(O,O,O);
inline void (*filter)(O,O,int,O);
inline void (*results)(O,int,bool,O);
inline void (*complete)(O,O,int,O);
inline O (*getData)(uint64_t,O,O);
// Windows x64 passes the large Nullable<PublicRoom> result by hidden
// output pointer and the Nullable<OnlineMode> argument in one register.
using Read=O(*)(O,uint64_t,O,uint64_t,int,O,int,O);
inline Read read;
using ReadWithFull=O(*)(O,uint64_t,O,uint64_t,int,O,int,O,bool,O);
inline ReadWithFull readWithFull;

inline void onRequest(O closure,O finish,O method) {
    Scope scope(searchKind(closure)!=Search::automatic?Phase::request:Phase::normal);
    log("Searching public rooms (%s)",active.phase==Phase::request?"Browse":"Quick Play");
    request(closure,finish,method);
}
inline void onFilter(O key,O value,int comparison,O method) {
    // Steam combines exact-match filters with AND. Preserve public, open,
    // mode and slot filters. Only Browse can consider both wire versions.
    if(active.phase==Phase::request && comparison==0 && utf8(key)=="vp_version" &&
       utf8(value)==modVersion() && checkVersion()) {
        log("Browse includes standard rooms for this game version");
        return;
    }
    filter(key,value,comparison,method);
}
inline void onResults(O closure,int count,bool failed,O method) {
    const auto kind=searchKind(closure);
    const bool browsing=kind!=Search::automatic;
    if(kind==Search::first && !failed) clear();
    Scope scope(browsing?Phase::results:Phase::normal);
    results(closure,count,failed,method);
    if(browsing) log("Browse results: %d candidates, %zu unmodded, failed=%d",count,stockRooms.size(),failed);
}
inline void onComplete(O closure,O rooms,int error,O method) {
    // Drop the read context before handing the list to the UI, including
    // any nested join or new search initiated by that callback.
    Scope scope(Phase::normal);
    complete(closure,rooms,error,method);
}
inline O onRead(O output,uint64_t lobby,O data,uint64_t mode,int seats,O ping,int proximity,O method) {
    Scope scope(active.phase==Phase::results?Phase::reading:Phase::normal,lobby);
    return read(output,lobby,data,mode,seats,ping,proximity,method);
}
inline O onReadWithFull(O output,uint64_t lobby,O data,uint64_t mode,int seats,O ping,int proximity,
                        O rejected,bool includeFull,O method) {
    Scope scope(active.phase==Phase::results?Phase::reading:Phase::normal,lobby);
    return readWithFull(output,lobby,data,mode,seats,ping,proximity,rejected,includeFull,method);
}
inline O onGetData(uint64_t lobby,O key,O method) {
    O actual=getData(lobby,key,method);
    if(active.phase!=Phase::reading || lobby!=active.lobby || utf8(key)!="vp_version") return actual;
    // PublicRoom.Read checks exact equality. Let it parse this display-only
    // row while preserving all other checks. Lobby metadata, join checks,
    // handshake and automatic matchmaking continue to use their real values.
    if(recordVersion(lobby,utf8(actual))) return fn<O(*)(O)>(addr::RoomCode_get_CurrentVersion)(nullptr);
    return actual;
}
inline void install() {
    hook(addr::SteamRooms_DiscoverRequest,onRequest,request);
    hook(addr::SteamMatchmaking_AddRequestLobbyListStringFilter,onFilter,filter);
    hook(addr::SteamRooms_DiscoverResults,onResults,results);
    hook(addr::OnlineRoom_BrowseCallback,onComplete,complete);
    if(addr::readIncludesFull) hook(addr::PublicRoom_Read,onReadWithFull,readWithFull);
    else hook(addr::PublicRoom_Read,onRead,read);
    hook(addr::SteamMatchmaking_GetLobbyData,onGetData,getData);
}
} // namespace vp::discovery
