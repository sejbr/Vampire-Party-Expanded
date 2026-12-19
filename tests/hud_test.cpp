#include "../src/hud.cpp"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <unordered_map>
namespace vp{
uintptr_t base;
int seats=8;
int countClones=0;
O currentFront;
O front(){return currentFront;}
O fighterViewType,ghostViewType;
O klass(const char* assembly,const char* ns,const char* type){
 assert(!std::strcmp(assembly,"VampireParty.Gameplay.dll"));
 assert(!std::strcmp(ns,"VampireParty.Gameplay.Match"));
 if(!std::strcmp(type,"FighterView")) return fighterViewType;
 assert(!std::strcmp(type,"GhostView"));
 return ghostViewType;
}
constexpr int stageLabels=0x98;
O field(O instance,const char* name){
 if(!std::strcmp(name,"labels"))return obj(instance,stageLabels);
 assert(!std::strcmp(name,"<Party>k__BackingField") && instance==front());
 return obj(instance,0x418);
}
O str(const char* value){return const_cast<char*>(value);}
O block(int n=0,int bytes=1024){ O p=std::calloc(1,bytes); at<int>(p,0x18)=n; return p; }
O newArray(O o,int n){return o?block(n):nullptr;}
O resize(O o,int n,int,bool){if(len(o)==n)return o; O r=newArray(o,n); for(int i=0;i<std::min(n,len(o));i++)setItem(r,i,item(o,i));return r;}
void put(O o,int off,O v){at<O>(o,off)=v;}
O clone(O c){assert(c);++countClones;return block();}
O transform(O c){return c;}
O invoke(O o,const char* method,std::initializer_list<O> args){
 assert(strcmp(method,"set_sizeDelta")==0);at<V2>(o,0x80)=*reinterpret_cast<V2*>(*args.begin());return nullptr;}
void scale(O c,float x,float y,float z){at<V3>(c,0x50)={x,y,z};}
void anchor(O c,float x,float y){at<V2>(c,0x70)={x,y};}
void active(O c,bool s){at<bool>(c,0x20)=s;}
void log(const char*,...){assert(false);}
void patch(Rva,uint8_t,uint8_t){}
void registerHook(Rva,O,O*){}
int capacity(){return seats;}
void resetMock(O hud,O sim,O){
 int n=std::max(4,playerCount(sim));O hands=obj(obj(hud,hudUi),cursors);
 assert(len(hands)>=n);
 for(int i=0;i<n;++i){O h=item(hands,i);assert(h);for(int j=0;j<i;++j)assert(h!=item(hands,j));}
 for(int k: {handDevice,handPos,handPlaced}) assert(len(obj(hud,k))==n);
 assert(len(obj(hud,lastLevels))>=n);
 // Simulate the game's pool binding all visible players before resizing.
 O pool=obj(obj(hud,hudUi),platePool);
 O plates=obj(obj(pool,poolItems),0x10);
 for(int i=0;i<len(plates);i++){
  O image=obj(item(plates,i),portraitImage);
  at<V2>(image,0x80)={304,171};
  at<V2>(image,0x70)={-96,25};
 }
}
int previewSlot=-1,ghostPalette=-1,glowSlot=-1,stageClosed=0;
void mockClose(O,O){++stageClosed;}
int scoreAt(O sim,int slot,O){
 assert(slot>=0 && slot<playerCount(sim));
 return at<int>(sim,0x100+slot*4);
}
void testTallyTiming(){
 O board=block(),motion=block();
 put(board,0x48,motion);
 at<float>(motion,0x1C)=0.15f;
 at<float>(motion,0x38)=0.12f;
 at<float>(motion,0x60)=0.10f;
 at<float>(motion,0x5C)=0.75f;
 tickTally=[](O screen,float elapsed,float window,O){
  O def=obj(screen,0x48);
  int gaps=len(obj(screen,0x90))-1;
  assert(elapsed==1.25f && window==4.95f);
  assert(at<float>(def,0x5C)==0.75f);
  float rows=gaps*at<float>(def,0x1C);
  float gainsTime=gaps*at<float>(def,0x38);
  float exits=gaps*at<float>(def,0x60);
  assert(std::abs(rows-std::min(gaps,3)*0.15f)<0.0001f);
  assert(std::abs(gainsTime-std::min(gaps,3)*0.12f)<0.0001f);
  assert(std::abs(exits-std::min(gaps,3)*0.10f)<0.0001f);
  float duration=0.15f+rows+2*(0.35f+0.35f+gainsTime+0.25f)+0.25f+0.2f+0.75f+exits+0.1f;
  assert(duration<=window);
  if(gaps>=3)assert(std::abs(duration-4.82f)<0.0001f);
 };
 for(int n:{2,3,4,5,6,7,8,8,4}){
  put(board,0x90,block(n));
  onTickTally(board,1.25f,4.95f,nullptr);
  assert(at<float>(motion,0x1C)==0.15f && at<float>(motion,0x38)==0.12f);
  assert(at<float>(motion,0x60)==0.10f);
 }
 puts("Pass: tally animations fit the 4.95s window and restore original timing");
}
void checkResults(O hud,O sim,O){
 const int n=playerCount(sim),cut=team::split(n);
 const bool custom=at<bool>(sim,teamMode) && (n!=4||cut!=2);
 O screen=obj(obj(hud,hudUi),results),header=obj(screen,0x38);
 onShowHeader(header,str("RESULTS"),nullptr,nullptr,nullptr);
 O closure=block(),f=block();
 put(closure,0x10,sim);
 if(!custom){
  assert(!showing && std::strcmp((char*)obj(header,0x38),"RESULTS")==0);
  assert(onPlace(sim,f,nullptr)==99 && onSortKey(closure,f,nullptr)==99);
  return;
 }
 int red=0,blue=0;
 for(int i=0;i<n;++i)(i<cut?red:blue)+=scoreAt(sim,i,nullptr);
 const char* heading=red==blue?"DRAW":red>blue?"RED WINS":"BLUE WINS";
 assert(showing && std::strcmp((char*)obj(header,0x38),heading)==0);
 assert(showing->points[0]==red && showing->points[1]==blue);
 onShowHeader(screen,str("OTHER"),nullptr,nullptr,nullptr);
 assert(std::strcmp((char*)obj(screen,0x38),"OTHER")==0);
 put(screen,0x38,header);
 for(int i=0;i<n;++i){
  at<int>(f,fighterSlot)=i;
  assert(onPlace(sim,f,nullptr)==1+int(i<cut?red<blue:blue<red));
  int key=onSortKey(closure,f,nullptr);
  for(int j=0;j<n;++j){
   at<int>(f,fighterSlot)=j;
   int other=onSortKey(closure,f,nullptr);
   if((i<cut)!=(j<cut))assert((key>other)==((i<cut)==(red>=blue)));
   else assert((key>other)==(scoreAt(sim,i,nullptr)>scoreAt(sim,j,nullptr)));
  }
 }
}
void testTeams(O hud,O sim){
 O ui=obj(hud,hudUi),screen=obj(ui,results),board=obj(ui,tally),entries=block(),items=block(8);
 O statics=block(),f=block();
 fighterViewType=block();
 put(fighterViewType,0xB8,statics);
 put(hud,boundSim,sim);put(hud,0xD8,entries);put(entries,0x10,items);put(screen,0x38,block());
 at<bool>(sim,teamMode)=at<bool>(board,0xC8)=at<bool>(statics,0x10)=true;
 hudTeamOf=[](O,int,O){return -1;};
 player=[](O,int,int side,O)->SlotColours {return {{},{float(side),0,0,1}};};
 teamColour=[](int slot,O)->Color{return {float(slot),0,0,1};};
 ghostPaint=[](O,int slot,float,O){
  ghostPalette=slot;
  glowSlot=int(onTeamColour(slot,nullptr).r);
 };
 bindRow=[](O,O,O,O,O,bool,O){};
 playTally=[](O,O,O,O,O){};
 fillResults=checkResults;matchTotal=scoreAt;
 showHeader=[](O header,O value,O,O,O){put(header,0x38,value);};
 showStage=[](O,O,O){return true;};
 place=sortKey=[](O,O,O){return 99;};
 for(int n=2;n<=8;++n){
  put(obj(sim,0x140),0x18,block(n));
  team::currentCombatPlayers=n;
  for(int cut=1;cut<n;++cut){
   team::requested=cut;
   onBind(hud,sim,nullptr);
   O rows=obj(screen,resultRows);
   float start=-at<V2>(rows,0x70).y;
   assert(start>=254.999f && start+(102*n-9)*at<V3>(rows,0x50).y<=815.001f);
   for(int i=0;i<n;i++){
    int side=int(i>=cut);
    assert(onHudTeamOf(hud,i,nullptr)==side);
    assert(onPlayer(nullptr,i,i/2,nullptr).edge.r==side);
    assert(onTeamColour(i,nullptr).r==2*side);
    onGhostPaint(nullptr,i,1,nullptr);
    assert(ghostSide==-1 && ghostPalette==side && glowSlot==2*side);
   }
   assert(onHudTeamOf(hud,n,nullptr)==-1);
   for(int i=0;i<n;++i){
    at<int>(entries,0x18)=i;
    int slot=n-1-i; // score order is different from player order
    at<int>(f,fighterSlot)=slot;
    onRow(hud,nullptr,f,nullptr,nullptr,false,nullptr);
    item<TallyEntry>(items,i)={i,2*i,3*i,slot/2,(i+2)%n};
   }
   at<int>(entries,0x18)=n;
   onPlayTally(board,entries,nullptr,nullptr,nullptr);
   for(int i=0;i<n;++i){
    const auto& e=item<TallyEntry>(items,i);
    assert(e.team==int(n-1-i>=cut));
    assert(e.start==i && e.place==2*i && e.bonus==3*i && e.rank==(i+2)%n);
   }
   const bool podium=n==4 && cut==2;
   const int closed=stageClosed;
   base=uintptr_t(mockClose)-addr::MatchHud_CloseStage;
   assert(onShowStage(hud,sim,nullptr)==podium);
   assert(stageClosed==closed+int(!podium));
   assert(at<bool>(obj(screen,stageLabels),0x20)==podium);
   for(int winner:{-1,0,1}){
    for(int i=0;i<n;++i)at<int>(sim,0x100+i*4)=0;
    at<int>(sim,0x100+(cut-1)*4)=10+int(winner==0);
    at<int>(sim,0x100+(n-1)*4)=10+int(winner==1);
    onFillResults(hud,sim,nullptr);
    assert(!showing && onSortKey(nullptr,nullptr,nullptr)==99);
   }
  }
 }
 // Returning to a menu disables FighterView.Teams before the next StartRound.
 at<bool>(statics,0x10)=false;
 assert(onPlayer(nullptr,6,1,nullptr).edge.r==1);
 team::requested=1;
 currentFront=block(0,0x500);
 O config=block(),slots=block(8);
 put(currentFront,0x418,config);put(config,0x10,slots);at<bool>(config,0x20)=true;
 for(int i:{1,4,7})setItem(slots,i,block());
 posePreview=[](O model,int slot,O){previewSlot=slot;return model;};
 for(int i:{1,4,7}){
  assert(onPosePreview(hud,i,nullptr)==hud);
  assert(previewSlot==int(i>1));
 }
 team::currentCombatPlayers=team::requested=0;
 at<bool>(config,0x20)=at<bool>(sim,teamMode)=at<bool>(board,0xC8)=false;
 onPosePreview(hud,7,nullptr);assert(previewSlot==7);
 onFillResults(hud,sim,nullptr);
 assert(onHudTeamOf(hud,6,nullptr)==-1);
 puts("Pass: every 2-8 team split, tally order, colors, ghosts, winner, draw, ranks and podium fallback");
}
void test(){
 bind=resetMock;
 player=[](O,int,int,O)->SlotColours {return {};};
 slotFill=[](O,int,O)->Color{return {};};
 teamColour=[](int,O)->Color{return {};};
 O sim=block(),setup=block(),hud=block(),ui=block(),board=block(),screen=block();
 O tr=block(),gr=block(),rr=block();
 put(sim,0x140,setup);put(hud,hudUi,ui);put(ui,tally,board);put(ui,results,screen);
 put(board,tallyRows,tr);put(board,gains,gr);put(screen,resultRows,rr);put(screen,stageLabels,block());
 O pool=block(),list=block(8),plates=block(8);
 put(ui,platePool,pool);put(pool,poolItems,list);put(list,0x10,plates);
 for(int i=0;i<8;i++){O plate=block();setItem(plates,i,plate);put(plate,portraitImage,block());}
 for(int k:{handDevice,handPos,handPlaced,lastLevels}) put(hud,k,block(4));
 put(ui,cursors,block(4));for(int i=0;i<4;i++)setItem(obj(ui,cursors),i,block());
 for(int n: {4,2,3,5,6,7,8,2,5,8,4,8}) {
  put(setup,0x18,block(n)); onBind(hud,sim,nullptr);
  for(int i=0;i<8;i++){
   O image=obj(item(plates,i),portraitImage);
   V2 size=at<V2>(image,0x80),pos=at<V2>(image,0x70);
   if(i<4||i>=n){
    assert(size.x==304 && size.y==171 && pos.x==-96 && pos.y==25);
   }else{
    assert(size.x==size.y && size.x>=100);
    assert(pos.x>=0 && pos.x+size.x<124 && pos.y<=0 && size.y-pos.y<=150);
    assert(-pos.y+size.y/2==75);
   }
  }
  if(len(obj(ui,cursors))>4) {
   assert(at<bool>(obj(screen,stageLabels),0x20)==(n<=4));
   assert(at<V2>(tr,0x70).x==at<V2>(gr,0x70).x);
   assert(at<V3>(tr,0x50).x==at<V3>(gr,0x50).x);
   float fit=at<V3>(tr,0x50).x;
   assert(fit*(105*n-12)<=560.001f);
   float s=at<V3>(rr,0x50).x;
   assert(std::abs(at<V2>(rr,0x70).x+615*s-960)<0.001f);
   assert(-at<V2>(rr,0x70).y+at<V2>(rr,0x80).y*s<=815.001f);
   if(n<=4)assert(fit==1 && s==1);
  }
 }
 assert(countClones==4);
 for(int i=0;i<8;i++){
  assert(onPlayer(nullptr,i,-1,nullptr).edge.a==float(i>3));
  assert(onPlayer(nullptr,i,0,nullptr).edge.a==0);
  assert(onTeamColour(i,nullptr).a==float(i>3));
  assert(onSlotFill(nullptr,i,nullptr).a==float(i>3));
 }
 ghostInit=[](O){};
 O statics=block(),pal=block(4);
 ghostViewType=block();
 put(ghostViewType,0xB8,statics);put(statics,0x10,pal);
 for(int i=0;i<4;i++){setItem(pal,i,block(6));item<int>(item(pal,i),4)=i+3;}
 onGhostInit(nullptr);
 O grown=obj(statics,0x10);assert(len(grown)==8);
 for(int i=0;i<4;i++) { assert(item(pal,i)==item(grown,i));assert(item<int>(item(grown,i+4),4)==3); }
 puts("Pass: simulated HUD rebinds, static portrait bounds, layout fit and restoration, colors, ghost arrays");
 testTeams(hud,sim);
 testTallyTiming();
}
}
int main(){vp::test();}

