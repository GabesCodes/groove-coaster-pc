/**
 * @file
 * The menu of a running song, see `song.hpp`.
 */
#include "../flow/flow.hpp"
#include "../../decomp/src/tune.h"
#include "../../decomp/src/gametask.h"
#include "../../decomp/src/session.h"
#include "panel.hpp"
#include "song.hpp"
#include <utility>

namespace flow {
/** Finds a task by name, or NULL. In `engine.cpp`. */
gw::GWTask* findTask(const char* name);
/** The recorded play begins again too, for the test `--replay`. In `replay.cpp`. */
void replayAgain();
}
namespace pc {
namespace {
bool there=false,                  ///< The song's screen is open.
    quick=false,                   ///< The song begins again, so its page with the controls is skipped.
    left=false;                    ///< The player has left the song, see songLeft().
int taken=0;                       ///< The item that was used up for this song, 0 for none.
unsigned hits[17]{};               ///< The card's counts of notes hit, as they were before the song.
/** Takes back what the song has already counted on the card. The rest is only counted at its end. */
void forget(){memcpy(CurrentSession()->extra.hits,hits,sizeof hits);}
/** Goes back to the song list. The song counts for nothing. */
void leave(){
    if(!songRuns())return;
    auto* session=CurrentSession();
    forget();
    Options()->keysEarned-=session->KeysFor(Options()->stageId);
    if(taken)session->SetGoodsCount(taken,session->GoodsCount(taken)+1);
    taken=0;
    left=true;
    flow::note("The player leaves song %d in frame %d",Options()->stageId,Tune()->frame);
    static_cast<CGameMainTask*>(flow::findTask("CGameMainTask"))->Close();
}
}
bool songRuns(){return flow::hasTask("CGameMainTask")&&Tune()->Step()==STEP_PLAY&&Tune()->endFrame<0;}
void openSongMenu(){
    if(!songRuns())return;
    const bool tutorial=flow::hasTask("CTutorial2DTask");
    flow::note("Pause in song %d, frame %d",Options()->stageId,Tune()->frame);
    openPage(std::make_unique<Menu>(L"Pause",[tutorial]{
        std::vector<Row> rows;
        rows.push_back({L"Continue",L"",L"The song goes on right where it is, after a count of three.",[]{closePanel({},true);},{}});
        if(!tutorial)rows.push_back({L"Restart",L"",L"Begins this song again. The one you are playing does not count.",[]{closePanel(restartSong);},{}});
        rows.push_back({tutorial?L"Leave the tutorial":L"Back to the song list",L"",
            tutorial?L"Back to the choice of game.":L"The song does not count, and you get the item back.",[]{closePanel(leave);},{}});
        return rows;
    }));
}
void restartSong(){
    if(!songRuns()||flow::hasTask("CTutorial2DTask"))return;
    flow::note("Song %d begins again after frame %d",Options()->stageId,Tune()->frame);
    forget();
    quick=true;
    flow::replayAgain();
    Tune()->Free();
    Tune()->Start();
}
void watchSong(){
    const bool now=flow::hasTask("CGameMainTask");
    if(now&&!there){memcpy(hits,CurrentSession()->extra.hits,sizeof hits);left=false;}
    if(!now){quick=false;if(there)taken=0;}
    there=now;
    if(!quick)return;
    if(Tune()->step_==STEP_INTRO)Tune()->step_=STEP_COUNT;             // the player has just read that page
    if(Tune()->step_==STEP_PLAY)quick=false;
}
bool songLeft(){return std::exchange(left,false);}
void itemTaken(int item){taken=item&&CurrentSession()->SignedIn()&&CurrentSession()->GoodsCount(item)>0?item:0;}
}
