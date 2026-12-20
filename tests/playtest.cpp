// Only linked into the temporary test build. Drives the game's own local
// preview methods, stops save writes and disables achievement submission.
#include "../src/network.cpp"
#include "../src/discovery.hpp"
#include "../src/join_guard.hpp"
#include <windows.h>
#include <stdexcept>
namespace vp {
namespace {
O (*objectNew)(O);
O (*findField)(O,const char*);
O (*fieldType)(O);
O (*classFromType)(O);
template<class T> void loadExport(T& target,const char* name) {
    target=reinterpret_cast<T>(GetProcAddress(HMODULE(base),name));
    if(!target) throw std::runtime_error(name);
}
void (*update)(O,O);
void (*controllerUpdate)(O,O);
bool (*writeSave)(O,O,bool,bool,O);
void (*award)(O,O,O);
bool skipSave(O,O,bool,bool,O){return true;}
void skipAward(O,O,O){}
unsigned frame{},gameFrames{},playing{},results{},roundOver{};
int target=8;
int activePlayers=8;
bool quick=false;
bool library=false;
bool natural=false;
bool inTeams=false;
int requestedSplit=0;
bool (*canUseArena)(O,O,O);
bool useArena(O fe,O arena,O method) {
    return canUseArena(fe,arena,method) && (!library || utf8(obj(arena,0x18))=="arena.library");
}
int option(const wchar_t* key,int fallback) {
    return int(GetPrivateProfileIntW(L"Party",key,fallback,L".\\PartyExpanded.ini"));
}
double testTime;
double mockClock(O,O) {return testTime;}
// Use the game's local transport only. No Steam lobbies or invites.
void loopback(O bytes) {
    O transportType=klass("VampireParty.Net.dll","VampireParty.Net","LoopbackNetwork");
    O sessionType=klass("VampireParty.Net.dll","VampireParty.Net","NetSession");
    if(!transportType || !sessionType || !len(bytes)) {log("Missing loopback prerequisites");return;}
    log("Capacity parsed from game: %d",announcedCapacity(&item<uint8_t>(bytes,0),len(bytes)));
    O peers=objectNew(transportType);
    int seed=44, one=1;
    invoke(peers,".ctor",{&seed});
    uint64_t host=1;
    O clockField=findField(sessionType,"clock");
    if(!clockField) {log("Missing test clock field");return;}
    O clockType=fieldType(clockField);
    O clockClass=clockType?classFromType(clockType):nullptr;
    if(!clockClass) {log("Missing test time source");return;}
    O clock=objectNew(clockClass);
    at<decltype(&mockClock)>(clock,0x18)=mockClock;
    O sessions[9]{};
    roomThread=true;
    const int n=capacity();
    for (int i=0;i<=n;++i) {
        uint64_t id=i+1;
        O t=invoke(peers,"Join",{&id});
        sessions[i]=objectNew(sessionType);
        invoke(sessions[i],".ctor",{t,&host,&one,clock});
        if(!i) invoke(sessions[0],"PublishRoom",{bytes});
        for(int p=0;p<8;++p) {
            testTime+=.02;
            at<double>(peers,0x10)=testTime;
            for(int j=0;j<=i;++j) invoke(sessions[j],"Poll");
        }
    }
    // Keep the test independent of the mod's own NetSession offsets.
    const int index=offset(sessions[0],"<LocalIndex>k__BackingField");
    const int reason=offset(sessions[0],"<HostLeaveReason>k__BackingField");
    int synced=0;
    for(int i=0;i<n;++i) {
        O received=field(sessions[i],"<RoomState>k__BackingField");
        if (index>=0 && len(received)==len(bytes) && at<int>(sessions[i],index)==i &&
            len(field(sessions[i],"members"))==n && !memcmp(&item<uint8_t>(received,0),&item<uint8_t>(bytes,0),len(bytes))) ++synced;
    }
    log("Loopback: %d/%d synchronized, overflow peer refusal=%d",synced,n,
        reason>=0?int(at<uint8_t>(sessions[n],reason)):-1);
    for(int i=n;i>=0;--i) invoke(sessions[i],"Dispose");
    roomThread=false;
}
void screenshot(const char* label) {
    log("Snapshot %s",label);
    fn<void(*)(O,O)>(addr::ScreenCapture_CaptureScreenshot)(str(label),nullptr);
}
void done() {fn<void(*)(int,O)>(addr::Application_Quit)(0,nullptr);}
// Render local sample rows using the game's own grid. The rejection
// exercise has no transport and never issues a Steam join.
bool mockBrowse(O fe) {
    O type=klass("VampireParty.Steam.dll","VampireParty.Steam","PublicRoom");
    O (*arrayNew)(O,uintptr_t);
    int (*valueSize)(O,uint32_t*);
    loadExport(arrayNew,"il2cpp_array_new");
    loadExport(valueSize,"il2cpp_class_value_size");
    uint32_t alignment{};
    const int menu=offset(fe,"onlineMenu"), resultsAt=offset(fe,"results");
    const int first=offset(fe,"offset"),cursor=offset(fe,"cursor");
    if(!type || valueSize(type,&alignment)!=40 || std::min({menu,resultsAt,first,cursor})<0) return false;
    const auto version=discovery::modVersion();
    log("Browse test: mod %s, stock %s",version.c_str(),discovery::stockVersion().c_str());
    if(!discovery::checkVersion() || !discovery::recordVersion(1,discovery::stockVersion())) return false;
    const int count=addr::hasJoinable?3:2;
    O rows=arrayNew(type,count);
    if(!rows) return false;
    for(int i=0;i<count;++i) {
        int start=0x20+i*40;
        at<uint64_t>(rows,start+addr::PublicRoom_Lobby)=i+1;
        put(rows,start+8,str(i==2?"In progress":i?"Modded test":"Standard test"));
        at<int>(rows,start+addr::PublicRoom_Players)=i==2?4:i?5:1;
        at<int>(rows,start+addr::PublicRoom_Slots)=i==2?2:3;
        if(i==2) at<bool>(rows,start+addr::PublicRoom_Playing)=true;
        at<int>(rows,start+addr::PublicRoom_Ping)=42;
    }
    at<int>(fe,menu)=5;
    at<int>(fe,first)=0;
    at<int>(fe,cursor)=1;
    put(fe,resultsAt,rows);
    invoke(fe,"Refresh");
    join_guard::Selection saved(fe);
    if(!discovery::isUnmodded(item<uint64_t>(rows,0))) return false;
    join_guard::onJoinPublic(nullptr,&item<uint64_t>(rows,0),nullptr);
    return field(fe,"results")==rows && utf8(field(fe,"onlineMessage"))==join_guard::reason;
}
void match(O c,O method) {
    controllerUpdate(c,method);
    O sim=obj(c,addr::MatchController_sim);
    if(!sim) return;
    ++gameFrames;
    if(gameFrames==1) {
        O fighters=obj(sim,0x218);
        const int n=len(obj(obj(sim,0x140),0x18));
        int sideChecks=0;
        auto same=fn<bool(*)(O,O,O,O)>(addr::MatchSim_SameTeam);
        const int first=team::split(n);
        for(int i=0;i<n;++i) for(int j=0;j<n;++j) {
            bool expected=inTeams && ((i<first)==(j<first));
            if(same(sim,item(fighters,i),item(fighters,j),nullptr)==expected) ++sideChecks;
        }
        log("Teams desired=%d actual=%d split=%dv%d correct pairs=%d/%d",inTeams,
            at<bool>(sim,0x244),first,n-first,sideChecks,n*n);
    }
    if(gameFrames==1 || gameFrames%150==0) {
        int ai=0;
        O brains=field(sim,"Brains");
        for(int i=0;i<len(brains);i++) if(item(brains,i)) ++ai;
        log("Match frame %u players=%d brains=%d ghosts=%d points=%d phase=%d ticks=%d",gameFrames,
            len(obj(obj(sim,0x140),0x18)), ai,len(obj(sim,0x40)),len(obj(obj(sim,0x270),0x30)),
            fn<int(*)(O,O)>(addr::MatchSim_get_Phase)(sim,nullptr),fn<int(*)(O,O)>(addr::MatchSim_get_TickCount)(sim,nullptr));
    }
    const int phase=at<int>(sim,0x2d4);
    if(phase==1 && ++playing==165) screenshot("battle.png");
    if(quick && playing==170) {log("Finished quick playtest");done();return;}
    if(!natural && phase==1 && (playing==300 || playing==490)) {
        log("Ending local round after %u active frames",playing);
        invoke(sim,playing==300?"SkipRound":"SkipMatch");
    }
    if(phase==2) {
        ++roundOver;
        if(roundOver==(natural?95u:380u)) screenshot("tally.png");
        if(roundOver==(natural?135u:540u)) screenshot("tally2.png");
        if(roundOver==(natural?147u:588u)) screenshot("tally3.png");
    }
    if(phase==3 && ++results==270) {
        screenshot("results.png");
        if(inTeams) {
            auto total=fn<int(*)(O,int,O)>(addr::MatchSim_TeamTotal);
            log("Team scores %d vs %d",total(sim,0,nullptr),total(sim,1,nullptr));
        }
    }
    if(results==320 || gameFrames==(natural?7800u:5200u)) { log("Finished playtest"); done(); }
}
void draw(O fe,O method) {
    update(fe,method);
    if(!front())return;
    ++frame;
    if(frame==1) {
        target=std::clamp(option(L"TestSeats",8),2,8);
        activePlayers=std::clamp(option(L"TestActive",target),2,target);
        quick=option(L"TestQuick",0)!=0;
        library=option(L"TestLibrary",0)!=0;
        natural=option(L"TestNatural",0)!=0;
        inTeams=option(L"TestTeams",0)!=0;
        requestedSplit=option(L"TestSplit",0);
        log("Test driver started for %d seats and %d fighters",target,activePlayers);
        int fps=natural?15:60;
        invokeStatic(klass("UnityEngine.CoreModule.dll","UnityEngine","Time"),"set_captureFramerate",{&fps});
        O keyboard=fn<O(*)(O)>(addr::Keyboard_get_current)(nullptr);
        std::array<O,6> keys{};
        int count=0;
        if(keyboard) for(Rva getter:{addr::Keyboard_get_upArrowKey,addr::Keyboard_get_downArrowKey,addr::Keyboard_get_leftArrowKey,addr::Keyboard_get_rightArrowKey,addr::Keyboard_get_bKey,addr::Keyboard_get_aKey}) {
            O key=fn<O(*)(O,O)>(getter)(keyboard,nullptr);
            if(key && std::find(keys.begin(),keys.end(),key)==keys.end()) {
                keys[count++]=key;
                fn<bool(*)(O,O)>(addr::ButtonControl_get_wasPressedThisFrame)(key,nullptr);
            }
        }
        log("Unity keyboard controls for celebration: %d distinct",count);
    }
    if(!quick && frame==10) {int page=12;invoke(fe,"Go",{&page});}
    if(!quick && frame==42) screenshot("online.png");
    // Optional read-only Steam test. It never selects a room or starts Quick Play.
    if(!quick && (frame==48 || frame==52) && option(L"TestSearch",0)) {
        if(frame==48) invoke(fe,"RefreshBrowser",{nullptr});
        if(frame==52) {
            static const ULONGLONG start=GetTickCount64();
            if(GetTickCount64()-start<5500) {--frame;return;}
            log("Browse callback populated results=%d",field(fe,"results")!=nullptr);
        }
    }
    if(!quick && frame==48 && option(L"TestBrowse",0))
        log("Mixed browse list and stock denial: %s",mockBrowse(fe)?"passed":"failed");
    if(!quick && frame==95 && option(L"TestBrowse",0)) screenshot("browse.png");
    if(frame==100) {
        discovery::clear();
        log("Opening gameplay settings");
        int section=0;
        invoke(fe,"DevSettings",{&section});
    }
    if(frame==120) {
        O rows=field(fe,"rows");
        O entries=obj(rows,0x10);
        log("Gameplay settings rows=%d",len(rows));
        if(len(rows)) {
            O row=item(entries,0);
            log("First row %s %s",utf8(obj(row,0x10)).c_str(),utf8(obj(row,0x18)).c_str());
            if(utf8(obj(row,0x10))=="Max Players") {
                O action=obj(row,0x20);
                for(int i=0;i<6 && capacity()!=target;i++)
                    at<void(*)(O,int,O)>(action,0x18)(obj(action,0x40),target>capacity()?1:-1,obj(action,0x28));
                invoke(fe,"Refresh");
            }
        }
    }
    if(frame==145) {
        O rows=field(fe,"rows");
        if(len(rows)<2) {log("Missing settings rows");done();return;}
        O row=item(obj(rows,0x10),1);
        if(utf8(obj(row,0x10))=="Team Split") {
            O action=obj(row,0x20);
            for(int i=0;i<8 && team::requested!=requestedSplit;++i)
                at<void(*)(O,int,O)>(action,0x18)(obj(action,0x40),1,obj(action,0x28));
            invoke(fe,"Refresh");
            log("Team split setting %d, requested %d",team::requested,requestedSplit);
        }
    }
    if(frame==158) {
        O rows=field(fe,"rows");
        if(len(rows)<3) {log("Missing scaling setting");done();return;}
        O row=item(obj(rows,0x10),2);
        if(utf8(obj(row,0x10))!="Map Scaling") {log("Wrong scaling row");done();return;}
        const auto initial=utf8(obj(row,0x18));
        if((option(L"TestScale",mapScale::saved)!=0)!=mapScale::saved) {
            O action=obj(row,0x20);
            at<void(*)(O,int,O)>(action,0x18)(obj(action,0x40),1,obj(action,0x28));
            invoke(fe,"Refresh");
        }
        log("Map Scaling row: %s -> %s",initial.c_str(),mapScale::enabled?"On":"Off");
    }
    if(frame==195) {
        screenshot("settings.png");
        O klassRoom=klass("VampireParty.UI.dll","VampireParty.UI","RoomState");
        if(klassRoom) {
            O room=objectNew(klassRoom);
            invoke(room,".ctor");
            const int teams=offset(room,"teams");
            O names=field(room,"names");
            if(teams<0 || len(names)<capacity()) {log("Missing room fields");done();return;}
            at<bool>(room,teams)=inTeams;
            setItem(names,0,str("Host"));
            setItem(names,capacity()-1,str("Local guest"));
            O bytes=invoke(room,"ToBytes");
            O copy=invokeStatic(klassRoom,"FromBytes",{bytes});
            log("Local room roundtrip: %d bytes, marker %02X, seats=%d, names=%d, acks=%d",len(bytes),
                len(bytes)?item<uint8_t>(bytes,0):0,len(field(copy,"slots")),len(field(copy,"names")),len(field(copy,"acks")));
            loopback(bytes);
            const int pub=offset(room,"isPublic");
            if(pub>=0) {
                at<bool>(room,pub)=true;
                O publicBytes=invoke(room,"ToBytes");
                O publicCopy=invokeStatic(klassRoom,"FromBytes",{publicBytes});
                log("Public room roundtrip: %d bytes, seats=%d, public=%d",len(publicBytes),
                    len(field(publicCopy,"slots")),publicCopy && at<bool>(publicCopy,pub));
            }
        }
    }
    if(frame==210) {
        int players=3;
        invoke(fe,"Go",{&players});
        int humans=1;bool off=false;
        invoke(fe,"DevParty",{&humans,&off,&off});
        if(inTeams) invoke(fe,"ToggleTeams");
        O slots=field(field(fe,"<Party>k__BackingField"),"slots");
        if(len(slots)!=target) {log("Unexpected setup seats=%d",len(slots));done();return;}
        // Keep the last seat active to exercise a non-contiguous party.
        for(int i=activePlayers-1;i<len(slots)-1;++i) at<int>(item(slots,i),0x10)=2;
        invoke(fe,"Refresh");
        log("Setup seats=%d",len(slots));
    }
    if(frame==275) screenshot("setup.png");
    if(!quick && frame==301) {
        O view=field(field(fe,"ui"),"roomMembers");
        O type=klass("VampireParty.UI.dll","VampireParty.UI","RoomState");
        if(!view || !type) {log("Missing room roster");done();return;}
        O room=objectNew(type);
        invoke(room,".ctor");
        O names=field(room,"names");
        if(len(names)<capacity()) {log("Missing room names");done();return;}
        for(int i=0;i<capacity();++i) setItem(names,i,str(("Local Test "+std::to_string(i+1)).c_str()));
        int host=0;
        active(view,true);
        invoke(view,"Show",{names,&host,str("Host")});
    }
    if(!quick && frame==304) screenshot("roster.png");
    if(frame==305) {int page=5;invoke(fe,"Go",{&page});}
    if(frame==395) screenshot("vote.png");
    if(frame==400) {int page=4;invoke(fe,"Go",{&page});}
    if(frame==490) screenshot("fighters.png");
    if(frame==505) {log("Local quick start");invoke(fe,"DevQuickStart");}
    if (frame==1800 && !gameFrames) {log("No match");done();}
}
}
void installPlaytest() {
    loadExport(objectNew,"il2cpp_object_new");
    loadExport(findField,"il2cpp_class_get_field_from_name");
    loadExport(fieldType,"il2cpp_field_get_type");
    loadExport(classFromType,"il2cpp_class_from_type");
    hook(addr::FrontEnd_ArenaFilter,useArena,canUseArena);
    hook(addr::FrontEnd_Update,draw,update);
    hook(addr::MatchController_Update,match,controllerUpdate);
    hook(addr::SaveMigration_Write,skipSave,writeSave);
    hook(addr::SteamAchievements_Unlock,skipAward,award);
}
}
