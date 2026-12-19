#pragma once
#include "vp.hpp"

namespace vp::cheer {
enum Button { up, down, left, right, b, a, other };
inline constexpr Button sequence[]={up,up,down,down,left,right,left,right,b,a};
struct Combo {
    size_t cursor{};
    uint64_t last{};
    bool press(Button key,uint64_t now) {
        if(now-last>2500) cursor=0;
        last=now;
        // A third Up still leaves two consecutive Ups.
        if(key==sequence[cursor]) ++cursor;
        else cursor=key==up ? (cursor==2?2:1) : 0;
        if(cursor!=std::size(sequence)) return false;
        cursor=0;
        return true;
    }
};
inline bool canTrigger(bool inSession,bool owner,bool inRoom,bool lead) {
    return inSession ? owner : !inRoom || lead;
}
} // namespace vp::cheer
