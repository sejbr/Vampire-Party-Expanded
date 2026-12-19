#pragma once
#include "vp.hpp"
#include "method_index.hpp"
#include "site.hpp"
#include "../third_party/minhook/src/hde/hde64.h"

namespace vp {
// Resolve the complete plan before installing any hooks or writing game memory.
// The verifier and the ASI both take this path, independent of Steam build IDs.
inline void bindGame(uintptr_t image,const std::filesystem::path& metadata) {
    using namespace addr;
    MethodIndex index(image,metadata);
    constexpr auto steam="VampireParty.Steam.dll";
    constexpr auto room="VampireParty.Steam.PublicRoom";
    const int reader=index.arity(steam,room,"Read");
    if(reader!=6 && reader!=8)
        throw std::runtime_error("PublicRoom.Read has an unsupported signature ("+std::to_string(reader)+" arguments)");
    readIncludesFull=reader==8;
    hasFull=index.arity(steam,room,"get_Full",true)>=0;
    hasJoinable=index.arity(steam,room,"get_Joinable",true)>=0;
    hasBrowseHost=index.arity("VampireParty.UI.dll","VampireParty.UI.FrontEnd","get_OfferPublicHost",true)==0;
    listingLimits=index.hasField(steam,"VampireParty.Steam.SteamListing","memberLimit");
    constexpr auto net="VampireParty.Net.dll";
    constexpr auto input="VampireParty.Net.LockstepInput";
    connectionLinks=index.hasField(net,input,"links");
    nativeProtocol=0;
    auto site=[&](Rva entry,std::string_view pattern,size_t target,bool capture=false,bool optional=false) -> Rva {
        const auto size=index.endOf(entry)-entry;
        std::span<const uint8_t> body(reinterpret_cast<const uint8_t*>(image+entry),size);
        const size_t start=binding::locate(body,pattern,target,capture,optional);
        if(start==std::string_view::npos) return 0;
        // A byte string inside an operand must not be used as an instruction.
        const size_t end=start+pattern.size()/2;
        size_t pos=0;
        while(pos<end) {
            uint8_t buffer[32]{};
            std::memcpy(buffer,body.data()+pos,std::min<size_t>(15,body.size()-pos));
            hde64s decoded{};
            const auto n=hde64_disasm(buffer,&decoded);
            if(!n || (decoded.flags&F_ERROR) || (pos<start && pos+n>start) || pos+n>end)
                throw std::runtime_error("Cannot confirm instruction boundaries");
            pos+=n;
        }
        if(capture) {
            auto value=body[start+target];
            if(!value || value>=100 || (nativeProtocol && value!=nativeProtocol))
                throw std::runtime_error("Unexpected or conflicting game protocol numbers");
            nativeProtocol=value;
        }
        return entry+Rva(start+target);
    };
    auto relative=[&](Rva displacement,bool code) -> Rva {
        // Both the CALL and the RIP-relative load are in the same matched sequence.
        int32_t delta;
        std::memcpy(&delta,reinterpret_cast<const void*>(image+displacement),sizeof delta);
        int64_t dest=int64_t(displacement)+4+delta;
        if(dest<=0 || dest>UINT32_MAX || !index.validTarget(Rva(dest),code))
            throw std::runtime_error("Unexpected relative target");
        return Rva(dest);
    };
    auto api=[&](const char* name) -> Rva {
        const auto p=uintptr_t(GetProcAddress(HMODULE(image),name));
        if(p<=image || p-image>UINT32_MAX || !index.validTarget(Rva(p-image),true))
            throw std::runtime_error("Missing native export");
        return Rva(p-image);
    };
    auto field=[&](const char* dll,const char* type,const char* name) {
        int offset=index.fieldOffset(dll,type,name);
        if(offset<16 || offset>1024*1024) throw std::runtime_error("Invalid instance field");
        return offset;
    };
    auto linksAllocation=[&](Rva ctor) {
        // Check both the array store and write barrier against the named
        // field. A different four-element allocation must never match.
        auto capacity=site(ctor,"BA04000000488B0D????????E8????????488D8B????????488983????????",1);
        const int offset=field(net,input,"links");
        for(int displacement:{19,26}) {
            int actual{};
            std::memcpy(&actual,reinterpret_cast<const void*>(image+capacity+displacement),sizeof actual);
            if(actual!=offset) throw std::runtime_error("Connection array field changed");
        }
        return capacity;
    };
    const char* current="metadata";
    try {
#define VP_BIND(id, expression) current=#id; id=expression;
#define VP_OFFSET(id, fixture, expression) current=#id; id=expression;
#include "targets.hpp"
#undef VP_OFFSET
#undef VP_BIND
        separateFullLimit=SteamListing_full!=0;
        // The side flag lives in padding used by the inline team comparisons.
        current="Body padding";
        const char* body="VampireParty.Gameplay.Match.Body";
        const char* gameplay="VampireParty.Gameplay.dll";
        if(field(gameplay,body,"Slot")!=16 || field(gameplay,body,"Exists")!=20 ||
           field(gameplay,body,"Position")!=24 ||
           index.fieldIndex(gameplay,body,"Position")!=1+index.fieldIndex(gameplay,body,"Exists"))
            throw std::runtime_error("Team flag storage changed");
    } catch(const std::exception& e) {
        throw std::runtime_error(std::string(current)+": "+e.what());
    }
    log("Lobby reader: %d arguments, join check: %s, Steam listing: %s",reader,
        hasJoinable?"Joinable":hasFull?"Full":"direct",!listingLimits?"classic":SteamListing_full?"full only":"public");
    log("Resolved game methods and fields. FrontEnd.get_Ready limit at %08X, native protocol %u",
        FrontEnd_get_Ready_site1,unsigned(nativeProtocol));
}
}
