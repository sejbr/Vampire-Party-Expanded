#include "cheer.hpp"
#include <cassert>
#include <cstdio>
using namespace vp::cheer;
int main() {
    assert(!canTrigger(true,false,false,true));
    assert(!canTrigger(false,false,true,false));
    assert(canTrigger(true,true,true,true));
    assert(canTrigger(false,false,false,false));
    Combo keys;
    uint64_t now=0;
    for(int loop=0;loop<2;++loop)
        for(int i=0;i<10;++i) assert(keys.press(sequence[i],now+=110)==(i==9));
    for(int i=0;i<10;++i) assert(!keys.press(sequence[i],now+=(i==5?3000:100)));
    for(int i=0;i<10;++i) assert(!keys.press(i==8?other:sequence[i],now+=100));
    keys.press(up,now+=100);
    for(int i=0;i<10;++i) assert(keys.press(sequence[i],now+=100)==(i==9));
    puts("Host, guest, local player, timeout and repeated keyboard sequence tests passed.");
}
