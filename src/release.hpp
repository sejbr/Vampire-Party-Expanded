#pragma once
#include "version.h"
#include <array>
#include <charconv>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <string_view>

namespace vp::release {
constexpr char modVersion[]=VP_MOD_VERSION;
constexpr char testedVersion[]="1.0.12";
constexpr uint64_t testedBuild=27539078;
using Version=std::array<uint32_t,4>;

// Compare numeric components, including multi-digit patches and optional revisions.
inline std::optional<Version> parseVersion(std::string_view text) {
    Version result{};
    for(size_t i=0;i<result.size();++i) {
        if(text.empty()) return {};
        auto end=text.data()+text.size();
        auto [p,err]=std::from_chars(text.data(),end,result[i]);
        if(err!=std::errc{}) return {};
        if(p==end) {
            if(i<1) return {};
            return result;
        }
        if(*p!='.') return {};
        text.remove_prefix(size_t(p-text.data())+1);
    }
    return {};
}

// Steam keeps the installed build and a possibly pending TargetBuildID in
// the same manifest. Only the exact top-level AppState keys are relevant.
inline uint64_t installedBuild(std::string_view manifest) {
    int depth=0;
    std::string_view app,build;
    auto trim=[&] {
        auto n=manifest.find_first_not_of(" \t\r\n");
        manifest.remove_prefix(n==manifest.npos?manifest.size():n);
    };
    auto token=[&]() -> std::string_view {
        trim();
        if(manifest.empty() || manifest.front()!='"') return {};
        auto n=manifest.find('"',1);
        if(n==manifest.npos) return {};
        auto value=manifest.substr(1,n-1);
        manifest.remove_prefix(n+1);
        return value;
    };
    if(manifest.starts_with("\xEF\xBB\xBF")) manifest.remove_prefix(3);
    if(token()!="AppState") return 0;
    trim();
    if(!manifest.starts_with('{')) return 0;
    while(!manifest.empty()) {
        trim();
        if(manifest.empty()) break;
        if(manifest.front()=='{') { ++depth; manifest.remove_prefix(1); continue; }
        if(manifest.front()=='}') {
            manifest.remove_prefix(1);
            if(--depth==0) break;
            continue;
        }
        auto key=token();
        if(key.empty()) return 0;
        trim();
        if(manifest.starts_with('{')) continue;
        const auto before=manifest.size();
        auto value=token();
        if(before==manifest.size()) return 0;
        if(depth==1 && key=="appid") app=value;
        if(depth==1 && key=="buildid") build=value;
        if(!app.empty() && !build.empty()) break;
    }
    if(app!="5711280" || build.empty()) return 0;
    uint64_t value=0;
    auto end=build.data()+build.size();
    auto [p,err]=std::from_chars(build.data(),end,value);
    return err==std::errc{} && p==end?value:0;
}

// PlayerSettings stores the bundle version after two platform versions in
// this Unity layout. Each string has a 32-bit length and four-byte alignment.
// Ignore unknown layouts instead of guessing from arbitrary version strings.
inline std::string productVersion(std::string_view data) {
    auto field=[&](size_t& pos)->std::string_view {
        if(pos>data.size() || data.size()-pos<4) return {};
        uint32_t length{};
        std::memcpy(&length,data.data()+pos,4);
        pos+=4;
        if(length<3 || length>40 || length>data.size()-pos) return {};
        auto value=data.substr(pos,length);
        pos+=(length+3u)&~3u;
        return value;
    };
    for(size_t i=0;i+24<=data.size();i+=4) {
        size_t pos=i;
        if(!parseVersion(field(pos)) || !parseVersion(field(pos))) continue;
        auto version=field(pos);
        if(parseVersion(version)) return std::string(version);
    }
    return {};
}

struct Installed {
    uint64_t build{};
    std::string product;
    bool newer() const {
        auto parsed=parseVersion(product);
        return build>testedBuild || (parsed && *parsed>*parseVersion(testedVersion));
    }
    std::string describe() const {
        return "Game "+(product.empty()?std::string("version unknown"):product)+
               ", Steam build "+(build?std::to_string(build):"unknown");
    }
};

inline std::string readPrefix(const std::filesystem::path& path) {
    std::ifstream input(path,std::ios::binary);
    if(!input) return {};
    std::string bytes(256*1024,'\0');
    input.read(bytes.data(),static_cast<std::streamsize>(bytes.size()));
    bytes.resize(static_cast<size_t>(input.gcount()));
    return bytes;
}

inline Installed detect(const std::filesystem::path& game) {
    Installed result;
    try {
        auto steamapps=game.parent_path().parent_path();
        result.build=installedBuild(readPrefix(steamapps/L"appmanifest_5711280.acf"));
    } catch(const std::exception&) {}
    try {
        result.product=productVersion(readPrefix(game/L"VampireParty_Data/globalgamemanagers"));
    } catch(const std::exception&) {}
    return result;
}

inline std::wstring warning(const Installed& game,bool active) {
    if(!game.newer()) return {};
    std::string text="Vampire Party Expanded "+std::string(modVersion)+
        " was made for Vampire Party "+testedVersion+" (Steam build "+std::to_string(testedBuild)+").\n\n"+
        game.describe()+" is newer. The mod has not been tested with this update.\n\n";
    text+=active?"The mod is running. Some features may behave unexpectedly or cause crashes.":
                 "The mod could not start. See PartyExpanded.log in the game folder for details.";
    return {text.begin(),text.end()};
}
} // namespace vp::release
