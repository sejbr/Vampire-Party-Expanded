#include "../src/steam.cpp"
#include <cassert>
#include <cstdio>
namespace vp {
uintptr_t base{};
void registerHook(Rva,O,O*){}
void limitByte(Rva,uint8_t,int){}
int patched{};
void patch(Rva,uint8_t old,uint8_t next){
    if(patched++<3) assert(old=='4' && next=='8');
    else assert(old==4 && next==8);
}
void log(const char*,...){}
int capacity(){return 4;}
O front(){return nullptr;}
void put(O o,int off,O v){at<O>(o,off)=v;}
int lobbyOffset=0x58, matchOffset=0x4c;
int offset(O o,const char* name) {
    if(!o) return -1;
    if(!std::strcmp(name,"<Lobby>k__BackingField")) return lobbyOffset;
    if(!std::strcmp(name,"inMatch")) return matchOffset;
    if(!std::strcmp(name,"memberLimit")) return 0x30;
    return -1;
}
std::string label, managed, action;
O str(const char* text){managed=text;return &managed;}
alignas(8) char cards[48]{}, actions[48]{};
O field(O grid,const char* name) {
    if(!std::strcmp(name,"Cards")) return cards;
    if(!std::strcmp(name,"joins")) return actions;
    return grid;
}
O invoke(O target,const char* name,std::initializer_list<O> args) {
    assert((target==&label || target==&action) && !std::strcmp(name,"set_Text"));
    assert(args.size()==1 && *args.begin()==&managed);
    *static_cast<std::string*>(target)=managed;
    return nullptr;
}
std::string utf8(O){return {};}
void showCelebration(){}
struct Mock {
    bool isHost=true;
    int actual=4, corrected{}, published{}, shown{};
    std::string status{};
    std::string token{}, advertised{};
    std::string data(uint64_t id,const char* key) {
        assert(id==123);
        if(std::string(key)=="vp_max_players") return advertised;
        assert(std::string(key)==cheerKey);return token;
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
void testListings() {
    alignas(8) char room[40]{};
    at<int>(cards,0x18)=at<int>(actions,0x18)=2;
    item(cards,0)=&label;
    item(actions,0)=&action;
    originalQuality=[](O,O){return 3;};
    auto draw=[&](int players,int seats,bool playing=false) {
        at<int>(room,0x14)=players;
        at<int>(room,0x18)=seats-players;
        browser::Page page;
        assert(onQuality(room,nullptr)==3);
        label=std::to_string(4-seats+players)+"/4";
        action=playing?"Playing":players==seats?"FULL":"JOIN";
        page.decorate(cards);
    };
    for(int n=2;n<=8;++n) for(int players=1;players<=n;++players) {
        draw(players,n);
        assert(label==std::to_string(players)+"/"+std::to_string(n));
        assert(action==(players==n?"FULL":"JOIN"));
    }
    draw(5,8,true);
    assert(label=="5/8" && action=="Playing");
    at<uint64_t>(room,0)=98;
    discovery::stockRooms.insert(98);
    draw(1,4);
    assert(action=="Unmodded" && label=="1/4");
    draw(4,4,true);
    assert(action=="Unmodded" && label=="4/4");
    discovery::clear();
    draw(1,4);
    assert(action=="JOIN");
    onQuality(room,nullptr);
    assert(!browser::Page::active);
    {
        browser::Page page;
        assert(page.rows.empty());
        { browser::Page nested; onQuality(room,nullptr); }
        assert(page.rows.empty() && browser::Page::active==&page);
    }
    originalListing=[](O,bool visible,O,int players,int available,O) {
        assert(players==(visible?2:1) && available==2);
    };
    for(bool visible:{false,true}) onListing(nullptr,visible,nullptr,1,2,nullptr);
}
void test() {
    installSteam();
    assert(patched==4);
    testListings();
    alignas(8) char rooms[128]{};
    at<uint64_t>(rooms,0x40)=555; // no longer the lobby field in 1.0.7
    at<uint64_t>(rooms,lobbyOffset)=123;
    for (int n=2;n<=8;n++) {
        Mock host;
        publishCapacity(host,rooms,123,n);
        assert(host.published==n && host.shown==n && host.corrected==(n==4?0:n));
        Mock guest{false,n};
        publishCapacity(guest,rooms,123,4);
        assert(!guest.published && !guest.corrected && guest.shown==n);
        guest.actual=n+1;
        guest.advertised=std::to_string(n);
        guest.shown=0;
        publishCapacity(guest,rooms,123,4);
        assert(guest.shown==n && !guest.corrected && !guest.published);
        addr::listingLimits=true;
        at<int>(rooms,0x30)=n+1;
        Mock publicHost{true,n+1};
        publishCapacity(publicHost,rooms,123,n);
        assert(!publicHost.corrected && publicHost.shown==n && publicHost.published==n);
        at<int>(rooms,0x30)=n;
        publishCapacity(publicHost,rooms,123,n);
        assert(publicHost.corrected==n && publicHost.published==n);
        addr::listingLimits=false;
        for(bool match:{false,true}) {
            at<bool>(rooms,matchOffset)=match;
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
    lobbyOffset=0x68;
    assert(currentLobby(rooms)==0);
    at<uint64_t>(rooms,lobbyOffset)=456;
    assert(currentLobby(rooms)==456);
    lobbyOffset=-1;
    assert(currentLobby(rooms)==0);
    puts("Steam public listings, member limits and separate host/guest capacity metadata passed.");
}
}
int main(){vp::test();}
