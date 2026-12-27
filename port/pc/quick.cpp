/**
 * @file
 * The quick start, see `quick.hpp`.
 */
#include "theme.hpp"
#include "../flow/flow.hpp"
#include "display.hpp"
#include "../../decomp/src/sound.h"
#include "courses.hpp"
#include "hold.hpp"
#include "paint.hpp"
#include "quick.hpp"
#include "store.hpp"
#include <filesystem>
#include <utility>

namespace flow {
/** The test player. In `autoplay.cpp`. */
unsigned autoplay(bool guest);
/** Where the start screen is with the name entry, 0 for nowhere. In `autoname.cpp`. */
int naming();
extern int freeSongs;              ///< Makes the test player choose Free Play. In `autoplay.cpp`.
/** The devices count again after pressForTest(). In `controls.cpp`. */
void releaseForTest();
}
namespace pc {
namespace {
bool wanted=false,                 ///< It has not reached its goal yet.
    now=false,                     ///< This frame is rushed.
    script=false;                  ///< The test player has the buttons.
int frames=0;                      ///< Frames so far.
constexpr int kMost=20000;         ///< More than any start takes. After that the player has to do it.
/** Lets go of the buttons and the clock. */
void slow(){
    if(!now)return;
    now=false;
    runFrames(false);
    if(script)flow::releaseForTest();
    script=false;
}
}
void prepareQuickStart(bool always){
    std::error_code e;
    // A test player for Link Play also gets through the name entry by himself.
    if((always||setting("start.quick",0))&&(std::filesystem::exists(flow::savePath(),e)||setting("link.auto",0)))wanted=true;
}
bool rushing(){
    if(!wanted)return false;
    if((flow::naming()&&!setting("link.auto",0))||frames>kMost){endQuickStart();return false;}
    for(auto* task:{"CTrophyRewardTask","CEventRewardTask","CStampTask"})if(flow::hasTask(task)){slow();return false;}
    if(!now){now=true;runFrames(true);}
    return true;
}
unsigned rushButtons(){
    script=true;
    const int songs=std::exchange(flow::freeSongs,1);
    const unsigned bits=flow::autoplay(false);
    flow::freeSongs=songs;
    return bits;
}
void rushed(){
    frameDone();
    ++frames;
    skipFrame();                       // its draw calls are not to be in the next picture that is shown
    auto* device=SoundDevice();
    if(device->Ready())for(auto* c:device->channels)if(c&&c->buffer)c->buffer->Stop();
    static ULONGLONG last=0;
    if(flow::noPicture||GetTickCount64()-last<100)return;
    last=GetTickCount64();
    static std::unique_ptr<Sheet> page;
    if(!page)page=std::make_unique<Sheet>();
    static int dots=0;
    page->clear();
    theme::page(*page,L"Quick start");
    theme::strip(*page,566,178,false,28,664);
    page->write(L"Free Play"+std::wstring(size_t(++dots%4),L'.'),260,600,44,PAINT_WHITE,SIDE_LEFT,true);
    page->write(L"Your card and the song list are being opened. Esc: normal start.",360,680,20,PAINT_SOFT,SIDE_MIDDLE);
    expectShot(false);
    if(flow::beginFrame(0xff1c1238)){showSheet(*page,true);flow::endFrame();}
}
void endQuickStart(){
    if(!wanted)return;
    slow();
    wanted=false;
    dropPictures();
    flow::note("The quick start ends after %d frames",frames);
}
void listReady(){endQuickStart();courseListReady();}
}
