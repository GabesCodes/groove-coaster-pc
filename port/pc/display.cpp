/**
 * @file
 * The larger and the smoother picture, see `display.hpp`.
 */
#include "../../decomp/src/tune.h"
#include "display.hpp"
#include "copy.hpp"
#include "flip.hpp"
#include "handover.hpp"
#include "hd.hpp"
#include "link.hpp"
#include "live.hpp"
#include "menus.hpp"
#include "pace.hpp"
#include "room.hpp"
#include "song.hpp"
#include "store.hpp"
#include "tape.hpp"
#include "wide.hpp"
#include <dwmapi.h>
#include <utility>
#undef timeGetTime
#undef GetTickCount
using Microsoft::WRL::ComPtr;

namespace pc {
namespace {
constexpr int kWidth=720,          ///< Width of the game's picture.
    kHeight=1280;                  ///< Its height.
ComPtr<IDirect3DSurface9> large,   ///< The larger picture. Has `scale` pixels more on each side, for lines.
    deep;                          ///< Its depth buffer.
int largeScale=0;                  ///< How many times larger it is. 0 without one.
ComPtr<IDirect3DSwapChain9> chain; ///< The window's picture in its own size. Empty if there cannot be one.
ComPtr<IDirect3DStateBlock9> states; ///< What the game has set, during show().
SIZE chainSize{};                  ///< Its size.
bool noChain=false,                ///< Making it has failed, so the game's own back buffer has to do.
    broken=false,                  ///< Something has failed. The game's own picture is shown from now on.
    paced=false,                   ///< See keepsTime().
    shown=false,                   ///< #large has a picture.
    lost=false;                    ///< The device was lost in show(). The next frame goes the usual way, which notices it.
int refused=0,                     ///< Pictures in a row that could not be shown.
    mostScale=3,                   ///< Larger pictures were too slow for this graphics card.
    slowFrames=0,                  ///< Frames of the game that took too long, of the last #kWatch.
    watched=0;                     ///< Frames of these so far.
bool tooSmooth=false;              ///< Smooth motion was too slow, even with the smallest picture.
constexpr int kWatch=240;          ///< Frames after which the speed is judged.
long long lastFrame=0,             ///< When the last frame of the game came here.
    lastShow=0;                    ///< When the last picture was shown.
RECT place{};                      ///< The picture's place in the window.
long long lastSeen=0,              ///< Moment for which the last picture was made, in ticks of the clock.
    rate=0;                        ///< Ticks in a second.
double cost=0,                     ///< Ticks that a picture takes to draw, about.
    busy=3;                        ///< Milliseconds that a frame of the game takes, about.
double spare=1.5;                  ///< Milliseconds that a picture is finished before the monitor takes it.
bool expected=true;                ///< See expectShot().
int pictures=0,                    ///< Pictures shown between frames.
    frames=0,                      ///< Frames of the game meanwhile.
    late=0;                        ///< Pictures of the monitor for which none was ready.
/** The clock. */
long long clock(){LARGE_INTEGER t;QueryPerformanceCounter(&t);return t.QuadPart;}
/** Gives up and says why. */
bool fail(const char* what,HRESULT why=0){
    flow::note("The larger or smoother picture does not work, so the usual one is shown: %s %08x",what,unsigned(why));
    broken=true;
    record(false);
    return false;
}
/** Whether anything here is switched on. */
bool wanted(){
    return !broken&&realDevice()&&!flow::noPicture&&(std::min(pictureScale(),mostScale)>1||(smoothMotion()&&!tooSmooth)||wideNow()||menusNow());
}
/** How many times larger it is drawn: as the player wants it, or less if that is too slow. */
int scaleNow(){return std::min(pictureScale(),mostScale);}
/**
 * Takes the game's own speed as the measure: if many of its frames come late, there are fewer pixels from now on, and at
 * last no more pictures than 60 a second. Loading is not counted.
 */
void watchSpeed(){
    const auto now=clock();
    const double ms=double(now-lastFrame)*1000/double(rate);
    lastFrame=now;
    if(!paced||ms>100)return;
    // Behind other windows the game gets less of the computer. That says nothing about the graphics card.
    if(GetForegroundWindow()!=flow::window&&!setting("pace.hertz",0)){watched=slowFrames=0;return;}
    // In a match only the running song counts, and not its first ten seconds, in which the copies of the friends' games catch up.
    // Friends must not lose their picture for that.
    const bool match=matchOn();
    if(match&&(!songRuns()||Tune()->frame<600)){watched=slowFrames=0;return;}
    slowFrames+=ms>1000./60*1.35;
    // Beside a friend nobody can wait so long, and less of it can be felt.
    if(++watched<(match?std::min(kWatch,150):kWatch))return;
    const bool slow=slowFrames>watched/(match?6:4),bad=slowFrames>watched/4;
    watched=slowFrames=0;
    static int again=0;            // how many times one after the other it was bad
    again=bad?again+1:0;
    if(!slow)return;
    if(scaleNow()>1)mostScale=scaleNow()-1;
    else if(smoothMotion()&&!tooSmooth)tooSmooth=true;
    else{if(again>2&&simplerFriends())again=0;return;} // the last thing to go is a friend's picture
    flow::note("The graphics card is too slow for this picture: now %d times the size, %s",scaleNow(),tooSmooth?"60 a second":"smooth if wanted");
    dropDisplay();
}
/** Makes the larger picture in the size that is wanted. */
bool makeLarge(){
    const int s=scaleNow();
    if(large&&largeScale==s)return true;
    large.Reset();deep.Reset();shown=false;
    const UINT w=UINT(kWidth*s+(s>1?s:0)),h=UINT(kHeight*s+(s>1?s:0));
    auto* d=realDevice();
    HRESULT made=d->CreateRenderTarget(w,h,D3DFMT_X8R8G8B8,D3DMULTISAMPLE_NONE,0,FALSE,&large,nullptr);
    if(SUCCEEDED(made))made=d->CreateDepthStencilSurface(w,h,D3DFMT_D24S8,D3DMULTISAMPLE_NONE,0,TRUE,&deep,nullptr);
    if(FAILED(made))return fail("no room for it",made);
    largeScale=s;
    return true;
}
/** Makes the window's picture in the size of its place. Without it the larger picture goes through the game's one. */
void makeChain(SIZE size){
    if(noChain||(chain&&chainSize.cx==size.cx&&chainSize.cy==size.cy))return;
    chain.Reset();
    D3DPRESENT_PARAMETERS p{};
    p.BackBufferWidth=UINT(size.cx);p.BackBufferHeight=UINT(size.cy);
    p.BackBufferFormat=D3DFMT_X8R8G8B8;p.BackBufferCount=1;p.SwapEffect=D3DSWAPEFFECT_COPY;
    p.hDeviceWindow=flow::window;p.Windowed=TRUE;p.PresentationInterval=D3DPRESENT_INTERVAL_IMMEDIATE;
    const HRESULT made=realDevice()->CreateAdditionalSwapChain(&p,&chain);
    if(FAILED(made)){chain.Reset();noChain=true;flow::note("The window gets no picture in its own size: %08x",unsigned(made));}
    chainSize=size;
}
/** The part of the larger picture that is shown. What the game draws up to the edge ends a little before that. */
RECT whole(){const LONG s=largeScale;return {0,0,kWidth*s-(s-1),kHeight*s-(s-1)};}
/** For tests with `pace.hertz`: waits until the graphics card has finished the picture, and counts it as shown. */
void finishForTest(long long begun){
    static ComPtr<IDirect3DQuery9> query;
    if(!query&&FAILED(realDevice()->CreateQuery(D3DQUERYTYPE_EVENT,&query)))return;
    query->Issue(D3DISSUE_END);
    while(query->GetData(nullptr,0,D3DGETDATA_FLUSH)==S_FALSE)YieldProcessor();
    lastShow=clock();
    const double took=double(lastShow-begun);
    cost=cost?cost*.9+took*.1:took;
    pacePicture();
}
/**
 * Draws the last frame and shows it.
 * @param part  How far to move it on, see play().
 */
bool show(float part){
    auto* d=realDevice();
    if(!hasTape()||!makeLarge())return false;
    const auto begun=clock();
    // The game finds its device as it left it.
    ComPtr<IDirect3DSurface9> target,depth,back;
    HRESULT h=states?states->Capture():d->CreateStateBlock(D3DSBT_ALL,&states);
    if(FAILED(h))return fail("states",h);
    d->GetRenderTarget(0,&target);
    d->GetDepthStencilSurface(&depth);
    d->BeginScene();
    const bool good=play(large.Get(),deep.Get(),largeScale,part);
    d->EndScene();
    const auto restore=[&]{d->SetRenderTarget(0,target.Get());d->SetDepthStencilSurface(depth.Get());states->Apply();};
    if(!good){restore();return fail("drawing");}
    shown=true;
    auto* picture=large.Get();
    RECT from=whole(),to=place;
    const bool whole_=wideNow();
    if(whole_||menusNow())if(auto* wide=composeWide(picture,from,part)){ // the picture for the whole window, or for the game's place in it
        D3DSURFACE_DESC size{};
        wide->GetDesc(&size);
        picture=wide;
        from={0,0,LONG(size.Width),LONG(size.Height)};
        if(whole_)to=from;
    }
    restore();
    // For tests: the game's own picture stays as it is, or the window has another size than the picture for it.
    if(setting("picture.compare",0)||(picture!=large.Get()&&setting("wide.width",0))){
        if(paced&&setting("pace.hertz",0))finishForTest(begun);
        return true;
    }
    if(!flipRuns())makeChain({to.right-to.left,to.bottom-to.top});
    if(flipShow(picture,from,to))h=S_OK;
    else if(chain&&SUCCEEDED(chain->GetBackBuffer(0,D3DBACKBUFFER_TYPE_MONO,&back))){
        h=d->StretchRect(picture,&from,back.Get(),nullptr,D3DTEXF_LINEAR);
        if(SUCCEEDED(h))h=chain->Present(nullptr,&to,nullptr,nullptr,0);
    }else{
        d->GetBackBuffer(0,0,D3DBACKBUFFER_TYPE_MONO,&back);
        const bool same=from.right-from.left==kWidth&&from.bottom-from.top==kHeight;
        h=d->StretchRect(picture,&from,back.Get(),nullptr,same?D3DTEXF_POINT:D3DTEXF_LINEAR);
        if(SUCCEEDED(h))h=d->Present(nullptr,&to,nullptr,nullptr);
    }
    // The window may have got another size at this very moment. That is over with the next picture.
    if(FAILED(h)&&h!=D3DERR_DEVICELOST){
        chain.Reset();
        if(++refused>=10)return fail("showing",h);
    }else refused=0;
    lost=h==D3DERR_DEVICELOST;
    lastShow=clock();
    if(paced)pacePicture();
    const double took=double(clock()-begun);
    cost=cost?cost*.9+took*.1:took;
    return !lost;
}
/** How often the monitor with the window shows a picture in a second, as exactly as Windows knows it. 0 if unknown. */
double hertzOf(HMONITOR screen){
    MONITORINFOEXW info{};
    info.cbSize=sizeof info;
    if(!GetMonitorInfoW(screen,&info))return 0;
    UINT32 paths=0,modes=0;
    if(GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS,&paths,&modes)==ERROR_SUCCESS){
        std::vector<DISPLAYCONFIG_PATH_INFO> path(paths);
        std::vector<DISPLAYCONFIG_MODE_INFO> mode(modes);
        if(QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS,&paths,path.data(),&modes,mode.data(),nullptr)==ERROR_SUCCESS)for(UINT32 i=0;i<paths;++i){
            DISPLAYCONFIG_SOURCE_DEVICE_NAME name{};
            name.header={DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME,sizeof name,path[i].sourceInfo.adapterId,path[i].sourceInfo.id};
            const auto& r=path[i].targetInfo.refreshRate;
            if(DisplayConfigGetDeviceInfo(&name.header)==ERROR_SUCCESS&&!wcscmp(name.viewGdiDeviceName,info.szDevice)&&r.Denominator&&r.Numerator)return double(r.Numerator)/r.Denominator;
        }
    }
    DEVMODEW m{};
    m.dmSize=sizeof m;
    return EnumDisplaySettingsW(info.szDevice,ENUM_CURRENT_SETTINGS,&m)&&m.dmDisplayFrequency>1?m.dmDisplayFrequency:0;
}
/** The same for the monitor that has the window now. Asks again when the window is on another one, and now and then outside of songs. */
double hertzNow(){
    static HMONITOR known=nullptr;
    static double hertz=0;
    static ULONGLONG asked=0;
    const HMONITOR screen=MonitorFromWindow(flow::window,MONITOR_DEFAULTTONEAREST);
    const auto now=GetTickCount64();
    if(screen!=known||(now-asked>3000&&!flow::hasTask("CGameMainTask"))){known=screen;asked=now;hertz=hertzOf(screen);}
    return hertz;
}
/** When the monitor shows its next picture after a moment, and how far they are apart. In ticks. False if unknown. */
bool monitor(long long after,long long& next,double& apart){
    if(const int hertz=setting("pace.hertz",0)){                       // for tests: a monitor that is not there
        apart=double(rate)/hertz;
        next=(long long)(std::ceil(double(after)/apart)*apart);
        return true;
    }
    DWM_TIMING_INFO t{};
    t.cbSize=sizeof t;
    if(FAILED(DwmGetCompositionTimingInfo(nullptr,&t))||!t.qpcRefreshPeriod)return false;
    apart=double(t.qpcRefreshPeriod);
    // Windows tells this about the main monitor. On another one only its own rate counts. When it shows its pictures, flipSeen() may know.
    if(const double hertz=hertzNow();hertz>20&&std::abs(double(rate)/apart/hertz-1)>.01)apart=double(rate)/hertz;
    const double steps=std::ceil(double(after-(long long)t.qpcVBlank)/apart);
    next=(long long)t.qpcVBlank+(long long)(steps*apart);
    // Past the compositor only DXGI knows when the monitor takes its pictures.
    if(const auto seen=flipSeen();seen&&std::abs(after-seen)<rate)next=seen+(long long)(std::ceil(double(after-seen)/apart)*apart);
    return true;
}
}
IDirect3DDevice9* openDisplay(IDirect3DDevice9* real){
    LARGE_INTEGER f;
    QueryPerformanceFrequency(&f);
    rate=f.QuadPart;
    return recordOn(real);
}
void dropDisplay(){states.Reset();large.Reset();deep.Reset();chain.Reset();largeScale=0;shown=false;dropTape();dropFlip();dropWide();dropHd();dropLink();if(hiddenCopy()&&!living())closeHandOver();}
void driverGone(){flow::fail("The driver of the graphics card was restarted. Finished songs are saved. Start the game again.");}
void expectShot(bool yes){expected=yes;}
int pictureScale(){return std::clamp(setting("picture.scale",1),1,3);}
bool smoothMotion(){return setting("picture.smooth",0)!=0;}
int monitorRate(){
    long long next=0;
    double apart=0;
    if(rate&&monitor(clock(),next,apart)&&apart>0)return int(std::lround(double(rate)/apart));
    return int(std::lround(hertzNow()));
}
void tryAgain(){broken=tooSmooth=false;mostScale=3;watched=slowFrames=0;}
void keepsTime(bool yes){paced=yes;}
/** The same as displayFrame(), for the larger and the smoother picture. */
static bool betterFrame(const RECT& to){
    if(flow::hasTask("CGameMainTask")||flow::hasTask("CDemoPlayTask"))hdRest();
    const bool on=wanted();
    record(on);
    watchSpeed();
    if(!on){if(large)dropDisplay();return false;}
    if(std::exchange(lost,false)||to.right<=to.left||to.bottom<=to.top){skipFrame();return false;}
    place=to;
    endTape();
    menusDone();
    ++frames;
    if(!hasTape())return false;        // it was only switched on during this frame
    const int always=setting("wide.always",0);                         // for tests: from this frame on
    if(setting("wide.width",0)&&!expected&&!(always&&frames>=always))return true; // the software renderer needs long for a large one
    long long next=0;
    double apart=0;
    if(paced&&smoothMotion()&&!tooSmooth&&monitor(clock(),next,apart))return true; // fillTime() shows it
    // For tests a fixed part of the way, in percent.
    return show(float(setting("picture.phase",0))/100);
}
void skipFrame(){forgetTape();menusForget();}
/** In a hidden copy: hands over the frame, see `handover.hpp`. */
static void copyFrame(){
    auto* d=realDevice();
    ComPtr<IDirect3DSurface9> back;
    if(scaleNow()<2){
        if(SUCCEEDED(d->GetBackBuffer(0,0,D3DBACKBUFFER_TYPE_MONO,&back)))handOver(back.Get(),{0,0,kWidth,kHeight});
        return;
    }
    record(true);
    endTape();
    menusDone();
    if(!hasTape()||!makeLarge())return;
    ComPtr<IDirect3DSurface9> target,depth;
    if(FAILED(states?states->Capture():d->CreateStateBlock(D3DSBT_ALL,&states)))return;
    d->GetRenderTarget(0,&target);
    d->GetDepthStencilSurface(&depth);
    d->BeginScene();
    const bool good=play(large.Get(),deep.Get(),largeScale,0);
    d->EndScene();
    d->SetRenderTarget(0,target.Get());d->SetDepthStencilSurface(depth.Get());states->Apply();
    if(good)handOver(large.Get(),whole());
}
bool displayFrame(const RECT& to){
    if(living()){givePicture();return true;}
    if(hiddenCopy()){copyFrame();return true;}
    if(betterFrame(to))return true;
    if(!flipRuns()||to.right<=to.left||to.bottom<=to.top)return false;
    ComPtr<IDirect3DSurface9> back;
    const RECT all{0,0,kWidth,kHeight};
    return SUCCEEDED(realDevice()->GetBackBuffer(0,0,D3DBACKBUFFER_TYPE_MONO,&back))&&flipShow(back.Get(),all,to);
}
/**
 * Plans the next picture between two frames of the game. All times in milliseconds of one clock.
 * @param now     The time.
 * @param last    Moment for which the last picture was made.
 * @param due     When the game's next frame begins.
 * @param cost    What a picture takes to draw.
 * @param busy    How long the game's frame takes: nothing can be shown meanwhile.
 * @param beat    Any moment at which the monitor shows a picture.
 * @param apart   Time between two of these.
 * @param[out] seen  The moment at which the next picture will be seen.
 * @return When to begin to draw it. Below 0 when it can wait until after the game's frame.
 */
