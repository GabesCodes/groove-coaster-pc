/**
 * @file
 * The live picture of the editor, see `live.hpp`.
 */
#include "../flow/flow.hpp"
/** Opens the private fields of the running song to this file, which passes over its pages. */
#define private public
#include "../../decomp/src/tune.h"
#undef private
#include "../../decomp/src/common2d.h"
#include "../../decomp/src/gametask.h"
#include "../../decomp/src/input.h"
#include "../../decomp/src/session.h"
#include "../custom/live.hpp"
#include "copy.hpp"
#include "hold.hpp"
#include "jump.hpp"
#include "live.hpp"
#include "ownsongs.hpp"
#include <algorithm>
#include <cstring>
#include <d3d9.h>
#include <wrl/client.h>

IDirect3DDevice9* GetDevice();
namespace pc {
namespace {
custom::Live* live=nullptr;            ///< The shared memory.
HANDLE host=nullptr;                   ///< The editor, to notice its end.
bool on=false,                         ///< See living().
    playing=false;                     ///< The song's screen is open.
LONG reading=0;                        ///< Number of the chart that is being read, or was read.
int shown=0;                           ///< Frame that is seen, 0 for none.
/** Tells the editor something. */
void tell(custom::LiveState s){InterlockedExchange(&live->state,s);}
bool tries=false,                       ///< See trying().
    done=false;                        ///< See tryOver().
int wantedLevel=2,                     ///< Difficulty of the test play.
    wantedMs=0;                        ///< Where it begins.
/** Opens the song's screen, as `copy.cpp` does it. */
bool begin(int level){
    int song=-1;
    for(int id=0;id<=Avatars()->lastSong&&song<0;++id)if(isOwn(id))song=id;
    if(song<0){flow::note("There is no song to show");if(live)tell(custom::LIVE_FAILED);return false;}
    auto* o=Options();
    o->players=1;o->localPlayer=0;o->controllers=0;
    o->stageId=song;o->difficulty=std::clamp(level,0,3);
    o->itemMode=0;
    // No hints for somebody who plays for the first time.
    CurrentSession()->extra.plays=100;
    for(auto& n:CurrentSession()->extra.hits)n=100;
    Common2D()->HideFoot();Common2D()->HideHead();
    TaskPlace(600,610,"CGameMainTask").Start(new CGameMainTask);
    Inputs()->GuardOff();
    playing=true;
    return true;
}
}
bool living(){return on;}
void beTry(const std::wstring& what){tries=true;(void)swscanf_s(what.c_str(),L"%d:%d",&wantedLevel,&wantedMs);}
bool trying(){return tries;}
bool tryOver(){return done;}
CopyTurn tryTurn(){
    if(!playing&&!done&&!begin(wantedLevel))done=true;
    return COPY_FRAME;
}
void tryFrame(){
    auto* t=Tune();
    static bool was=false;
    const bool there=flow::hasTask("CGameMainTask");
    if(was&&!there)done=true;
    was=there;
    if(!there)return;
    if(t->step_==STEP_INTRO||t->step_==STEP_READY){t->step_=STEP_COUNT;t->loadTime=0;}
    if(t->step_!=STEP_PLAY)return;
    if(Common2D()->netIn->IsShown()){Common2D()->netIn->Hide();Common2D()->netOut->Hide();}
    static bool moved=false;
    if(!moved&&t->frame>=1){
        moved=true;
        if(wantedMs>500){showSongAt(std::clamp(frameOf(float(wantedMs)),1,lastFrame()),true);startMusic();}
        flow::note("Test play of difficulty %d from frame %d",Options()->difficulty,t->frame);
    }
    if(t->endFrame>=0&&t->frame>t->endFrame+150)done=true;              // the result belongs to a card, and there is none
}
bool openLive(const std::wstring& name){
    on=true;
    const HANDLE map=OpenFileMappingW(FILE_MAP_ALL_ACCESS,FALSE,name.c_str());
    if(map)live=static_cast<custom::Live*>(MapViewOfFile(map,FILE_MAP_ALL_ACCESS,0,0,sizeof(custom::Live)));
    if(live&&(live->mark!=custom::kLiveMark||live->size!=LONG(sizeof(custom::Live))))live=nullptr;
    if(!live)return false;
    // The name ends with the number of the editor's process.
    if(const auto at=name.find_last_of(L'-');at!=name.npos)host=OpenProcess(SYNCHRONIZE,FALSE,DWORD(_wtoi(name.c_str()+at+1)));
    return true;
}
bool liveOver(){
    if(live&&!live->stop&&!(host&&WaitForSingleObject(host,0)==WAIT_OBJECT_0))return false;
    // It has nothing to save. Closing Direct3D can take forever while other programs are busy with it, so this is left to Windows.
    flow::note("The editor does not need the picture any more");
    TerminateProcess(GetCurrentProcess(),0);
    return true;
}
CopyTurn liveTurn(){
    static bool started=false;
    if(!started){started=true;runFrames(true);}
    auto* t=Tune();
    if(!playing){
        if(!live->wanted){Sleep(5);return COPY_WAIT;}
        reading=live->wanted;
        if(!begin(int(live->level))){Sleep(50);return COPY_WAIT;}
        return COPY_BLIND;
    }
    if(!flow::hasTask("CGameMainTask")){playing=false;return COPY_BLIND;}
    if(t->step_!=STEP_PLAY){Sleep(1);return COPY_BLIND;}                // files are being read
    if(live->wanted!=reading){                                         // another chart: as when a song begins again
        reading=live->wanted;
        shown=0;
        tell(custom::LIVE_STARTS);
        Options()->difficulty=std::clamp(int(live->level),0,3);
        t->Free();
        t->Start();
        return COPY_BLIND;
    }
    InterlockedExchange(&live->last,lastFrame());
    const int want=std::clamp(int(live->frame),1,lastFrame());
    const bool plays=live->plays!=0;
    static bool played=false;
    static ULONGLONG still=0;
    if(want==shown&&plays==played){
        if(!still)still=GetTickCount64();
        Sleep(GetTickCount64()-still>1000?8:1);
        return COPY_WAIT;
    }
    still=0;
    if(shown&&plays&&want>shown&&want-shown<=4){                        // it goes on
        playsItself(true);
        for(;shown<want;++shown)stepSong();
    }else{
        showSongAt(want,plays);
        playsItself(plays);
        shown=want;
    }
    played=plays;
    drawSongAgain();
    return COPY_SHOWN;
}
void liveInput(){
    auto* t=Tune();
    flow::pressForTest(0);
    if(!flow::hasTask("CGameMainTask"))return;
    if(t->step_==STEP_SOUND)t->step_=STEP_SOUND_WAIT;                  // without music
    if(t->step_==STEP_INTRO||t->step_==STEP_READY){t->step_=STEP_COUNT;t->loadTime=0;}
    if(t->step_==STEP_PLAY&&Common2D()->netIn->IsShown()){Common2D()->netIn->Hide();Common2D()->netOut->Hide();}
}
void givePicture(){
    if(!live)return;
    using Microsoft::WRL::ComPtr;
    static ComPtr<IDirect3DSurface9> copy;
    ComPtr<IDirect3DSurface9> back;
    auto* device=GetDevice();
    D3DSURFACE_DESC d{};
    if(FAILED(device->GetBackBuffer(0,0,D3DBACKBUFFER_TYPE_MONO,&back))||FAILED(back->GetDesc(&d))||d.Width!=UINT(custom::kLiveWide)||d.Height!=UINT(custom::kLiveHigh))return;
    if(!copy&&FAILED(device->CreateOffscreenPlainSurface(d.Width,d.Height,d.Format,D3DPOOL_SYSTEMMEM,&copy,nullptr)))return;
    if(FAILED(device->GetRenderTargetData(back.Get(),copy.Get())))return;
    D3DLOCKED_RECT from{};
    if(FAILED(copy->LockRect(&from,nullptr,D3DLOCK_READONLY)))return;
    const LONG next=live->picture+1;
    for(int y=0;y<custom::kLiveHigh;++y)memcpy(live->pixels[next%3]+y*custom::kLiveWide,static_cast<char*>(from.pBits)+y*from.Pitch,size_t(custom::kLiveWide)*4);
    copy->UnlockRect();
    InterlockedExchange(&live->shown,shown);
    InterlockedExchange(&live->loaded,reading);
    InterlockedExchange(&live->picture,next);
    tell(custom::LIVE_SHOWS);
    device->Present(nullptr,nullptr,nullptr,nullptr);                  // into the hidden window: without it the graphics driver never finishes a frame
}
}
