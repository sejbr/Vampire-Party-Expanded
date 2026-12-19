#pragma once
#include <cstdint>
#include <cstddef>
#include <cstring>
#include <algorithm>
#include <array>
#include <string>
#include <vector>
#include <initializer_list>

namespace vp {
using O = void*;
using Rva = uint32_t;
// Production starts unbound. Standalone tests use distinct synthetic method
// IDs and fixture layouts so no installed copy of the game is needed.
namespace addr {
// Detect the reader, join rules and lobby limits independently.
inline bool readIncludesFull{}, hasFull{}, hasJoinable{}, listingLimits{};
inline bool separateFullLimit{}, connectionLinks{}, hasBrowseHost{};
inline uint8_t nativeProtocol=11;
#ifdef VP_UNIT_TEST
#define VP_BIND(id, expression) inline constexpr Rva id = __LINE__ * 8;
#define VP_OFFSET(id, fixture, expression) inline constexpr int id = fixture;
#else
#define VP_BIND(id, expression) inline Rva id{};
#define VP_OFFSET(id, fixture, expression) inline int id{};
#endif
#include "targets.hpp"
#undef VP_OFFSET
#undef VP_BIND
}
struct V2 {float x,y;};
struct V3 {float x,y,z;};
struct Color {float r,g,b,a;};
extern uintptr_t base;
template<class F> F fn(Rva r){return reinterpret_cast<F>(base+r);}
template<class T> T& at(O o,int offset){return *reinterpret_cast<T*>(static_cast<char*>(o)+offset);}
inline O obj(O o,int offset){return o?at<O>(o,offset):nullptr;}
inline int len(O a){return a?at<int>(a,0x18):0;}
template<class T=O> T& item(O a,int i){return at<T>(a,0x20+i*int(sizeof(T)));}
void put(O o,int offset,O value); // IL2CPP GC barrier
inline void setItem(O a,int i,O value){put(a,0x20+i*8,value);}
O newArray(O existing,int size); // same array class, zeroed
O resize(O existing,int size,int stride=8,bool references=true); // copies common prefix
O construct(O exemplar); // new instance, invoke parameterless constructor
O str(const char* utf8);
std::string utf8(O string);
O klass(const char* assembly,const char* ns,const char* type); // include .dll
O invoke(O o,const char* method,std::initializer_list<O> args={}); // reference args direct, value args by address
O invokeStatic(O type,const char* method,std::initializer_list<O> args={});
O unbox(O boxed);
int offset(O o,const char* field); // -1 if missing
O field(O o,const char* field);
O clone(O component); // same parent, Unity Object.Instantiate
O transform(O component);
void active(O component,bool enabled);
void scale(O component,float x,float y,float z=1);
void anchor(O component,float x,float y); // RectTransform.anchoredPosition
void log(const char* fmt,...);
void registerHook(Rva r,O detour,O* original);
template<class F> void hook(Rva r,F detour,F& original){registerHook(r,(O)detour,(O*)&original);}
// Byte addresses refer to the low immediate byte, not the instruction start.
void patch(Rva r,uint8_t expected,uint8_t replacement);
void limitByte(Rva r,uint8_t expected,int bias=0); // live capacity + bias
int capacity(); // exact 2..8
int preference(); // saved local preference
void setCapacity(int n); // main thread, updates limitByte sites then refreshes party and UI
void setPreference(int n); // persists and calls setCapacity
void setTeamSplit(int first);
namespace mapScale {
// A guest temporarily follows the host without changing the local preference.
inline bool saved=true, enabled=true;
}
void setMapScaling(bool enabled);
void installCheer();
void showCelebration();
void tickCelebration();
void steamCheer(bool hostTriggered);
O front(); // tracked FrontEnd or null
void installParty();
void installNetwork();
void installSteam();
void installMenus();
void installHud();
void installSim();
void installArena();
void installSettings();
void partyChanged(O fe); // called on FrontEnd.Init and capacity change
void menusChanged(O fe);
}
