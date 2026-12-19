#pragma once
#include <cstdint>
#include <span>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace vp::binding {
// Patterns begin and end on instruction boundaries. A ?? byte can cover
// a relocated target or displacement. Only protocol discovery can capture
// an immediate, which must agree across the three independent methods.
inline size_t locate(std::span<const uint8_t> code,std::string_view text,size_t target,bool capture=false,
                     bool optional=false) {
    auto digit=[](char c) -> int {
        if(c>='0' && c<='9') return c-'0';
        if(c>='A' && c<='F') return c-'A'+10;
        throw std::runtime_error("Invalid instruction pattern");
    };
    if(text.empty() || text.size()%2) throw std::runtime_error("Invalid pattern length");
    std::vector<int> bytes;
    for(size_t i=0;i<text.size();i+=2)
        bytes.push_back(text.substr(i,2)=="??" ? -1 : digit(text[i])*16+digit(text[i+1]));
    if(target>=bytes.size() || (bytes[target]<0)!=capture)
        throw std::runtime_error("Unspecified target byte");
    size_t result=std::string_view::npos;
    for(size_t i=0;i+bytes.size()<=code.size();++i) {
        size_t j=0;
        while(j<bytes.size() && (bytes[j]<0 || bytes[j]==code[i+j])) ++j;
        if(j!=bytes.size()) continue;
        if(result!=std::string_view::npos) throw std::runtime_error("Ambiguous instruction pattern");
        result=i;
    }
    if(result==std::string_view::npos && !optional) throw std::runtime_error("Required instructions changed");
    return result;
}
}
