/**
 * @file
 * Both sticks at once, see `sticks.hpp`.
 */
#include "../flow/flow.hpp"
#include "../../decomp/src/input.h"
#include "sticks.hpp"

namespace pc {
namespace {
/** Frames for which a single stick waits for the other one. */
constexpr int kWait=4;
Sign now=SIGN_NONE;                ///< The sign of this frame.
int frames=0,                      ///< How long it has been there.
    alone=0,                       ///< Frames for which only one stick has been to the side.
    side=-1,                       ///< Where that one points: `EITHER_LEFT`, `EITHER_RIGHT` or -1.
    move=-1;                       ///< Where the tab moves in this frame, in the same way.
bool used=false;                   ///< See forgetSign().
bool paired=false;                 ///< There was a sign, and the sticks have not been in the middle since.
}
void readSticks(){
    const bool leftLeft=Inputs()->IsAnyDown(LEFT_LEFT,-1),leftRight=Inputs()->IsAnyDown(LEFT_RIGHT,-1),
        rightLeft=Inputs()->IsAnyDown(RIGHT_LEFT,-1),rightRight=Inputs()->IsAnyDown(RIGHT_RIGHT,-1);
    const Sign next=leftRight&&rightLeft?SIGN_TOGETHER:leftLeft&&rightRight?SIGN_APART:SIGN_NONE;
    if(next==SIGN_NONE)used=false;
    frames=next!=SIGN_NONE&&next==now?frames+1:next!=SIGN_NONE;
    now=next;
    move=-1;
    const int to=leftLeft||rightLeft?EITHER_LEFT:leftRight||rightRight?EITHER_RIGHT:-1;
    if(now!=SIGN_NONE)paired=true;
    if(to==-1&&!paired&&alone>0&&alone<kWait)move=side;                // a short push
    if(to==-1||paired||to!=side)alone=0;
    if(to==-1)paired=false;
    side=to;
    if(to!=-1&&!paired&&++alone>=kWait)move=to;
}
Sign sign(){return used?SIGN_NONE:now;}
int signFrames(){return used?0:frames;}
void forgetSign(){used=true;}
bool tabStick(int button){return button==move;}
}
