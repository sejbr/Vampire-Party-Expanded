// The egg is local, independent of the network simulation and the game clock.
// Layered windows take premultiplied BGRA, matching the GDI+ drawing surface.
#include "vp.hpp"
#include <windows.h>
#include <objidl.h>
#include <shlwapi.h>
#include <gdiplus.h>
#include <mmsystem.h>
#include <cmath>
#include <memory>

#pragma comment(lib,"gdiplus.lib")
#pragma comment(lib,"ole32.lib")
#pragma comment(lib,"shlwapi.lib")
#pragma comment(lib,"user32.lib")
#pragma comment(lib,"gdi32.lib")
#pragma comment(lib,"winmm.lib")

namespace vp {
namespace {
using namespace Gdiplus;
using Ink=Gdiplus::Color;
constexpr ULONGLONG durationMs=17150;
constexpr float width=960, height=540, duration=durationMs*.001f, tau=6.2831853f;
const Ink cream(255,251,242), wine(90,22,69), pink(245,46,116), gold(255,193,52);

float unit(float u) {return std::clamp(u,0.f,1.f);}
float ease(float x) {float r=1-unit(x);return 1-r*r*r;}
float smooth(float x) {x=unit(x);return x*x*(3-2*x);}

// After the entrance the badge parks just above the lower-right HUD.
// Bring it partway back into the frame for the final cheer.
float corner(float t) {
    return smooth((t-1.85f)/.92f)-.41f*smooth((t-14.9f)/.77f);
}

// Keep the room behind the art visible. Only the badge and its moving
// particles draw opaque pixels. The star shape alternates long and short tips.
void star(Graphics& g,PointF p,float r,int points,Ink color,float turn=0) {
    PointF path[10];
    for(int i=0;i<points*2;++i) {
        float a=turn+tau*.5f*(float(i)/points-.5f);
        float s=(i%2?(points==4?.25f:.49f):1.f)*r;
        path[i]={p.X+std::cos(a)*s,p.Y+std::sin(a)*s};
    }
    SolidBrush fill(color);
    g.FillPolygon(&fill,path,points*2);
}

void lettering(Graphics& g,const wchar_t* words,RectF box,Ink top,Ink bottom,float stroke) {
    GraphicsPath path;
    FontFamily face(L"Segoe UI Black");
    auto family=face.GetLastStatus()==Ok?&face:FontFamily::GenericSansSerif();
    path.AddString(words,-1,family,FontStyleRegular,100.f,PointF(),StringFormat::GenericTypographic());
    RectF b;
    path.GetBounds(&b);
    if(b.Width<=0 || b.Height<=0) return;
    Matrix mat(box.Width/b.Width,0,-.16f*box.Height/b.Height,box.Height/b.Height,
               box.X-b.X*box.Width/b.Width+.16f*b.Y*box.Height/b.Height,box.Y-b.Y*box.Height/b.Height);
    path.Transform(&mat);
    if(stroke>0) {
        Pen rim(wine,stroke);
        rim.SetLineJoin(LineJoinRound);
        auto saved=g.Save();
        g.TranslateTransform(-1.f,4.f);
        g.DrawPath(&rim,&path);
        g.Restore(saved);
        g.DrawPath(&rim,&path);
    }
    LinearGradientBrush fill(box,top,bottom,LinearGradientModeVertical);
    g.FillPath(&fill,&path);
}

// Cache the lettering and the illustration at startup of each celebration.
// Their local origins are the top left of the ribbon and the sticker.
void ribbon(Graphics& g,bool guest) {
    PointF banner[]={{13,70},{666,70},{727,70},{656,168},{706,265},{17,265},{77,167}};
    LinearGradientBrush gradient(PointF(0,66),PointF(0,270),Ink(255,110,150),Ink(204,11,101));
    Pen shadow(wine,14.f),outline(cream,7.f);
    shadow.SetLineJoin(LineJoinRound);
    outline.SetLineJoin(LineJoinRound);
    g.DrawPolygon(&shadow,banner,7);
    g.FillPolygon(&gradient,banner,7);
    g.DrawPolygon(&outline,banner,7);
    // Two rows of track markings at each end.
    SolidBrush light(cream),dark(wine);
    for(int i=0;i<2;++i) for(int j=0;j<7;++j) for(float left:{87.f,613.f}) {
        float y=81.f+j*24.f;
        float x=left+i*24.f-j*3.f;
        PointF block[]={{x,y},{x+24,y},{x+21,y+24},{x-3,y+24}};
        g.FillPolygon((i+j)%2?&light:&dark,block,4);
    }
    PointF tag[]={{190,16},{421,16},{412,62},{181,62}};
    Pen edge(gold,5.f);
    edge.SetLineJoin(LineJoinRound);
    g.FillPolygon(&dark,tag,4);
    g.DrawPolygon(&edge,tag,4);
    star(g,{208,39},10,5,gold);
    star(g,{394,39},10,5,gold);
    lettering(g,guest?L"SECRET GUEST":L"SECRET BONUS",{230,30,146,18},cream,cream,0);
    if(guest) {
        lettering(g,L"HARU",{175,82,261,74},cream,Ink(255,213,224),11);
        lettering(g,L"URARA!",{150,174,312,77},Ink(255,254,176),gold,11);
    } else {
        lettering(g,L"VICTORY",{151,82,292,74},cream,Ink(255,213,224),11);
        lettering(g,L"LAP!",{177,174,218,77},Ink(255,254,176),gold,11);
    }
}

void trophy(Graphics& g) {
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    Pen border(cream,16.f),edge(wine,7.f);
    border.SetLineJoin(LineJoinRound);
    edge.SetLineJoin(LineJoinRound);
    LinearGradientBrush metal(PointF(49,120),PointF(213,150),Ink(255,239,130),Ink(223,93,13));
    SolidBrush shine(cream),dark(wine),trim(gold);
    // Both handles pass behind the bowl.
    for(int x:{20,151}) {
        Pen rim(cream,31.f),line(wine,22.f),handle(gold,10.f);
        for(Pen* pen:{&rim,&line,&handle}) g.DrawEllipse(pen,x,122,89,80);
    }
    GraphicsPath cup;
    cup.AddBezier(51,105,51,190,67,218,113,237);
    cup.AddBezier(113,237,120,268,98,278,78,284);
    cup.AddLine(78,284,182,284);
    cup.AddBezier(182,284,162,278,140,268,147,237);
    cup.AddBezier(147,237,193,218,209,190,209,105);
    cup.CloseFigure();
    g.DrawPath(&border,&cup);
    g.FillPath(&metal,&cup);
    g.DrawPath(&edge,&cup);
    g.FillEllipse(&shine,43,86,174,34);
    g.FillEllipse(&dark,48,90,164,26);
    g.FillEllipse(&trim,56,95,148,15);
    g.FillEllipse(&dark,89,130,82,82);
    g.FillEllipse(&shine,95,136,70,70);
    star(g,{130,171},33,5,wine);
    star(g,{130,171},23,5,pink);
    PointF plinth[]={{64,283},{196,283},{210,329},{50,329}};
    g.DrawPolygon(&border,plinth,4);
    g.FillPolygon(&dark,plinth,4);
    for(int x:{90,130,170}) star(g,{float(x),306},x==130?18.f:11.f,5,gold);
    star(g,{203,95},36,4,wine);
    star(g,{203,95},28,4,cream);
}

void sticker(Graphics& g,Bitmap& source) {
    ColorMatrix white={{{0,0,0,0,0},{0,0,0,0,0},{0,0,0,0,0},{0,0,0,1,0},{1,1,1,0,1}}};
    ImageAttributes tint;
    tint.SetColorMatrix(&white);
    for(int i=0;i<16;++i) {
        float angle=i*tau/16;
        RectF dest(10+5*std::cos(angle),10+5*std::sin(angle),240,415);
        g.DrawImage(&source,dest,0.f,0.f,240.f,415.f,UnitPixel,&tint);
    }
    g.DrawImage(&source,RectF(10,10,240,415));
}

void burst(Graphics& g,float t) {
    SolidBrush sun(Ink(255,208,67)),rays(Ink(255,247,170));
    g.FillEllipse(&sun,-180,-180,360,360);
    for(int i=0;i<16;++i) {
        const float a=i*tau/16+.27f*t;
        PointF tri[]={{0,0},{180*std::cos(a),180*std::sin(a)},
                      {180*std::cos(a+.16f),180*std::sin(a+.16f)}};
        g.FillPolygon(&rays,tri,3);
    }
    Pen rim(cream,8.f),inset(pink,5.f);
    g.DrawEllipse(&rim,-180,-180,360,360);
    g.DrawEllipse(&inset,-170,-170,340,340);
}

void confetti(Graphics& g,float t,bool frontLayer) {
    if(t<0) return;
    const Ink colors[]={gold,cream,Ink(255,106,168),Ink(95,235,229)};
    for(int i=0;i<44;++i) {
        if((i%3==0)!=frontLayer) continue;
        // Each stream has a launch angle, velocity, delay and freefall phase.
        float age=std::fmod(t+.04f*(i%7),2.15f);
        float a=(i*17%43)*.071f+.08f;
        float vx=std::cos(a)*(110+27.f*(i%5)),vy=std::sin(a)*(210+20.f*(i%7));
        float x=(i%2?705.f:270.f)+(vx+(i%2?30.f:-30.f))*age;
        float y=280-vy*age+173*age*age;
        if(x<15 || x>width-15 || y<12 || y>height-12) continue;
        if(frontLayer && x>214 && x<744 && y>128 && y<373) continue;
        float w=unit(age*4)*unit((2.15f-age)*4);
        auto state=g.Save();
        g.TranslateTransform(x,y);
        g.RotateTransform(20*i+age*250);
        g.ScaleTransform(w*(.3f+.7f*std::abs(std::cos(i+7*age))),w);
        SolidBrush fill(colors[i%4]);
        if(i%4==0) star(g,{},10,5,colors[i%4]);
        else g.FillRectangle(&fill,-4,-8,8,16);
        g.Restore(state);
    }
}

constexpr float claps[]={3.20f,3.76f,7.57f,8.19f,15.95f,16.55f};

// Each clap sends a ring of stars out from the raised hand. The first
// gesture in a pair tips left and the second one tips right.
void cheers(Graphics& g,float time) {
    for(float beat:claps) {
        float u=(time-beat+.03f)/.52f;
        if(u<0 || u>=1) continue;
        float spread=26+94*ease(u);
        for(int i=0;i<9;++i) {
            float angle=i*tau/9.f+.7f*u;
            PointF p{655+spread*std::cos(angle),69+spread*.65f*std::sin(angle)};
            float radius=(i%2?14.f:24.f)*(1-u);
            star(g,p,radius+4*(1-u),5,cream,angle);
            star(g,p,radius,5,i%2?pink:gold,angle);
        }
    }
}

void paint(Graphics& g,float t,Bitmap& title,Bitmap& art,float musicTime=-1.f) {
    if(musicTime<0) musicTime=t;
    float leave=unit((t-16.61f)/.54f);
    float pop=ease((t-.16f)/.5f);
    float bounce=0,tilt=0;
    for(int i=0;i<6;++i) {
        float dt=musicTime-claps[i];
        float arc=smooth((dt+.14f)/.14f)*(1-smooth(dt/.28f));
        bounce+=arc;
        tilt+=arc*(i%2?1.f:-1.f);
    }
    auto placement=g.Save();
    float parked=corner(t);
    float zoom=(1-.61f*parked)*(1+.045f*bounce);
    g.TranslateTransform(width*(.5f+.29f*parked),height*(.5f+.09f*parked));
    g.ScaleTransform(zoom,zoom);
    g.TranslateTransform(-width*.5f,-height*.5f);
    auto origin=g.Save();
    g.TranslateTransform(930*leave*leave,0.f);
    confetti(g,t-.45f,false);
    if(pop>.005f) {
        auto state=g.Save();
        g.TranslateTransform(631.f,267.f);
        g.ScaleTransform(pop,pop);
        burst(g,t);
        g.Restore(state);
    }
    // A single jump with a soft landing and a quiet bounce during the hold.
    float enter=ease(t/.62f),hop=unit(t/.82f);
    float cx=675-995*(1-enter)+8*tilt,cy=270-44*4*hop*(1-hop)+4*std::sin(5*t)-31*bounce;
    if(t<.61f || leave>.01f) {
        for(int i=0;i<11;++i) {
            Pen speed(i%2?gold:cream,i%3+3.f);
            float y=cy+23*i-115;
            g.DrawLine(&speed,cx-120.f,y,cx-156.f-std::fmod(754*t+67*i,180.f),y);
        }
    }
    auto state=g.Save();
    g.TranslateTransform(87-880*(1-ease((t-.17f)/.56f)),147.f);
    g.RotateTransform(-4.f-1.9f*bounce);
    g.DrawImage(&title,RectF(0,0,740,280));
    g.Restore(state);
    state=g.Save();
    g.TranslateTransform(cx,cy);
    g.RotateTransform(-12*(1-enter)+1.4f*std::sin(4*t)+5.5f*tilt);
    g.DrawImage(&art,RectF(-130,-217.5f,260,435));
    g.Restore(state);
    cheers(g,musicTime);
    g.Restore(origin);
    confetti(g,t-.48f,true);
    for(auto p:{PointF(176,160),PointF(128,389),PointF(513,94),PointF(774,112),PointF(854,268),PointF(802,405),PointF(443,423)}) {
        float radius=(16+8*std::sin(.03f*p.X+t*6))*pop;
        star(g,p,radius+2,4,gold);
        star(g,p,radius*.76f,4,cream);
    }
    g.Restore(placement);
}

// Optional accompaniment, opened only after the guest actually appears.
// The audio handle and its single PCM buffer belong solely to this overlay.
// Never interrupt another game sound or adjust the output device's volume.
struct Music {
    HWAVEOUT device{};
    WAVEHDR buffer{};
    DWORD rate{};
};
Music music;

void stopMusic() {
    if(!music.device) return;
    if(music.buffer.dwFlags&WHDR_PREPARED) {
        waveOutReset(music.device);
        // Keep the storage alive on a busy driver. The next tick retries.
        if(waveOutUnprepareHeader(music.device,&music.buffer,sizeof(WAVEHDR))) return;
    }
    if(waveOutClose(music.device)) return;
    delete[] music.buffer.lpData;
    music={};
}

std::unique_ptr<char[]> readMusic(WAVEFORMATEX& fmt,DWORD& length) {
    wchar_t file[MAX_PATH]{};
    DWORD n=GetModuleFileNameW(nullptr,file,MAX_PATH);
    if(!n || n>=MAX_PATH || !PathRemoveFileSpecW(file) ||
       !PathAppendW(file,L"PartyExpanded-Haru.wav")) return {};
    struct WaveFile {
        HMMIO handle;
        ~WaveFile() {if(handle) mmioClose(handle,0);}
    } opened{mmioOpenW(file,nullptr,MMIO_READ|MMIO_DENYWRITE)};
    HMMIO in=opened.handle;
    if(!in) return {};
    MMCKINFO riff{},format{},samples{};
    riff.fccType=mmioFOURCC('W','A','V','E');
    format.ckid=mmioFOURCC('f','m','t',' ');
    samples.ckid=mmioFOURCC('d','a','t','a');
    constexpr LONG pcmSize=sizeof(PCMWAVEFORMAT);
    if(mmioDescend(in,&riff,nullptr,MMIO_FINDRIFF) ||
       mmioDescend(in,&format,&riff,MMIO_FINDCHUNK) || format.cksize<pcmSize ||
       mmioRead(in,reinterpret_cast<char*>(&fmt),pcmSize)!=pcmSize ||
       mmioAscend(in,&format,0) || mmioDescend(in,&samples,&riff,MMIO_FINDCHUNK)) return {};
    if(fmt.wFormatTag!=WAVE_FORMAT_PCM || fmt.nChannels<1 || fmt.nChannels>2 ||
       (fmt.wBitsPerSample!=8 && fmt.wBitsPerSample!=16) ||
       fmt.nSamplesPerSec<8000 || fmt.nSamplesPerSec>96000 ||
       fmt.nBlockAlign!=fmt.nChannels*fmt.wBitsPerSample/8 ||
       fmt.nAvgBytesPerSec!=fmt.nBlockAlign*fmt.nSamplesPerSec) return {};
    length=samples.cksize;
    if(!length || length%fmt.nBlockAlign || length>fmt.nAvgBytesPerSec*60) return {};
    std::unique_ptr<char[]> pcm(new(std::nothrow) char[length]);
    if(!pcm || mmioRead(in,pcm.get(),LONG(length))!=LONG(length)) return {};
    return pcm;
}

void playMusic(HWND game) {
    if(music.device) stopMusic();
    if(music.device) return;
    WAVEFORMATEX fmt{};
    DWORD length{};
    auto pcm=readMusic(fmt,length);
    if(!pcm) return;
    HWAVEOUT device{};
    if(waveOutOpen(&device,WAVE_MAPPER,&fmt,0,0,CALLBACK_NULL)) {
        log("Guest music output unavailable");
        return;
    }
    music.device=device;
    music.rate=fmt.nSamplesPerSec;
    music.buffer.lpData=pcm.release();
    music.buffer.dwBufferLength=length;
    if(waveOutPrepareHeader(device,&music.buffer,sizeof(WAVEHDR)) ||
       GetForegroundWindow()!=game || IsIconic(game) ||
       waveOutWrite(device,&music.buffer,sizeof(WAVEHDR))) {
        stopMusic();
        return;
    }
    log("Guest music started");
}

float songPosition(float fallback) {
    if(!music.device || !music.rate || (music.buffer.dwFlags&WHDR_DONE)) return fallback;
    MMTIME pos{};
    pos.wType=TIME_SAMPLES;
    if(waveOutGetPosition(music.device,&pos,sizeof pos)!=MMSYSERR_NOERROR ||
       pos.wType!=TIME_SAMPLES) return fallback;
    float elapsed=float(pos.u.sample)/music.rate;
    return std::abs(elapsed-fallback)<.35f ? elapsed : fallback;
}

struct Celebration {
    HWND game{},layer{};
    HDC dc{};
    HBITMAP surface{};
    HGDIOBJ previous{};
    Bitmap *frame{},*title{},*art{};
    ULONG_PTR token{};
    ULONGLONG start{},nextFrame{};
    SIZE size{};
    float scale{};
    bool soundChecked{};
};
Celebration egg;

void closeEgg() {
    stopMusic();
    if(egg.layer && IsWindow(egg.layer)) DestroyWindow(egg.layer);
    delete egg.frame;
    delete egg.title;
    delete egg.art;
    if(egg.previous) SelectObject(egg.dc,egg.previous);
    if(egg.surface) DeleteObject(egg.surface);
    if(egg.dc) DeleteDC(egg.dc);
    if(egg.token) GdiplusShutdown(egg.token);
    egg={};
}

// Unity may pause its frame loop on focus loss. The window timer still runs
// in its message pump and only exists for the life of this owned popup.
void CALLBACK checkFocus(HWND window,UINT,UINT_PTR,DWORD) {
    if(window==egg.layer && (egg.game!=GetForegroundWindow() || IsIconic(egg.game) ||
       GetTickCount64()-egg.start>=durationMs)) closeEgg();
}

bool loadGuest(Graphics& g,HMODULE self,HRSRC id) {
    auto bytes=static_cast<const BYTE*>(LockResource(LoadResource(self,id)));
    if(!bytes) return false;
    std::unique_ptr<IStream,void(*)(IStream*)> stream(SHCreateMemStream(bytes,SizeofResource(self,id)),
        [](IStream* s){s->Release();});
    if(!stream) return false;
    Bitmap source(stream.get());
    if(source.GetLastStatus()!=Ok || !source.GetWidth()) return false;
    sticker(g,source);
    return true;
}

// A local portrait can stay beside the music through public plugin updates.
bool localPortrait(Graphics& g) {
    wchar_t path[MAX_PATH]{};
    DWORD n=GetModuleFileNameW(nullptr,path,MAX_PATH);
    if(!n || n>=MAX_PATH || !PathRemoveFileSpecW(path) ||
       !PathAppendW(path,L"PartyExpanded-Haru.png") || !PathFileExistsW(path)) return false;
    Bitmap source(path);
    if(source.GetLastStatus()!=Ok || !source.GetWidth() || !source.GetHeight()) return false;
    sticker(g,source);
    return true;
}

bool loadArt(HMODULE self) {
    egg.art=new Bitmap(260,435,PixelFormat32bppPARGB);
    egg.title=new Bitmap(1480,560,PixelFormat32bppPARGB);
    if(!egg.art || !egg.title || egg.art->GetLastStatus()!=Ok || egg.title->GetLastStatus()!=Ok) return false;
    Graphics a(egg.art),b(egg.title);
    a.Clear(Ink(0,0,0,0));
    b.Clear(Ink(0,0,0,0));
    HRSRC id=FindResourceW(self,MAKEINTRESOURCEW(721),MAKEINTRESOURCEW(10));
    const bool portrait=localPortrait(a) || (id && loadGuest(a,self,id));
    if(!portrait) trophy(a);
    b.SetSmoothingMode(SmoothingModeAntiAlias);
    b.ScaleTransform(2,2);
    ribbon(b,portrait);
    return a.GetLastStatus()==Ok && b.GetLastStatus()==Ok;
}

// Keep this an owned, input-transparent window. It never takes focus, captures
// input, changes the game's display mode or promotes itself to always-on-top.
bool startEgg(HWND game) {
    HMODULE self{};
    if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           reinterpret_cast<LPCWSTR>(&egg),&self)) return false;
    RECT rect{};
    if(!GetClientRect(game,&rect) || rect.right<200 || rect.bottom<150) return false;
    GdiplusStartupInput input;
    if(GdiplusStartup(&egg.token,&input,nullptr)!=Ok || !loadArt(self)) return false;
    egg.game=game;
    egg.scale=std::min({.72f*rect.right/width,.74f*rect.bottom/height,1.65f});
    egg.size={LONG(width*egg.scale),LONG(height*egg.scale)};
    BITMAPINFO info{};
    auto& h=info.bmiHeader;
    h.biSize=sizeof h;
    h.biWidth=egg.size.cx;
    h.biHeight=-egg.size.cy;
    h.biPlanes=1;
    h.biBitCount=32;
    void* buffer{};
    egg.dc=CreateCompatibleDC(nullptr);
    if(!egg.dc) return false;
    egg.surface=CreateDIBSection(egg.dc,&info,DIB_RGB_COLORS,&buffer,nullptr,0);
    if(!egg.surface || !buffer) return false;
    egg.previous=SelectObject(egg.dc,egg.surface);
    egg.frame=new Bitmap(egg.size.cx,egg.size.cy,4*egg.size.cx,PixelFormat32bppPARGB,static_cast<BYTE*>(buffer));
    if(!egg.previous || !egg.frame || egg.frame->GetLastStatus()!=Ok) return false;
    egg.layer=CreateWindowExW(WS_EX_LAYERED|WS_EX_TRANSPARENT|WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW,L"STATIC",
        L"",WS_POPUP,0,0,egg.size.cx,egg.size.cy,game,nullptr,self,nullptr);
    if(!egg.layer) return false;
    egg.start=GetTickCount64();
    SetTimer(egg.layer,1,80,checkFocus);
    return true;
}
} // namespace

