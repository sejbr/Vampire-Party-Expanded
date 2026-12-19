#include "teams.hpp"
#include "release.hpp"
#include "bindings.hpp"
#include <windows.h>
#include <MinHook.h>
#include <filesystem>
#include <cstdio>
#include <cstdarg>
#include <mutex>
#include <stdexcept>

namespace fs=std::filesystem;
namespace vp {
#if defined(VP_PLAYTEST)
void installPlaytest();
#endif
uintptr_t base{};
namespace {
fs::path directory;
O currentFront{};
int seats=4,saved=4;
struct Change {
    Rva site;
    uint8_t stock, value;
    bool dynamic;
    int bias;
};
struct Hook {Rva entry; O callback; O* original;};
std::vector<Change> changes;
std::vector<Hook> hooks;

bool writeByte(Rva site,uint8_t value) {
    auto address=fn<uint8_t*>(site);
    if(*address==value) return true;
    DWORD old=0;
    if(!VirtualProtect(address,1,PAGE_EXECUTE_READWRITE,&old)) return false;
    *address=value;
    FlushInstructionCache(GetCurrentProcess(),address,1);
    DWORD ignored;
    return VirtualProtect(address,1,old,&ignored)!=0;
}

void check(MH_STATUS status,Rva r=0) {
    if(status==MH_OK) return;
    log("Hook error at %08X: %s",r,MH_StatusToString(status));
    throw std::runtime_error("Hook setup aborted");
}

void stage() {
    const auto* dos=fn<const IMAGE_DOS_HEADER*>(0);
    const auto* nt=fn<const IMAGE_NT_HEADERS*>(dos->e_lfanew);
    const size_t size=nt->OptionalHeader.SizeOfImage;
    const auto code=[&](Rva r,size_t span) {
        if(r>=size || span>size-r) return false;
        const auto* sections=IMAGE_FIRST_SECTION(nt);
        for(unsigned i=0;i<nt->FileHeader.NumberOfSections;++i) {
            const auto& section=sections[i];
            const auto flags=IMAGE_SCN_MEM_EXECUTE|IMAGE_SCN_MEM_READ;
            if((section.Characteristics&flags)==flags && r>=section.VirtualAddress &&
               r-section.VirtualAddress+span<=section.Misc.VirtualSize) return true;
        }
        return false;
    };
    for (const auto& c:changes) {
        if(!code(c.site,1)) throw std::runtime_error("Patch address outside executable code");
        if(*fn<uint8_t*>(c.site)!=c.stock) {
            log("Incompatible site %08X, expected %02X, read %02X",
                c.site,c.stock,int(*fn<uint8_t*>(c.site)));
            throw std::runtime_error("Unexpected instructions at a required patch address");
        }
        if(std::count_if(changes.begin(),changes.end(),[&](auto& b){return b.site==c.site;})>1) {
            log("Duplicate patch %08X",c.site);
            throw std::runtime_error("Duplicate site");
        }
        if(c.dynamic && (c.bias < -2 || c.bias>247))
            throw std::runtime_error("Invalid capacity byte");
        for(auto& h:hooks)
            if(c.site>=h.entry && c.site<h.entry+5)
                throw std::runtime_error("Patch overlaps method entry");
    }
    for (auto& h:hooks) {
        if(!code(h.entry,5)) throw std::runtime_error("Hook address outside executable code");
        check(MH_CreateHook(fn<O>(h.entry),h.callback,h.original),h.entry);
        check(MH_QueueEnableHook(fn<O>(h.entry)),h.entry);
    }
}

// IL2CPP calls instance methods with an extra MethodInfo pointer.
using Init=void(*)(O,O,O,O,O);
Init init;
void (*destroy)(O,O);
void onInit(O fe,O db,O settings,O audio,O method) {
    currentFront=fe;
    log("Front end starting with %d seats",seats);
    partyChanged(fe);
    menusChanged(fe);
    init(fe,db,settings,audio,method);
    log("Front end initialized");
}
void onDestroy(O fe,O method) {
    if(currentFront==fe) currentFront=nullptr;
    destroy(fe,method);
}
void configure() {
    bindGame(base, directory/L"VampireParty_Data/il2cpp_data/Metadata/global-metadata.dat");
    hook(addr::FrontEnd_Init,onInit,init);
    hook(addr::FrontEnd_OnDestroy,onDestroy,destroy);
    installParty();
    installNetwork();
    installSteam();
    installMenus();
    installHud();
    installSim();
    installArena();
    installSettings();
    installCheer();
#if defined(VP_PLAYTEST)
    installPlaytest();
#endif
}
void activate() {
    stage();
    size_t written=0;
    try {
        for(auto& c:changes) {
            ++written;
            if(!writeByte(c.site,c.value)) throw std::runtime_error("Could not apply game changes");
        }
        check(MH_ApplyQueued());
    } catch(...) {
        MH_DisableHook(MH_ALL_HOOKS);
        for(size_t i=0;i<written;++i) writeByte(changes[i].site,changes[i].stock);
        throw;
    }
    log("Active: %zu hooks, %zu constants, %d seats",hooks.size(),changes.size(),seats);
}
}

void log(const char* fmt,...) {
    static std::mutex gate;
    std::lock_guard lock(gate);
    char buffer[2048]{};
    va_list args;
    va_start(args,fmt);
    vsnprintf(buffer,sizeof buffer,fmt,args);
    va_end(args);
#ifdef VP_VERIFY
    puts(buffer);
#else
    auto file=directory/L"PartyExpanded.log";
    if(FILE* f=_wfopen(file.c_str(),L"a")) {
        SYSTEMTIME t; GetLocalTime(&t);
        fprintf(f,"%02d:%02d:%02d.%03d %s\n",t.wHour,t.wMinute,t.wSecond,t.wMilliseconds,buffer);
        fclose(f);
    }
#endif
}
void registerHook(Rva r,O detour,O* original){hooks.push_back({r,detour,original});}
void patch(Rva r,uint8_t expected,uint8_t replacement){changes.push_back({r,expected,replacement,false,0});}
void limitByte(Rva r,uint8_t expected,int bias){changes.push_back({r,expected,uint8_t(seats+bias),true,bias});}
O front(){return currentFront;}
int capacity(){return seats;}
int preference(){return saved;}
void setCapacity(int n) {
    if(n==seats||n<2||n>8) return;
    for(auto& c:changes) if(c.dynamic && *fn<uint8_t*>(c.site)!=c.value) {
        log("Seat change cancelled: modified code at %08X",c.site);
        return;
    }
    for(auto& c:changes) if(c.dynamic && !writeByte(c.site,uint8_t(n+c.bias))) {
        for(auto& b:changes) if(b.dynamic) writeByte(b.site,b.value);
        log("Seat change cancelled: unavailable code at %08X",c.site);
        return;
    }
    for(auto& c:changes) if(c.dynamic) c.value=uint8_t(n+c.bias);
    seats=n;
    if(currentFront) {
        partyChanged(currentFront);
        menusChanged(currentFront);
    }
    log("Room capacity %d",seats);
}
void setPreference(int n) {
    if(n<2||n>8) return;
    setCapacity(n);
    if(capacity()!=n) return;
    saved=n;
    if(team::saved) setTeamSplit(0);
    if(!WritePrivateProfileStringW(L"Party",L"MaxPlayers",std::to_wstring(n).c_str(),
                                   (directory/L"PartyExpanded.ini").c_str()))
        log("Could not save setting, keeping current session preference");
}
void setTeamSplit(int first) {
    if(first<0 || first>=capacity()) return;
    team::requested=team::saved=first;
    if(!WritePrivateProfileStringW(L"Party",L"TeamSplit",std::to_wstring(first).c_str(),
                                   (directory/L"PartyExpanded.ini").c_str()))
        log("Could not save team split, keeping current session preference");
}
void setMapScaling(bool enabled) {
    mapScale::saved=mapScale::enabled=enabled;
    if(!WritePrivateProfileStringW(L"Party",L"MapScaling",enabled?L"1":L"0",
                                   (directory/L"PartyExpanded.ini").c_str()))
        log("Could not save map scaling preference");
}

#ifndef VP_VERIFY
DWORD WINAPI start(LPVOID) {
    bool initialized=false;
    bool active=false;
    try {
        wchar_t exe[MAX_PATH]{};
        if(!GetModuleFileNameW(nullptr,exe,MAX_PATH)) return 1;
        fs::path path(exe);
        if(_wcsicmp(path.filename().c_str(),L"VampireParty.exe")!=0) return 1;
        directory=path.parent_path();
        log("Party Expanded %s",release::modVersion);
        saved=int(GetPrivateProfileIntW(L"Party",L"MaxPlayers",4,(directory/L"PartyExpanded.ini").c_str()));
        if(saved<2||saved>8) saved=4;
        seats=saved;
        const int chosen=int(GetPrivateProfileIntW(L"Party",L"TeamSplit",0,(directory/L"PartyExpanded.ini").c_str()));
        team::requested=team::saved=(chosen>0 && chosen<seats)?chosen:0;
        mapScale::enabled=mapScale::saved=GetPrivateProfileIntW(
            L"Party",L"MapScaling",1,(directory/L"PartyExpanded.ini").c_str())!=0;
        log("Map scaling %s",mapScale::saved?"on":"off");
        for(int tries=0;tries<3000 && !base;++tries) {
            base=reinterpret_cast<uintptr_t>(GetModuleHandleW(L"GameAssembly.dll"));
            if(!base) Sleep(5);
        }
        if(!base) throw std::runtime_error("GameAssembly did not load");
        wchar_t module[MAX_PATH]{};
        if (!GetModuleFileNameW(HMODULE(base),module,MAX_PATH) ||
            !fs::equivalent(module,directory/L"GameAssembly.dll"))
            throw std::runtime_error("Unexpected game module location");
        check(MH_Initialize());
        initialized=true;
        configure();
        activate();
        active=true;
    } catch(const std::exception& e) {
        log("Mod inactive: %s",e.what());
        if(initialized) MH_Uninitialize();
    }
    // Informational only. This worker shows the notice after activation so
    // waiting for the dialog can never delay Unity's startup or hook setup.
    if(!directory.empty()) try {
        auto installed=release::detect(directory);
        log("%s",installed.describe().c_str());
        auto notice=release::warning(installed,active);
        if(!notice.empty()) {
            log("Newer game detected. Showing compatibility notice.");
            MessageBoxW(nullptr,notice.c_str(),L"Vampire Party Expanded - Newer game version",
                        MB_OK|MB_ICONWARNING|MB_SETFOREGROUND|MB_TOPMOST);
        }
    } catch(const std::exception& e) {log("Could not display build information: %s",e.what());}
    return active?0:1;
}
#else
// Offline test: map as an image without binding imports or running the game.
int verify(const fs::path& game) {
    directory=fs::absolute(game);
    auto installed=release::detect(directory);
    log("%s, newer build notice: %s",installed.describe().c_str(),installed.newer()?"yes":"no");
    base=uintptr_t(LoadLibraryExW((directory/L"GameAssembly.dll").c_str(),nullptr,DONT_RESOLVE_DLL_REFERENCES));
    if(!base) {log("Image mapping failed: %lu",GetLastError());return 2;}
    int result=0;
    try {
        check(MH_Initialize());
        configure();
        activate();
        for(int n:{2,3,4,5,6,7,8,2,8,4}) {
            setCapacity(n);
            if(seats!=n) throw std::runtime_error("Seat switch failed");
            for(auto& c:changes) if(*fn<uint8_t*>(c.site)!=(c.dynamic?n+c.bias:c.value))
                throw std::runtime_error("Unexpected constant after switching");
        }
        check(MH_DisableHook(MH_ALL_HOOKS));
        for(auto& c:changes) if(!writeByte(c.site,c.stock)) throw std::runtime_error("Restore failed");
        log("All capacity switches, hook bindings and constants verified");
    } catch(const std::exception& e) {log("%s",e.what());result=1;}
    MH_Uninitialize();
    FreeLibrary(HMODULE(base));
    return result;
}
#endif
}

#ifdef VP_VERIFY
int wmain(int argc,wchar_t** argv){return argc==2 ? vp::verify(argv[1]) : 2;}
#else
extern "C" __declspec(dllexport) void InitializeASI() {
    static std::once_flag once;
    std::call_once(once,[]{
        // Unity loads GameAssembly later. Never block its startup thread.
        if (auto t=CreateThread(nullptr,0,vp::start,nullptr,0,nullptr)) CloseHandle(t);
    });
}
#endif
