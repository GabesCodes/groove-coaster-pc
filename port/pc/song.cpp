/**
 * @file
 * The menu of a running song, see `song.hpp`.
 */
#include "../flow/flow.hpp"
#include "../../decomp/src/tune.h"
#include "../../decomp/src/gametask.h"
#include "../../decomp/src/session.h"
#include "courses.hpp"
#include "pages.hpp"
#include "practice.hpp"
#include "song.hpp"
#include "store.hpp"
#include <utility>

/**
 * Starts the game's own random numbers. In `objects.cpp` of the game.
 * @param seed  Any number.
 */
void SeedRandom(unsigned seed);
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
int taken=-1;                      ///< The item that was used up for this song, -1 for none. The game counts "no item" as item 0.
unsigned hits[17]{};               ///< The card's counts of notes hit, as they were before the song.
/** What a song may change on the card before its result, to check that leaving it takes everything back. */
struct Card {
    std::string extra;             ///< The bytes of CNesysCommTask::extra.
    std::vector<unsigned> goods;   ///< How many of each item there are.
    std::string coins;             ///< The bytes of its coins.
    int keys=0;                    ///< Unlock keys of this game.
    /** The same as another one. */
    bool operator==(const Card&)const=default;
} old;                             ///< The card before the item was taken.
/** The card as it is now. */
Card card(){
    auto* s=CurrentSession();
    Card c;
    c.extra.assign(reinterpret_cast<const char*>(&s->extra),sizeof s->extra);
    if(s->owned.size()>OWN_GOODS)for(auto& row:s->owned[OWN_GOODS])c.goods.push_back(row.entry.count);
    c.coins.assign(reinterpret_cast<const char*>(&s->coins),sizeof s->coins);
    c.keys=Options()->keysEarned;
    return c;
}
/** Takes back what the song has already counted on the card. The rest is only counted at its end. */
void forget(){memcpy(CurrentSession()->extra.hits,hits,sizeof hits);}
/** Goes back to the song list. The song counts for nothing. */
void leave(){
    if(!songRuns())return;
    auto* session=CurrentSession();
    auto* task=static_cast<CGameMainTask*>(flow::findTask("CGameMainTask"));
    forget();
    if(flow::hasTask("CTutorial2DTask")){                              // it has cost nothing
        flow::note("The player leaves the tutorial");
        task->Close();
        return;
    }
    Options()->keysEarned-=session->KeysFor(Options()->stageId);
    if(taken>=0)session->SetGoodsCount(taken,session->GoodsCount(taken)+1);
    taken=-1;
    left=true;
    flow::note("The player leaves song %d in frame %d, the card is %s",Options()->stageId,Tune()->frame,card()==old?"as before":"different");
    if(const auto now=card();!(now==old)){
        for(size_t i=0;i<now.goods.size();++i)if(now.goods[i]!=old.goods[i])flow::note("  item %u: %u before, %u now",unsigned(i),old.goods[i],now.goods[i]);
        for(size_t i=0;i<now.extra.size();i+=4)if(now.extra.compare(i,4,old.extra,i,4))flow::note("  extra +%x",unsigned(i));
        flow::note("  coins %d, keys %d before, %d now",now.coins!=old.coins,old.keys,now.keys);
    }
    leaveCourse(false);
    task->Close();
}
/** Leaves the song and begins the course again. */
void leaveForFirst(){leaveCourse(true);leave();}
}
bool songRuns(){return flow::hasTask("CGameMainTask")&&Tune()->Step()==STEP_PLAY&&Tune()->endFrame<0;}
void openSongMenu(){
    if(!songRuns())return;
    if(practiceOn()){openPractice();return;}
    const bool tutorial=flow::hasTask("CTutorial2DTask");
    flow::note("Pause in song %d, frame %d",Options()->stageId,Tune()->frame);
    openPage(std::make_unique<Menu>(L"Pause",[tutorial]{
        std::vector<Row> rows;
        rows.push_back({L"Continue",L"",L"Resume after a count of three.",[]{closePanel({},true);},{}});
        if(courseRuns()){
            rows.push_back({L"Begin the course again",L"",L"From its first song. The song you are playing does not count.",[]{closePanel(leaveForFirst);},{}});
            rows.push_back({L"Stop the course",L"",L"Back to the song list. Songs you have finished are saved.",[]{closePanel(leave);},{}});
            return rows;
        }
        if(!tutorial)rows.push_back({L"Restart",L"",L"Begins this song again. The one you are playing does not count.",[]{closePanel(restartSong);},{}});
        if(canPractice())rows.push_back({L"Practice this part…",L"",L"Repeats it. Then this play does not count.",openPractice,{}});
        rows.push_back({tutorial?L"Leave the tutorial":L"Back to the song list",L"",
            tutorial?L"Back to the choice of game.":L"The song does not count, and you get the item back.",[]{closePanel(leave);},{}});
        return rows;
    },true));
}
void restartSong(){
    if(!songRuns()||flow::hasTask("CTutorial2DTask")||courseRuns())return; // a song of a course has only one try
    if(practiceOn()){repeatRound();return;}
    flow::note("Song %d begins again after frame %d",Options()->stageId,Tune()->frame);
    forget();
    quick=true;
    flow::replayAgain();
    Tune()->Free();
    Tune()->Start();
}
void leaveSong(){leave();}
void skipIntroduction(){quick=true;}
void takeBackHits(){forget();}
void watchSong(){
    const bool now=flow::hasTask("CGameMainTask");
    if(now&&!there){memcpy(hits,CurrentSession()->extra.hits,sizeof hits);left=false;}
    if(!now){quick=false;if(there)taken=-1;}
    // For tests: the same sparks and the same trembling of words in every run.
    if(const int seed=setting("test.seed",0);seed&&songRuns()&&Tune()->frame<=1){srand(unsigned(seed));SeedRandom(unsigned(seed));}
    // For tests: a player without items, to whom the game offers to sell them. Every card has 99 of each.
    if(const int many=setting("test.goods",99);many!=99&&flow::hasTask("CSelectMusicTask"))
        if(auto* s=CurrentSession();s->owned.size()>OWN_GOODS)for(auto& row:s->owned[OWN_GOODS])row.entry.count=unsigned(many);
    there=now;
    if(!quick)return;
    if(Tune()->step_==STEP_INTRO)Tune()->step_=STEP_COUNT;             // the player has just read that page
    if(Tune()->step_==STEP_PLAY)quick=false;
}
bool songLeft(){return std::exchange(left,false);}
void itemTaken(int item){
    old=card();
    old.keys-=CurrentSession()->KeysFor(Options()->stageId);           // the song list has added them just now
    taken=CurrentSession()->GoodsCount(item)>0?item:-1;
    if(taken>0)flow::note("Item %d is used up",taken);
}
}
