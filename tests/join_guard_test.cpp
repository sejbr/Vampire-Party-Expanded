#include "../src/vp.hpp"
#include <cassert>
#include <cstdio>

namespace vp::discovery {
inline bool visible=true;
inline bool isUnmodded(uint64_t lobby) { return visible && lobby==0x100000001ull; }
}
#include "../src/join_guard.hpp"

namespace vp {
alignas(8) char screen[256]{},selected[40]{};
O current=screen;
int shift{},joins{},refreshes{},ends{};
std::string message;
O front(){return current;}
void log(const char*,...){}
void put(O o,int i,O v){at<O>(o,i)=v;}
O str(const char* value) { message=value; return &message; }
int offset(O o,const char* name) {
    assert(o==screen);
    if(!std::strcmp(name,"results")) return 16+shift;
    if(!std::strcmp(name,"onlineMenu")) return 24+shift;
    if(!std::strcmp(name,"cursor")) return 28+shift;
    if(!std::strcmp(name,"onlineMessage")) return 32+shift;
    if(!std::strcmp(name,"onlineMessageError")) return 40+shift;
    return -1;
}
O invoke(O o,const char* name,std::initializer_list<O> args) {
    assert(o==screen);
    if(!std::strcmp(name,"EndBrowse")){
        assert(args.size()==1 && !*args.begin());
        ++ends;
    } else {
        assert(!std::strcmp(name,"Refresh"));
        assert(at<bool>(screen,40+shift) && obj(screen,32+shift)==&message);
        assert(message=="Incompatible unmodded game");
        ++refreshes;
    }
    return nullptr;
}
void press(O fe,O device,O method) {
    assert(fe==screen && device==selected && method==screen);
    put(fe,16+shift,nullptr);
    at<int>(fe,24+shift)=6;
    at<int>(fe,28+shift)=0;
    join_guard::onJoinPublic(screen,selected,method);
}
void join(O room,O entry,O method){
    assert(room==screen && entry==selected && method==screen);
    assert(at<uint64_t>(entry,0)==1);
    ++joins;
}
int attempted{},buttons{},registered{};
void registerHook(Rva site,O,O*) {
    if(registered==0) assert(site==addr::FrontEnd_BrowsePress);
    if(registered==1) assert(site==addr::OnlineRoom_JoinPublic);
    if(registered==2) assert(site==addr::FrontEnd_DrawBrowse);
    if(registered==3) assert(site==addr::PublicRoom_get_Full);
    ++registered;
}
void draw(O fe,O method) {
    assert(fe==screen && method==screen);
    if(!join_guard::onFull(selected,nullptr)) ++buttons;
}
void pressNew(O fe,O device,O method) {
    if(at<int>(fe,28+shift)==0) {
        // A refresh may draw the same full rows while Press is on the stack.
        join_guard::onDrawBrowse(fe,method);
        return;
    }
    if(join_guard::onFull(selected,nullptr)) return;
    ++attempted;
    press(fe,device,method);
}
void fullRoomTests() {
    addr::hasRoomPing=true;
    registered=0;
    join_guard::install();
    assert(registered==4);
    join_guard::browsePress=pressNew;
    join_guard::getFull=[](O listing,O){return at<int>(listing,addr::PublicRoom_Slots)==0;};
    join_guard::drawBrowse=draw;
    put(screen,16+shift,screen);
    at<int>(screen,24+shift)=5;
    at<int>(screen,28+shift)=7;
    at<uint64_t>(selected,addr::PublicRoom_Lobby)=0x100000001ull;
    refreshes=joins=ends=0;
    for(int free:{0,1}){
        at<int>(selected,addr::PublicRoom_Slots)=free;
        join_guard::onDrawBrowse(screen,screen);
        assert(buttons==free+1 && !join_guard::drawing);
        assert(join_guard::onFull(selected,nullptr)==(free==0));
        message.clear();
        join_guard::onBrowsePress(screen,selected,screen);
        assert(refreshes==free+1 && !attempted && !joins && !ends);
        assert(message=="Incompatible unmodded game" && !join_guard::Selection::active);
        assert(obj(screen,16+shift)==screen && at<int>(screen,28+shift)==7);
        assert(at<int>(selected,addr::PublicRoom_Slots)==free);
    }
    at<int>(screen,28+shift)=0;
    at<int>(selected,addr::PublicRoom_Slots)=0;
    join_guard::onBrowsePress(screen,selected,screen);
    assert(refreshes==2 && !attempted && buttons==3);
    discovery::visible=false;
    at<int>(screen,28+shift)=7;
    join_guard::onDrawBrowse(screen,screen);
    join_guard::onBrowsePress(screen,selected,screen);
    assert(refreshes==2 && !attempted && buttons==3);
    at<uint64_t>(selected,addr::PublicRoom_Lobby)=1;
    at<int>(selected,addr::PublicRoom_Slots)=1;
    join_guard::onBrowsePress(screen,selected,screen);
    assert(joins==1 && attempted==1 && refreshes==2);
}
void test() {
    addr::hasRoomPing=false;
    join_guard::install();
    assert(registered==2);
    join_guard::browsePress=press;
    join_guard::joinPublic=join;
    for(int pass=1;pass<=2;++pass){
        shift=pass==1?0:64;
        put(screen,16+shift,screen);
        at<int>(screen,24+shift)=5;
        at<int>(screen,28+shift)=7;
        at<uint64_t>(selected,0)=0x100000001ull;
        join_guard::onBrowsePress(screen,selected,screen);
        assert(!join_guard::Selection::active);
        assert(joins==pass-1 && refreshes==pass && !ends);
        assert(obj(screen,16+shift)==screen);
        assert(at<int>(screen,24+shift)==5 && at<int>(screen,28+shift)==7);
        at<uint64_t>(selected,0)=1;
        join_guard::onBrowsePress(screen,selected,screen);
        assert(joins==pass && refreshes==pass && !ends);
        assert(!obj(screen,16+shift) && at<int>(screen,24+shift)==6);
    }
    at<uint64_t>(selected,0)=0x100000001ull;
    join_guard::onJoinPublic(screen,selected,screen);
    assert(joins==2 && refreshes==3 && ends==1);
    current=nullptr;
    join_guard::onJoinPublic(screen,selected,screen);
    assert(joins==2 && refreshes==3 && ends==1);
    current=screen;
    fullRoomTests();
    puts("Browse rejects full and open unmodded rooms, preserves selection and forwards compatible joins.");
}
}
int main(){vp::test();}