void showCelebration() {
    HWND game=GetForegroundWindow();
    DWORD pid=0;
    if(!game || !GetWindowThreadProcessId(game,&pid) || pid!=GetCurrentProcessId() || IsIconic(game)) return;
    if(egg.layer) closeEgg();
    if(!startEgg(game)) {
        closeEgg();
        log("Unable to display guest celebration");
        return;
    }
    log("Guest celebration started");
}

void tickCelebration() {
    if(!egg.layer) {if(music.device) stopMusic();return;}
    auto now=GetTickCount64();
    float t=float(now-egg.start)*.001f;
    if(t>=duration || egg.game!=GetForegroundWindow() || IsIconic(egg.game) || !IsWindow(egg.layer)) {
        closeEgg();
        return;
    }
    if(now<egg.nextFrame) return;
    egg.nextFrame=now+25;
    RECT rect{};
    if(!GetClientRect(egg.game,&rect) || rect.right<egg.size.cx || rect.bottom<egg.size.cy) {
        closeEgg();
        return;
    }
    float align=.5f+.5f*corner(t);
    POINT dest{LONG((rect.right-egg.size.cx)*align),LONG((rect.bottom-egg.size.cy)*align)},src{};
    if(!ClientToScreen(egg.game,&dest)) {closeEgg();return;}
    {
        Graphics g(egg.frame);
        g.Clear(Ink(0,0,0,0));
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.ScaleTransform(egg.scale,egg.scale);
        paint(g,t,*egg.title,*egg.art,songPosition(t));
    }
    const float alpha=std::min(unit(t/.18f),unit((duration-t)/.41f));
    BLENDFUNCTION blend{AC_SRC_OVER,0,BYTE(255*alpha),AC_SRC_ALPHA};
    if(!UpdateLayeredWindow(egg.layer,nullptr,&dest,&egg.size,egg.dc,&src,0,&blend,ULW_ALPHA)) {
        log("Could not display guest window (%lu)",GetLastError());
        closeEgg();
        return;
    }
    if(!IsWindowVisible(egg.layer)) ShowWindow(egg.layer,SW_SHOWNOACTIVATE);
    if(!egg.soundChecked && t>=.04f && IsWindowVisible(egg.layer) &&
       GetForegroundWindow()==egg.game && !IsIconic(egg.game)) {
        egg.soundChecked=true;
        playMusic(egg.game);
        if(music.device) egg.start=GetTickCount64()-40;
    }
}
} // namespace vp
