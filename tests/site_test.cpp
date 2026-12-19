#include "../src/site.hpp"
#include <cassert>
#include <cstdio>

int main() {
    using vp::binding::locate;
    constexpr uint8_t before[]{0xBA,4,0,0,0,0xE8,1,2,3,4,0xCC};
    constexpr uint8_t moved[]{0x90,0x90,0x90,0xBA,4,0,0,0,0xE8,5,6,7,8};
    constexpr auto pattern="BA04000000E8????????";
    assert(locate(before,pattern,1)+1==1);
    assert(locate(moved,pattern,1)+1==4);
    auto reject=[](std::span<const uint8_t> code,std::string_view text,size_t target) {
        try { locate(code,text,target); } catch(const std::runtime_error&) { return; }
        assert(false);
    };
    reject(moved,"BA05000000E8????????",1);
    reject(moved,"9090",0);
    assert(locate(moved,"BA05000000E8????????",1,false,true)==std::string_view::npos);
    try {locate(moved,"9090",0,false,true);assert(false);} catch(const std::runtime_error&) {}
    reject(moved,pattern,6);
    reject(moved,pattern,10);
    reject(moved,"BA0",0);
    reject(moved,"GG",0);
    reject({},pattern,1);
    puts("Moved instructions, changed displacements, ambiguous and missing sites passed");
}
