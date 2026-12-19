#include "../src/menus.cpp"
#include <cassert>
#include <cmath>

namespace vp {
// A card doubles as its wrapper for these offline geometry checks.
uintptr_t base;
O parent(O card, O) { return obj(card,0x110) ? obj(card,0x110) : card; }
O transform(O card) { return card; }
void put(O o, int off, O p) { at<O>(o,off) = p; }
int seats;
int capacity() { return seats; }
void setCapacity(int n) { seats=n; }
O currentFront;
O front() { return currentFront; }
// FrontEnd moved these references in 1.0.7. The test models the new layout
// without supplying any offsets directly to the production code.
constexpr int kUi = 0x3E0, kParty = 0x418, kMembers = 0x50, kHands = 0x60, kTokens = 0x68;
constexpr int kPlayers = 0xC0, kArena = 0xC8, kFighters = 0xD0, kWeapons = 0xD8;
constexpr int kSetupCards = 0x38, kTeamLabels = 0x40, kSelectCards = 0x68, kCardRow = 0x70;
constexpr int kMemberRows = 0x20, kCardBaseScale = 0xE0;
O setupScreen;
int lookups = 0;
bool missingScale = false;
int offset(O owner, const char* name) {
    ++lookups;
    if (!owner) return -1;
    if (!std::strcmp(name,"cards")) return owner == setupScreen ? kSetupCards : kSelectCards;
    if (!std::strcmp(name,"baseScale")) return missingScale ? -1 : kCardBaseScale;
    static constexpr struct { const char* name; int pos; } entries[] = {
        {"ui",kUi},{"<Party>k__BackingField",kParty},{"roomMembers",kMembers},
        {"hands",kHands},{"tokens",kTokens},{"players",kPlayers},{"arena",kArena},
        {"fighters",kFighters},{"weapons",kWeapons},{"teamLabels",kTeamLabels},
        {"showCards",0x60},{"cardRow",kCardRow},{"rows",kMemberRows}
    };
    for (auto entry : entries) if (!std::strcmp(name,entry.name)) return entry.pos;
    return -1;
}
O invoke(O target,const char* method,std::initializer_list<O> args) {
    assert(target);
    if (!std::strcmp(method,"get_Label")) return target;
    if (!std::strcmp(method,"SetParent")) {
        assert(args.size()==2 && !*static_cast<bool*>(args.begin()[1]));
        put(target,0x110,*args.begin());
    } else {
        assert(!std::strcmp(method,"set_horizontalAlignment"));
        assert(args.size()==1 && *static_cast<int*>(*args.begin())==2);
    }
    return nullptr;
}
void registerHook(Rva,O,O*) {}
void patch(Rva,uint8_t,uint8_t) {}
void log(const char*,...) {}
O str(const char*) { return nullptr; }

using Block = std::array<uint64_t,160>;
std::array<Block,160> pool{};
size_t used;
O allocate() { return pool.at(used++).data(); }
O clone(O source) { assert(source); return allocate(); }
O resize(O src,int n,int stride,bool refs) {
    assert(stride==8 && refs);
    O a=allocate();
    at<int>(a,0x18)=n;
    for (int i=0;i<std::min(n,len(src));++i) setItem(a,i,item(src,i));
    return a;
}
void populate(O owner,int off,int n) {
    O a=resize(nullptr,n);
    for (int i=0;i<n;++i) setItem(a,i,allocate());
    put(owner,off,a);
}
void active(O card,bool value) { at<bool>(card,0x100)=value; }
void scale(O card,float x,float y,float) { assert(x==y); at<float>(card,0x104)=x; }
void anchor(O card,float x,float y) { at<V2>(card,0x108)={x,y}; }
void stockSpread(O,O,O) {}
V2 stockCorner(int index,int total,Tile tile,float size,float outset,O) {
    assert(index>=0 && index<total && total<=4);
    return {tile.x+tile.width+outset-size*(index+0.5f),tile.y+size/2-outset};
}

void checkBounds(int count,bool selection) {
    for (int i=0;i<count;++i) {
        Placement p=placement(count,i,selection);
        const float width=p.scale*(selection?400.f:450.f);
        const float height=p.scale*(selection?369.f:600.f);
        const float top=-p.y-(selection?0.f:height/2);
        assert(top>=(selection?0.f:192.f) && top+height<=(selection?369.f:837.f));
        assert(p.x>=width/2 && p.x+width/2<=1920.f);
        for (int j=0;j<i;++j) {
            Placement q=placement(count,j,selection);
            assert(std::abs(q.x-p.x)>=width+10.f || std::abs(q.y-p.y)>=height+10.f);
        }
        if (count==4) assert(p.x==255+471*i && p.y==-522 && p.scale==1);
    }
}
void checkTeams(O config,O players,O screen) {
    const bool selection=screen!=nullptr;
    O cards=selection ? obj(screen,kSelectCards) : obj(players,kSetupCards);
    O panel=selection ? obj(screen,kCardRow) : item(cards,0);
    O labels=obj(players,kTeamLabels);
    float rightOfRed=0.f;
    for (int side=0;side<2;++side) {
        O label=item(labels,side);
        assert(at<bool>(label,0x100) && parent(label,nullptr)==panel);
        V2 title=at<V2>(label,0x108);
        const float s=at<float>(label,0x104);
        assert(title.x>=0 && title.x+450*s<=1920 && -title.y>=(selection ? -56 : 160));
        float left=1920, right=0;
        for (int i=0;i<capacity();++i) {
            O card=item(cards,i);
            int assigned=team::side(config,i);
            if (!selection) assert(at<bool>(card,0x100)==(assigned>=0));
            if (assigned!=side) continue;
            V2 p=at<V2>(card,0x108);
            float scale=at<float>(card,0x104);
            float w=scale*(selection?400:450),h=scale*(selection?369:600);
            float top=-p.y-(selection?0:h/2);
            assert(top>=-title.y+54*s && top+h<=(selection?369:837));
            if (!selection) assert(at<V3>(card,kCardBaseScale).x==scale);
            left=std::min(left,p.x-w/2);
            right=std::max(right,p.x+w/2);
            for (int j=0;j<i;++j) {
                if (team::side(config,j)<0) continue;
                V2 q=at<V2>(item(cards,j),0x108);
                assert(std::abs(q.x-p.x)>=w+10 || std::abs(q.y-p.y)>=h+10);
            }
        }
        assert(left>=0 && left<right && right<=1920);
        assert(std::abs((left+right)/2-(title.x+225*s))<.01f);
        if (side==0) rightOfRed=right;
        else assert(left>=rightOfRed+10);
    }
}

void checkTeamPages(O fe, O ui, O players, O shown) {
    O config=allocate();
    put(fe,kParty,config);
    populate(config,kSlots,8);
    O slots=obj(config,kSlots);
    originalPlayerPage=[](O,O){};
    for (int count=2;count<=8;++count) {
        seats=count;
        at<int>(slots,0x18)=seats;
        menusChanged(fe);
        for (int mask=1;mask<(1<<seats);++mask) {
            for (int i=0;i<8;++i) {
                bool enabled=(mask & (1<<i))!=0;
                item<bool>(shown,i)=enabled;
                if (i<seats) at<int>(item(slots,i),0x10)=enabled ? i%2 : 2;
            }
            if (team::activeCount(config)<2) continue;
            at<bool>(config,kTeams)=true;
            for (int split=0;split<8;++split) {
                team::requested=split;
                drawPlayerPage(fe,nullptr);
                checkTeams(config,players,nullptr);
                for (int key:{kFighters,kWeapons}) {
                    O screen=obj(ui,key);
                    spreadCards(screen,shown,nullptr);
                    checkTeams(config,players,screen);
                }
            }
            at<bool>(config,kTeams)=false;
            spreadCards(obj(ui,kWeapons),shown,nullptr);
            for (int i:{0,1}) assert(!at<bool>(item(obj(players,kTeamLabels),i),0x100));
            drawPlayerPage(fe,nullptr);
            for (int i:{0,1}) assert(!at<bool>(item(obj(players,kTeamLabels),i),0x100));
            for (int i=0;i<seats;++i) {
                O card=item(obj(players,kSetupCards),i);
                auto p=placement(seats,i,false);
                assert(at<bool>(card,0x100) && at<float>(card,0x104)==p.scale);
                assert(at<V2>(card,0x108).x==p.x && at<V2>(card,0x108).y==p.y);
            }
        }
    }
    team::requested=0;
}

void run() {
    base=reinterpret_cast<uintptr_t>(parent)-addr::Transform_get_parent;
    originalSpread=stockSpread;
    O fe=allocate(),ui=allocate(),players=allocate(),members=allocate();
    currentFront=fe;
    setupScreen=players;
    put(fe,kUi,ui);
    put(ui,kMembers,members);
    put(ui,kPlayers,players);
    populate(members,kMemberRows,4);
    populate(players,kSetupCards,4);
    populate(players,kTeamLabels,2);
    populate(ui,kHands,4);
    populate(ui,kTokens,4);
    // The Unity-specific clone and component lookup are outside this fixture.
    for (int key:{kArena,kFighters,kWeapons}) {
        O screen=allocate();
        at<bool>(screen,0x60)=key!=kArena;
        put(screen,kCardRow,allocate());
        populate(screen,kSelectCards,8);
        put(ui,key,screen);
    }
    missingScale=true;
    seats=8;
    menusChanged(fe);
    assert(!fields.ready && seats==4 && len(obj(ui,kHands))==4 && len(obj(players,kSetupCards))==4);
    missingScale=false;
    menusChanged(fe);
    assert(fields.ready && fields.ui==kUi && fields.party==kParty && fields.cardBaseScale==kCardBaseScale);
    const int initialLookups=lookups;
    for (int count:{4,2,3,7,8,2,5,6,4,8}) {
        seats=count;
        menusChanged(fe);
        checkBounds(count,false);
        if (count>4) checkBounds(count,true);
        assert(seats==count && len(obj(members,kMemberRows))==9);
        assert(len(obj(ui,kHands))>=count && len(obj(ui,kTokens))>=count);
        O cards=obj(players,kSetupCards);
        for (int i=0;i<len(cards);++i) {
            O card=item(cards,i);
            assert(at<bool>(card,0x100)==(i<count));
            if (i<count) assert(at<float>(card,0x104)==at<V3>(card,kCardBaseScale).x);
        }
    }
    O screen=obj(ui,kFighters),cards=obj(screen,kSelectCards);
    O shown=resize(nullptr,8);
    for (int i:{0,2,3,5,7}) item<bool>(shown,i)=true;
    spreadCards(screen,shown,nullptr);
    int position=0;
    for (int i:{0,2,3,5,7}) {
        V2 atSlot=at<V2>(item(cards,i),0x108);
        auto p=placement(5,position++,true);
        assert(atSlot.x==p.x && atSlot.y==p.y);
    }
    item<bool>(shown,0)=false;
    spreadCards(screen,shown,nullptr);
    for (int i:{2,3,5,7}) assert(at<float>(item(cards,i),0x104)==1.f);
    checkTeamPages(fe,ui,players,shown);
    assert(lookups==initialLookups);
    originalCorner=stockCorner;
    for (int count=1;count<=8;++count) {
        std::array<V2,8> positions{};
        for (int i=0;i<count;++i) {
            auto p=tokenCorner(i,count,{0,0,180,120},40,3,nullptr);
            assert(p.y==(i<4?17.f:57.f));
            for (int j=0;j<i;++j)
                assert(p.x!=positions[j].x || p.y!=positions[j].y);
            positions[i]=p;
        }
    }
}
}

int main() {
    vp::run();
    std::puts("Menu layout, all team splits, sparse selections, stacked votes and seat changes passed");
}