static double planPicture(double now,double last,double due,double cost,double busy,double beat,double apart,double& seen){
    const double earliest=std::max(now+cost,last+apart*.5);
    seen=beat+std::ceil((earliest-beat)/apart)*apart;
    const double start=seen-cost-spare;
    // The game's own frame has to begin in time. A picture that is wanted during it is made just before.
    if(start>=due+busy)return -1;
    return std::max(now,std::min(start,due-cost-.5));
}
void fillTime(long long from,long long due){
    if(!paced||!smoothMotion()||tooSmooth||!wanted()||!hasTape()||lost||IsIconic(flow::window))return;
    const double tick=1000./double(rate);
    const auto ms=[&](long long t){return double(t-from)*tick;};       // counted from this frame
    const double took=std::clamp(ms(clock()),0.,12.);
    busy=busy*.95+took*.05;
    if(clock()-lastShow>rate/25&&!show(0))return;                      // whatever the time is, something has to be seen
    for(;;){
        long long next=0;
        double apart=0,seen=0;
        if(!monitor(clock(),next,apart))return;
        // DXGI wants a picture earlier than the compositor. Measured at 144 Hz: with 4.5 ms one of 200 comes too late, with
        // 3.5 it is one of 50, with 2 every fourth.
        spare=flipRuns()?std::min(4.5,apart*tick*.65):1.5;
        const double at=planPicture(ms(clock()),ms(lastSeen),ms(due),cost*tick,busy,ms(next),apart*tick,seen);
        if(at<0)return;
        for(double left;(left=at-ms(clock()))>0;)Sleep(left>2?DWORD(left-1.5):0);
        if(lastSeen&&seen-ms(lastSeen)>apart*tick*1.5&&seen-ms(lastSeen)<300)++late;
        flipAim(from+(long long)(seen/tick),apart);
        if(!show(std::clamp(float(seen/ms(due)),0.f,1.8f)))return;
        lastSeen=from+(long long)(seen/tick);
        ++pictures;
    }
}
void testPace(double hertz){
    // A monitor and a game that share no clock. The game's frame takes 2 to 4 ms, a picture about 1.5 ms.
    srand(471);
    const double apart=1000/hertz,frame=1000./60;
    double now=0,last=-100,shown_=0,missed=0,twice=0,worst=0,delayed=0,guess=3;
    const double beat=3.7;
    for(int n=0;n<6000;++n){
        const double from=n*frame,due=from+frame;
        now=std::max(now,from);
        if(now-from>.3)++delayed;
        now+=2+rand()%200/100.;
        guess=guess*.95+(now-from)*.05;
        for(;;){
            double seen=0;
            const double cost_=1.5,at=planPicture(now,last,due,cost_,guess,beat,apart,seen);
            if(at<0)break;
            now=at+1.2+rand()%60/100.;
            if(now>seen)++missed;                                      // too late for this one
            const double gap=(seen-last)/apart;
            if(n>2){missed+=std::max(0.,std::round(gap)-1);twice+=std::round(gap)<1;}
            // Where the game is supposed to be, against the moment when it is seen: how much it is out of step.
            worst=std::max(worst,std::abs(seen-from-std::clamp((seen-from)/frame,0.,1.8)*frame));
            last=seen;++shown_;
        }
    }
    flow::note("Pace at %.2f Hz: %.0f pictures in 100 s, %.0f missed, %.0f twice, the game's frame late %.0f times of 6000, out of step by %.3f ms at most",
               hertz,shown_,missed,twice,delayed,worst);
}
bool copyDisplay(ComPtr<IDirect3DTexture9>& picture,float& right,float& bottom){
    if(!shown||!wanted())return false;
    auto* d=realDevice();
    D3DSURFACE_DESC size{};
    large->GetDesc(&size);
    ComPtr<IDirect3DSurface9> copy;
    D3DLOCKED_RECT from{},to{};
    D3DPOOL pool=D3DPOOL_MANAGED;
    DWORD usage=0;
    flipMemory(pool,usage,true);
    picture.Reset();
    if(FAILED(d->CreateOffscreenPlainSurface(size.Width,size.Height,size.Format,D3DPOOL_SYSTEMMEM,&copy,nullptr))||
       FAILED(d->GetRenderTargetData(large.Get(),copy.Get()))||
       FAILED(d->CreateTexture(size.Width,size.Height,1,usage,size.Format,pool,&picture,nullptr))||
       FAILED(copy->LockRect(&from,nullptr,D3DLOCK_READONLY)))return false;
    if(FAILED(picture->LockRect(0,&to,nullptr,0))){copy->UnlockRect();return false;}
    for(UINT y=0;y<size.Height;++y)
        memcpy(static_cast<char*>(to.pBits)+y*to.Pitch,static_cast<const char*>(from.pBits)+y*from.Pitch,size_t(size.Width)*4);
    picture->UnlockRect(0);
    copy->UnlockRect();
    right=float(kWidth*largeScale)/float(size.Width);
    bottom=float(kHeight*largeScale)/float(size.Height);
    return true;
}
bool captureShown(const char* file){
    if(shown&&wanted())return captureUsual(large.Get(),whole(),file);
    ComPtr<IDirect3DSurface9> back;
    return SUCCEEDED(realDevice()->GetBackBuffer(0,0,D3DBACKBUFFER_TYPE_MONO,&back))&&captureUsual(back.Get(),{0,0,kWidth,kHeight},file);
}
bool captureDisplay(const char* file){
    if(!shown||!wanted())return false;
    auto* d=realDevice();
    D3DSURFACE_DESC size{};
    large->GetDesc(&size);
    ComPtr<IDirect3DSurface9> copy;
    D3DLOCKED_RECT from{};
    if(FAILED(d->CreateOffscreenPlainSurface(size.Width,size.Height,size.Format,D3DPOOL_SYSTEMMEM,&copy,nullptr))||
       FAILED(d->GetRenderTargetData(large.Get(),copy.Get()))||FAILED(copy->LockRect(&from,nullptr,D3DLOCK_READONLY)))return false;
    const int w=kWidth*largeScale,h=kHeight*largeScale;
    BITMAPFILEHEADER head{0x4d42,DWORD(sizeof head+sizeof(BITMAPINFOHEADER)+w*h*4),0,0,sizeof head+sizeof(BITMAPINFOHEADER)};
    BITMAPINFOHEADER info{sizeof info,w,-h,1,32,BI_RGB};
    FILE* out=fopen(file,"wb");
    if(out){
        fwrite(&head,sizeof head,1,out);fwrite(&info,sizeof info,1,out);
        for(int y=0;y<h;++y)fwrite(static_cast<char*>(from.pBits)+y*from.Pitch,size_t(w)*4,1,out);
        fclose(out);
    }
    copy->UnlockRect();
    return out!=nullptr;
}
void displayTotals(){
    wideTotals();
    linkTotals();
    if(hiddenCopy()&&!living())handOverTotals();
    if(!frames)return;
    const auto r=tapeReport();
    flow::note("Pictures: %d times the size, %s, monitor %d Hz; %d frames, %d pictures, %d missed, %.1f ms each; last frame %d calls, %d of %d things move; found in %.2f ms, %.2f at most",
               scaleNow(),smoothMotion()&&!tooSmooth?"smooth":"60 a second",monitorRate(),frames,pictures,late,cost*1000/double(rate),r.calls,r.moving,r.things,r.usual,r.longest);
}
}
