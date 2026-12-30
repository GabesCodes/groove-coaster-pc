/**
 * @file
 * The rules of Free Play, see `free_play.hpp`.
 */
#include "../flow/flow.hpp"
#include "../../decomp/src/flow.h"
#include "../../decomp/src/input.h"
#include "courses.hpp"
#include "free_play.hpp"
#include "shortcuts.hpp"
#include "sticks.hpp"

namespace pc {
namespace {
/** How far a game of Free Play is. */
enum Stage {
    Off,                           ///< Another kind of game, or none.
    Running,                       ///< The player chooses and plays songs.
    Stopped,                       ///< The player wants to stop. The song list closes.
    Rewards                        ///< No more songs. The reward screen and the game's end follow.
};
Stage stage=Off;                   ///< Where Free Play is.
/** For how many frames the sticks have to be pulled apart: a second. */
constexpr int kHold=60;
/** Songs that are always left. With one the screens would announce the last song. */
constexpr int kLeft=2;
/** Songs that the reward screen has room for. The original never has more. */
constexpr int kPanels=3;
}
void chooseFreePlay(bool free){stage=free?Running:Off;dropCourse();}
bool freePlay(){return stage==Running||stage==Stopped;}
void beginFreePlay(){
    Options()->AddStages(kLeft);
    Options()->SetStageCount(kLeft);
    flow::note("Free Play begins");
}
void nextFreeSong(){Options()->SetStageCount(Options()->StageCount()+1);}
bool watchForStop(){
    if(stage!=Running)return false;
    if(!usualSign(shortcuts::STOP)){if(!stopShortcut())return false;}
    else if(sign()!=SIGN_APART||signFrames()<kHold)return false;
    stage=Stopped;
    return true;
}
bool freePlayStopped(){return stage==Stopped;}
void endFreePlay(){
    flow::note("Free Play ends after %d songs",Options()->StageCount()-kLeft);
    Options()->UseStages(Options()->StagesLeft());
    stage=Rewards;
}
int songsNotShown(int songs){return stage==Rewards&&songs>kPanels?songs-kPanels:0;}
}
