#pragma once
#include "discovery.hpp"

namespace vp::browser {
// DrawBrowse requests each visible listing's quality in card order. Capture
// values for this draw only and let Unity build its own buttons unchanged.
// In particular, we never need to call or replace UiRoomGrid.SetRoom.
struct Page {
    struct Row {int players,free; bool stock;};
    std::vector<Row> rows;
    static inline thread_local Page* active{};
    Page* previous=active;
    Page(){active=this;}
    ~Page(){active=previous;}

    static void capture(O listing) {
        if(!active || !listing) return;
        const auto lobby=at<uint64_t>(listing,addr::PublicRoom_Lobby);
        active->rows.push_back({at<int>(listing,addr::PublicRoom_Players),
            at<int>(listing,addr::PublicRoom_Slots),discovery::isUnmodded(lobby)});
    }

    void decorate(O fe) const {
        if(rows.empty()) return;
        O grid=field(field(field(fe,"ui"),"list"),"roomGrid");
        O cards=field(grid,"Cards"), actions=field(grid,"joins");
        if(int(rows.size())>len(cards) || int(rows.size())>len(actions)) return;
        for(int i=0;i<int(rows.size());++i) {
            const auto& row=rows[i];
            if(row.stock && item(actions,i))
                invoke(item(actions,i),"set_Text",{str("Unmodded")});
            if(row.players<1 || row.players>8 || row.free<0 || row.free>8-row.players) continue;
            const int limit=row.players+row.free;
            if(limit<2 || limit==4 || !item(cards,i)) continue;
            auto text=std::to_string(row.players)+"/"+std::to_string(limit);
            invoke(item(cards,i),"set_Text",{str(text.c_str())});
        }
    }
};
}
