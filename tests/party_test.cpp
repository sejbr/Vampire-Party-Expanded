#include "../src/party.cpp"
#include <cassert>
#include <cstdio>
#include <cstdlib>
namespace vp {
int current;
int capacity(){return current;}
void log(const char*,...){}
void registerHook(Rva,O,O*){}
void limitByte(Rva,uint8_t,int){}
void patch(Rva,uint8_t,uint8_t){}
void put(O o, int off,O p){at<O>(o,off)=p;}
O arr(int n,int stride){
 O p=calloc(1,32+n*stride);
 at<int>(p,0x18)=n;
 at<int>(p,0)=stride;
 return p;
}
O resize(O a,int n,int stride,bool refs){
 assert(stride==at<int>(a,0));
 if(refs)assert(stride==8);
 O b=arr(n,stride);
 memcpy((char*)b+0x20,(char*)a+0x20,std::min(n,len(a))*stride);
 return b;
}
O construct(O){
 O slot=calloc(1,0x40);
 at<int>(slot,0x10)=1;
 at<int>(slot,0x20)=-1;
 return slot;
}
O newArray(O existing,int n){return arr(n,at<int>(existing,0));}
int test(){
 O fe=calloc(1,0x4D0),cfg=calloc(1,0x28);
 // Resizing seat arrays must leave the new public-room controls untouched.
 at<bool>(fe,0x175)=true; // hostPublic
 put(fe,0x278,cfg); // browser results
 put(fe,party,cfg);
 O s=arr(4,8);
 put(cfg,partySlots,s);
 for(int i=0;i<4;i++)setItem(s,i,construct(nullptr));
 for(auto spec:seatArrays){
  assert(!obj(fe,spec.offset));
  O a=arr(4,spec.stride);
  if(spec.kind==Kind::index)for(int j=0;j<4;j++)item<int>(a,j)=-1;
  put(fe,spec.offset,a);
 }
 at<int>(fe,previousPage)=1;
 at<int>(fe,page)=2;
 at<bool>(cfg,partyTeams)=true;
 O first=item(s,0);
 bool initial=true;
 for(int k: {4,8,2,5,3,7,6,8,4,3,2,8,2}){
  current=k;
  partyChanged(fe);
  assert(at<bool>(fe,0x175) && obj(fe,0x278)==cfg);
  assert(at<int>(fe,previousPage)==1 && at<int>(fe,page)==2);
  O slots=obj(cfg,partySlots);
  assert(len(slots)==k && item(slots,0)==first);
  assert(at<bool>(cfg,partyTeams)==initial);
  at<bool>(cfg,partyTeams)=true;
  for(int split=0;split<k;++split) {
   team::requested=split;
   int expected=split?split:(k+1)/2;
   for(int i=0;i<k;++i)assert(teamForSeat(cfg,i,nullptr)==int(i>=expected));
  }
  team::requested=0;
  at<bool>(cfg,partyTeams)=false;
  assert(teamForSeat(cfg,0,nullptr)==-1);
  initial=false;
  for(int i=0;i<k;i++){
   assert(item(slots,i));
   assert(at<int>(item(slots,i),0x10)==1);
  }
  for(auto spec:seatArrays){
   O a=obj(fe,spec.offset);
   assert(len(a)==(spec.offset==arenaVote?std::max(k,4):k));
   if(spec.kind==Kind::index)for(int i=0;i<k;i++)assert(item<int>(a,i)==-1);
  }
  if(k!=4){
   O placed=obj(fe,handSet),dev=obj(fe,menuDevice);
   for(int i=0;i<k;i++){
    item<bool>(placed,i)=i%2==0;
    setItem(dev,i,(i%3==0)?fe:nullptr);
   }
   O mask=onKeepHands(fe,nullptr);assert(len(mask)==k);
   for(int i=0;i<k;i++)assert(item<bool>(mask,i)==(i%6==0));
  }
  clearExtraVotes(fe);
 }
 puts("party growth, shrink, defaults, team and cursor tests passed");
 return 0;
}
}
int main(){return vp::test();}

