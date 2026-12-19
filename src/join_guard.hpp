#pragma once
#include "vp.hpp"
#include "browser.hpp"

namespace vp::join_guard {
inline constexpr char reason[]="Incompatible unmodded game";
inline void (*browsePress)(O,O,O){};
inline void (*joinPublic)(O,O,O){};
inline void (*drawBrowse)(O,O){};
inline bool (*getFull)(O,O){};
inline bool (*getJoinable)(O,O){};
inline thread_local unsigned drawing{};

inline bool unmodded(O listing) {
    // Both get_Full and JoinPublic receive an unboxed PublicRoom pointer.
    return listing && discovery::isUnmodded(at<uint64_t>(listing,addr::PublicRoom_Lobby));
}

inline void showReason(O fe) {
    log("Browse: %s",reason);
    // SetOnlineMessage takes a localization key. DrawBrowse reads the
    // resolved string directly, so supply our literal to the same field.
    const int message=offset(fe,"onlineMessage"), error=offset(fe,"onlineMessageError");
    if(message>=0) put(fe,message,str(reason));
    if(error>=0) at<bool>(fe,error)=true;
    invoke(fe,"Refresh");
}

// BrowsePress clears the list and changes to Joining immediately before
// calling OnlineRoom.JoinPublic. Keep the results rooted on the current
// stack only for that synchronous callback. Never save a managed reference
// for the next search or frame.
struct Selection {
    O screen;
    int resultsAt,menuAt,cursorAt;
    O results;
    int menu,cursor;
    bool blocked{};
    Selection* previous;
    static inline thread_local Selection* active{};

    explicit Selection(O fe)
        : screen(fe), resultsAt(offset(fe,"results")), menuAt(offset(fe,"onlineMenu")),
          cursorAt(offset(fe,"cursor")), results(resultsAt>=0?obj(fe,resultsAt):nullptr),
          menu(menuAt>=0?at<int>(fe,menuAt):0), cursor(cursorAt>=0?at<int>(fe,cursorAt):0),
          previous(active) { active=this; }
    ~Selection(){active=previous;}
    bool restore(O fe) const {
        if(screen!=fe || !results || menuAt<0 || cursorAt<0) return false;
        put(fe,resultsAt,results);
        at<int>(fe,menuAt)=menu;
        at<int>(fe,cursorAt)=cursor;
        return true;
    }
};

inline void onDrawBrowse(O fe,O method) {
    struct Drawing {
        Drawing(){++drawing;}
        ~Drawing(){--drawing;}
    } scope;
    browser::Page page;
    drawBrowse(fe,method);
    page.decorate(fe);
}

inline bool onFull(O listing,O method) {
    const bool full=getFull(listing,method);
    if((!drawing && !Selection::active) || !unmodded(listing)) return full;
    // 1.0.8 skips the mouse target for full rows. Let DrawBrowse register
    // the Unmodded button, without changing occupancy or Quick Play.
    if(drawing) return false;
    // BrowsePress checks Full before clearing results or attempting a join.
    // Stop here for all stock rooms. Redraw only after BrowsePress returns.
    Selection::active->blocked=true;
    return true;
}

inline bool onJoinable(O listing,O method) {
    // The game now also excludes matches in progress. Preserve its decision
    // for compatible rooms and all calls outside manual browser interaction.
    const bool allowed=getJoinable(listing,method);
    if((!drawing && !Selection::active) || !unmodded(listing)) return allowed;
    if(drawing) return true;
    Selection::active->blocked=true;
    return false;
}

inline void onBrowsePress(O fe,O device,O method) {
    {
        Selection captured(fe);
        browsePress(fe,device,method);
        if(!captured.blocked) return;
    }
    showReason(fe);
}

inline void onJoinPublic(O room,O selected,O method) {
    // 1.0.7 does not call get_Full. Keep a second guard for direct joins.
    if(!unmodded(selected)) {
        joinPublic(room,selected,method);
        return;
    }
    O fe=front();
    if(!fe) return;
    if(!Selection::active || !Selection::active->restore(fe))
        invoke(fe,"EndBrowse",{nullptr});
    showReason(fe);
}

inline void install() {
    hook(addr::FrontEnd_BrowsePress,onBrowsePress,browsePress);
    hook(addr::OnlineRoom_JoinPublic,onJoinPublic,joinPublic);
    hook(addr::FrontEnd_DrawBrowse,onDrawBrowse,drawBrowse);
    if(addr::hasJoinable)
        hook(addr::PublicRoom_get_Joinable,onJoinable,getJoinable);
    else if(addr::hasFull)
        hook(addr::PublicRoom_get_Full,onFull,getFull);
}
}
