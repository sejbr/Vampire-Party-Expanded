#include <cassert>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include "../src/sim.cpp"
namespace vp {
alignas(16) char scoreCopy[128],scoreArray[128],stock[128],stockArray[128];
int copies=0,starts=0;
int sideLoads=0,sideOffsets=0;
O fakeClone(O source, O) { ++copies; assert(source==stock); memcpy(scoreCopy, source, sizeof(stock)); return scoreCopy;}
uintptr_t base=0;
void put(O o, int off,O v){at<O>(o,off)=v;}
O newArray(O old, int n) { assert(old==stockArray); at<int>(scoreArray,0x18)=n; return scoreArray; }
void log(const char*,...) { assert(false); }
void fakeStart(O sim,int,O) { ++starts; at<int>(sim,0x200) = 4 - len(obj(obj(sim,0x140),0x18)); }
int fakeTeamTotal(O, int, O) { return -1; }
int fakeTotal(O sim, int slot, O) {
 assert(slot>=0 && slot<len(obj(obj(sim,0x140),0x18)));
 return 1 << slot; // unique sum for every set of members
}
void registerHook(Rva r,O detour,O* original){
 if(r==addr::MatchSim_TeamTotal) {
   assert(detour==(O)&teamTotal);
   *original=(O)&fakeTeamTotal;
   return;
 }
 assert(r==addr::MatchSim_StartRound&&detour==(O)&startRound); *original=(O)&fakeStart;
}
void patch(Rva r,uint8_t old,uint8_t next){
 if(old==0x8B && next==0x8A) { ++sideLoads; return; }
 if(old==0x10 && next==team::sideByte) { ++sideOffsets; return; }
 assert((r==addr::MatchSim_ctor_site1 && old==4 && next==8)||(r==addr::MatchSim_AddObject_site1 && old==5 && next==9));
}
void exercise(int n, int mode, int requested=-1) {
 alignas(16) char sim[1024]{},setup[256]{},fighters[256]{},full[256]{};
 alignas(16) char bodies[9][64]{};
 for(int i=0;i<=n;++i) {
   setItem(full,i,bodies[i]);
   at<int>(bodies[i],0x10)=i;
   at<bool>(bodies[i],0x14)=true;
   at<uint8_t>(bodies[i],0x15)=0xAB;
   at<float>(bodies[i],0x18)=123.5f;
 }
 team::requested=std::max(0,requested);
 at<bool>(sim,0x244)=requested>=0;
 at<int>(fighters,0x18)=n;
 at<int>(full,0x18)=n+1; // guest
 put(sim,0x218,full);
 put(sim,0x140,setup);
 put(setup,0x18,fighters);
 at<bool>(setup,0x3e) = mode==1;
 at<bool>(setup,0x40) = mode==2;
 put(sim,0x270,stock);
 copies=starts=0;
 for (int i=1;i<=4;++i) {
   base=(uintptr_t)&fakeClone - addr::Object_InstantiateCopy;
   startRound(sim,i,nullptr);
   const bool teams=requested>=0 && mode==0 && n>=2;
   assert(team::combatPlayers()==(teams?n:0));
   const int split=requested<=0?(n+1)/2:std::clamp(requested,1,n-1);
   for(int j=0;j<=n;++j) {
     assert(at<int>(bodies[j],0x10)==j);
     assert(at<bool>(bodies[j],0x14));
     assert(at<float>(bodies[j],0x18)==123.5f);
     if(teams && j<n) {
       assert(at<uint8_t>(bodies[j],0x15)==(j<split?0:2));
       for(int k=0;k<n;++k) {
         const bool same=(at<uint8_t>(bodies[j],0x15)&2)==(at<uint8_t>(bodies[k],0x15)&2);
         assert(same==((j<split)==(k<split)));
       }
     } else assert(at<uint8_t>(bodies[j],0x15)==0xAB);
   }
   if(teams) {
     base=(uintptr_t)&fakeTotal - addr::MatchSim_Total;
     assert(teamTotal(sim,0,nullptr)==(1<<split)-1);
     assert(teamTotal(sim,1,nullptr)==(1<<n)-(1<<split));
     assert(teamTotal(sim,2,nullptr)==0);
   } else if(requested<0) assert(teamTotal(sim,0,nullptr)==-1);
   assert(starts==i);
   assert(obj(stock,0x30)==stockArray);
   O points=obj(obj(sim,0x270),0x30);
   assert(item<int>(points,0)==12);
   if(n<5 || mode!=0) {
      assert(!copies && obj(sim,0x270)==stock && len(points)==4);
      assert(at<int>(sim,0x200)==4-n);
   }else{
      assert(copies==1 && obj(sim,0x270)!=stock && len(points)==n);
      assert(at<int>(sim,0x200)==0);
      assert(item<int>(points,n-1)==2);
      for(int k=0;k<n-1;++k) {
        int j=len(points)-1-at<int>(sim,0x200)++;
        assert(item<int>(points,j)<item<int>(points,j-1));
      }
   }
 }
}
}
int main(){
 using namespace vp;
 base=(uintptr_t)&fakeClone - addr::Object_InstantiateCopy;
 assert((O)&fakeClone==(O)fn<O (*)(O,O)>(addr::Object_InstantiateCopy));
 put(stock,0x10,stock);
 put(stock,0x30,stockArray);
 at<int>(stockArray,0x18)=4;
 item<int>(stockArray,0)=12;
 item<int>(stockArray,1)=6;
 item<int>(stockArray,2)=4;
 item<int>(stockArray,3)=2;
 installSim();
 assert(sideLoads==20 && sideOffsets==20);
 for(int n=1;n<=8;++n)for(int mode=0;mode<3;++mode)exercise(n,mode);
 for(int n=2;n<=8;++n)for(int requested=0;requested<=7;++requested)exercise(n,0,requested);
 exercise(8,1,1);
 exercise(8,2,7);
 exercise(8,0);
 puts("FFA, expanded placement scores, team assignments and side totals passed");
 return 0;
}

