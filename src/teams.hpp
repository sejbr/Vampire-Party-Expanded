#pragma once
#include "vp.hpp"

namespace vp::team {
// Zero keeps teams balanced, with the extra seat on the first side.
// Guests use the host's choice without overwriting their local preference.
inline int requested=0;
inline int saved=0;
inline int split(int n) {
    if(n<2) return n;
    return requested?std::clamp(requested,1,n-1):(n+1)/2;
}
inline bool active(O slot) {
    return slot && at<int>(slot,0x10)!=2;
}
inline int activeCount(O config) {
    O slots=obj(config,0x10);
    int count=0;
    for(int i=0;i<len(slots);++i) if(active(item(slots,i))) ++count;
    return count;
}
inline int side(O config,int slot) {
    if(!config || !at<bool>(config,0x20)) return -1;
    O slots=obj(config,0x10);
    if(slot<0 || slot>=len(slots) || !active(item(slots,slot))) return -1;
    int rank=0;
    for(int i=0;i<slot;++i) if(active(item(slots,i))) ++rank;
    return rank<split(activeCount(config))?0:1;
}
} // namespace vp::team
