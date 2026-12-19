#include "../src/steam.cpp"
#include <cassert>
#include <cstdio>
namespace vp {
uintptr_t base{};
void registerHook(Rva,O,O*){}
void log(const char*,...){}
int capacity(){return 4;}
O str(const char*){return nullptr;}
std::string utf8(O){return {};}
void showCelebration(){}
struct Mock {
    bool isHost=true;
    int actual=4, corrected{}, published{}, shown{};
    std::string status{};
    std::string token{};
    std::string data(uint64_t id,const char* key) {
        assert(id==123 && std::string(key)==cheerKey);return token;
    }
    bool owner(O) {return isHost;}
    int limit(uint64_t id) {assert(id==123);return actual;}
    bool setLimit(uint64_t id,int n) {assert(id==123 && isHost);corrected=n;return true;}
    bool setData(uint64_t id,const char* k,const char* v) {
        if(std::string(k)==cheerKey){assert(isHost);token=v;return true;}
        assert(id==123 && isHost && std::string(k)=="vp_max_players");published=std::stoi(v);return true;
    }
    bool presence(const char* k,const char* v) {
        if(std::string(k)=="status"){status=v;return true;}
        assert(std::string(k)=="vp_max_players");shown=std::stoi(v);return true;
    }
};
void test() {
    alignas(8) char rooms[128]{};
    at<uint64_t>(rooms,0x40)=123;
    for (int n=2;n<=8;n++) {
        Mock host;
        publishCapacity(host,rooms,123,n);
        assert(host.published==n && host.shown==n && host.corrected==(n==4?0:n));
        Mock guest{false,n};
        publishCapacity(guest,rooms,123,4);
        assert(!guest.published && !guest.corrected && guest.shown==n);
        for(bool match:{false,true}) {
            at<bool>(rooms,0x3c)=match;
            publishStatus(guest,rooms,n);
            assert(guest.status==std::string(match?"In a match (":"In a room (")+std::to_string(n)+" seats)");
        }
    }
    Mock stale;
    CheerState owner{123,0,true,{}},peer{123,0,false,"567"};
    assert(!tickCheer(stale,owner,1234,true) && stale.token=="1234");
    stale.isHost=false;
    assert(tickCheer(stale,peer,1456,false));
    assert(!tickCheer(stale,peer,2456,true) && stale.token=="1234");
    stale.token="bad";
    assert(!tickCheer(stale,peer,3456,false));
    stale.isHost=true;
    publishCapacity(stale,rooms,555,8);
    assert(!stale.published && !stale.corrected && !stale.shown);
    puts("Steam member limits and separate host/guest capacity metadata passed.");
}
}
int main(){vp::test();}
