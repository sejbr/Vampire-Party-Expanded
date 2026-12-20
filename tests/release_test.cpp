#include "../src/release.hpp"
#include <cassert>
#include <cstdio>
using namespace vp::release;

std::string field(std::string text) {
    uint32_t length=static_cast<uint32_t>(text.size());
    std::string bytes(reinterpret_cast<const char*>(&length),4);
    bytes+=text;
    while(bytes.size()%4) bytes.push_back('\0');
    return bytes;
}

int main() {
    const std::string base=R"("AppState" { "appid" "5711280" "TargetBuildID" "99999999" )";
    assert(installedBuild(base+R"("buildid" "27539078" })")==testedBuild);
    assert(installedBuild(base+R"("buildid" "27539079" })")==testedBuild+1);
    assert(installedBuild(base+R"("other" { "buildid" "99999999" } })")==0);
    assert(installedBuild(base+R"("buildid" "27539078x" })")==0);
    assert(installedBuild(base+R"("buildid" "18446744073709551616" })")==0);
    assert(installedBuild(R"("AppState" { "appid" "8" "buildid" "99999999" })")==0);
    assert(installedBuild("")==0);
    assert(installedBuild("\xEF\xBB\xBF"+base+"\r\n\t\"buildid\"\t\t\"27539078\"\r\n}")==testedBuild);

    std::string prefix=field("6000.3.26f1")+field("1.0")+field("1.0");
    for(auto number:{"1.0.12","1.0.13","1.2.0","2.0.0.1"})
        assert(productVersion(prefix+field(number))==number);
    assert(productVersion(field("9.0.0")).empty());
    assert(productVersion(prefix+field("1.0.12").substr(0,7)).empty());
    assert(productVersion(prefix+field("1.0.12broken")).empty());
    for(auto malformed:{"","alpha","1","1.0.","1..6","1.-1.6","1.0.6.1.1","1.99999999999.0"})
        assert(!parseVersion(malformed));
    const Installed silent[]={{},{testedBuild,"1.0.12"},{27518159,"1.0.6"},
                              {0,"1.0.12.0"},{testedBuild,"unknown"}};
    for(auto& game:silent) {
        assert(warning(game,true).empty());
        assert(warning(game,false).empty());
    }
    const Installed newer[]={{testedBuild+1,"1.0.12"},{0,"1.0.13"},{testedBuild,"1.0.14"},
                             {testedBuild+1,""},{0,"1.0.12.1"},{0,"1.1"},{0,"2.0.0"}};
    for(auto& game:newer) {
        assert(warning(game,true).find(L"mod is running")!=std::wstring::npos);
        assert(warning(game,false).find(L"could not start")!=std::wstring::npos);
    }
    puts("Newer build and product warnings, absent data, older versions and pending updates passed.");
}
