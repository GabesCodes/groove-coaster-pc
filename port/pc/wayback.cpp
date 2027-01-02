/**
 * @file
 * The way back to the song list, see `wayback.hpp`.
 */
#include "../flow/flow.hpp"
#include "../../decomp/src/flow.h"
#include "../../decomp/src/input.h"
#include "wayback.hpp"
#include "courses.hpp"
#include "room.hpp"
#include "shortcuts.hpp"
#include "sticks.hpp"
#include <utility>

namespace pc {
namespace {
constexpr int kHold=30,            ///< Frames for which the sticks have to be apart.
    kWait=4;                       ///< Frames for which a single stick waits for the other one.
/** How far the screen is. */
enum Phase {
    AWAY,                          ///< It is not there.
    OPENING,                       ///< It loads and comes in.
    CHOOSING,                      ///< The player chooses.
    CLOSING                        ///< It is decided, and the screen goes out.
};
Phase phase=AWAY;                  ///< Where it is.
bool touched=false,                ///< readSettings() was called in this frame.
    asked=false,                   ///< The key was pressed.
    leaving=false,                 ///< See goesBack().
    returned=false,                ///< See cameBack().
    listed=false,                  ///< The song list has come since then.
    paired=false;                  ///< Both sticks were to the side, and have not been in the middle since.
int pending=0,                     ///< A move of the tab that still waits, -1 or 1.
    waited=0,                      ///< For so many frames.
    tab=0;                         ///< See settingsTab().
}
bool canGoBack(){return (phase==OPENING||phase==CHOOSING)&&!leaving&&!courseRuns()&&!matchOn();}
bool askBack(){
    if(!canGoBack())return false;
    asked=true;
    return true;
}
void readSettings(){
    touched=true;
    readSticks();
    tab=0;
    const bool left=Inputs()->IsAnyDown(EITHER_LEFT,-1),right=Inputs()->IsAnyDown(EITHER_RIGHT,-1);
    if(left&&right)paired=true;else if(!left&&!right)paired=false;
    if(paired){pending=0;return;}
    // The stick came first, so a button that is pressed meanwhile waits for it as it does in the arcade: the tab moves, and the press does nothing.
    if(pending&&(++waited>=kWait||Inputs()->IsAnyPressed(EITHER_BUTTON,-1)))tab=std::exchange(pending,0);
    else if(!pending){
        pending=Inputs()->IsMenuPressed(EITHER_LEFT)?-1:Inputs()->IsMenuPressed(EITHER_RIGHT)?1:0;
        waited=0;
    }
}
int settingsTab(){return tab;}
bool wantsBack(){
    if(!canGoBack()){asked=false;return false;}
    if(std::exchange(asked,false))return true;
    if(!usualSign(shortcuts::STOP))return stopShortcut();
    if(sign()!=SIGN_APART||signFrames()<kHold)return false;
    forgetSign();                                                      // the same sign would end Free Play in the song list
    return true;
}
void goBack(){
    leaving=returned=true;
    listed=false;
    flow::note("Back to the song list, song %d was not played",Options()->stageId);
}
bool goesBack(){return leaving;}
void backArrives(){leaving=false;}
bool cameBack(){return returned;}
void watchBack(){
    if(!flow::hasTask("CDifficultyTask")){phase=AWAY;asked=false;}
    else if(std::exchange(touched,false))phase=CHOOSING;
    else if(phase==CHOOSING)phase=CLOSING;
    else if(phase==AWAY){phase=OPENING;pending=0;paired=false;returned=false;}
    if(!returned)return;
    if(flow::hasTask("CSelectMusicTask"))listed=true;
    else if(listed)returned=false;
}
void showBackGuide(){
    if(!courseRuns()&&!matchOn()&&usualSign(shortcuts::STOP))Common2D()->movie.Get()->GotoAt("imc_ctrl_anim/imc_ctrl","jf_ctrl_pc_back");
}
const char* backHint(){return courseRuns()||matchOn()?"jf_pc_back_off":"jf_pc_back_on";}
}
