#include "../src/discovery.hpp"
#include <cassert>
#include <cstdio>

namespace vp {
uintptr_t base{};
void log(const char*,...) {}
void registerHook(Rva,O,O*) {}
std::string utf8(O s) {return s?static_cast<const char*>(s):"";}
char current[]="1.0.7-IL2CPP-p112", stock[]="1.0.7-IL2CPP-p11";
char older[]="1.0.6-IL2CPP-p11", other[]="1.0.7-IL2CPP-p111";
char key[]="vp_version", openKey[]="vp_open";
int browse{},quick{},filters{};
int wrapped{},unrelated{};
struct Batch {int pass; O done;};
Batch manualBatch{0,&browse},otherBatch{0,&quick};
int offset(O object,const char* name) {
    if((object==&manualBatch || object==&otherBatch) && !std::strcmp(name,"pass"))
        return int(offsetof(Batch,pass));
    return -1;
}
O fakeVersion(O) {return current;}
O field(O object,const char* name) {
    if(!std::strcmp(name,"m_target")) {
        if(object==&wrapped) return &manualBatch;
        if(object==&unrelated) return &otherBatch;
    }
    if(!std::strcmp(name,"done") && (object==&manualBatch || object==&otherBatch))
        return static_cast<Batch*>(object)->done;
    if(!std::strcmp(name,"done")) return object;
    if(!std::strcmp(name,"method_ptr") && object==&browse) return fn<O>(addr::OnlineRoom_BrowseCallback);
    return nullptr;
}
void verifyRead(bool manual) {
    for(uint64_t id=1;id<=5;++id) {
        O output{};
        assert(discovery::onRead(&output,id,nullptr,0,1,nullptr,0,nullptr)==&output);
        assert(output==(manual && id==1?current:discovery::getData(id,key,nullptr)));
    }
}
void test() {
    using namespace discovery;
    base=uintptr_t(&fakeVersion)-addr::RoomCode_get_CurrentVersion;
    assert(checkVersion() && stockVersion()==stock);
    addr::nativeProtocol=13;
    assert(stockFor("1.0.8-IL2CPP-p112")=="1.0.8-IL2CPP-p13");
    addr::nativeProtocol=11;
    assert(stockFor("1.0.7-Mono-p112").empty() && stockFor(other).empty());
    filter=[](O,O,int,O){++filters;};
    request=[](O,O,O) {
        onFilter(openKey,current,0,nullptr);
        onFilter(key,current,1,nullptr);
        onFilter(key,other,0,nullptr);
        onFilter(key,current,0,nullptr);
    };
    onRequest(&browse,nullptr,nullptr);
    assert(filters==3);
    onRequest(&quick,nullptr,nullptr);
    assert(filters==7);
    onFilter(key,current,0,nullptr);
    assert(filters==8);
    getData=[](uint64_t id,O,O)->O {
        switch(id) {
            case 1:return stock;
            case 2:return current;
            case 3:return older;
            case 4:return other;
            default:return nullptr;
        }
    };
    read=[](O output,uint64_t id,O,uint64_t,int,O,int,O)->O {
        assert(onGetData(1,openKey,nullptr)==stock);
        if(id!=1) assert(onGetData(1,key,nullptr)==stock);
        *static_cast<O*>(output)=onGetData(id,key,nullptr);
        return output;
    };
    complete=[](O,O,int,O) {
        assert(discovery::active.phase==Phase::normal);
        assert(onGetData(1,key,nullptr)==stock);
    };
    results=[](O closure,int,bool,O) {
        verifyRead(closure==&browse);
        if(closure==&browse) onComplete(nullptr,nullptr,0,nullptr);
    };
    onResults(&quick,5,false,nullptr);
    assert(!isUnmodded(1));
    onResults(&browse,5,false,nullptr);
    assert(isUnmodded(1));
    for(uint64_t id=2;id<=5;++id) assert(!isUnmodded(id));
    verifyRead(false); // The same native reader during join sees the real protocol.
    onResults(&quick,5,false,nullptr);
    assert(isUnmodded(1)); // A separate automatic query cannot clear menu state.
    assert(!recordVersion(1,current) && !isUnmodded(1));
    filters=0;
    onRequest(&wrapped,nullptr,nullptr);
    assert(filters==3);
    onRequest(&unrelated,nullptr,nullptr);
    assert(filters==7);
    stockRooms.insert(800);
    results=[](O closure,int,bool,O) {
        if(closure==&wrapped) {
            assert(discovery::active.phase==Phase::results);
            recordVersion(100+manualBatch.pass,stock);
        } else assert(discovery::active.phase==Phase::normal);
    };
    for(int pass=0;pass<3;++pass) {
        manualBatch.pass=pass;
        onResults(&wrapped,1,false,nullptr);
        onResults(&unrelated,1,false,nullptr);
        assert(!isUnmodded(800));
        for(int i=0;i<=pass;++i) assert(isUnmodded(100+i));
    }
    manualBatch.pass=0;
    onResults(&wrapped,1,false,nullptr);
    assert(isUnmodded(100) && !isUnmodded(101) && !isUnmodded(102));
    puts("Manual Steam browser, isolated stock listings and mod-only Quick Play passed.");
}
}
int main() {vp::test();}
