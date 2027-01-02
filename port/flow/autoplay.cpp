/**
 * @file
 * Test players: they press what the screens need, so whole games run without anybody at the controls.
 *
 * - `--auto` goes straight through a game, over and over.
 * - `--tour` plays the beginning of every chart.
 * - `--wild` presses anything, to find screens that hang, crash or lose memory.
 */
#include "flow.hpp"
/**
 * Opens the private fields of the game's classes to this file: it changes the step of the song and has the judge play
 * by itself.
 */
#define private public
#include "../../decomp/src/tune.h"
#undef private
#include <psapi.h>
#ifdef PC_EDITION
#include "../pc/pages.hpp"
#include "../pc/song.hpp"
#include "../pc/store.hpp"
#endif

namespace flow {
namespace {
/** Buttons of the left booster, as for flow::pressForTest(). Those of the right one are 5 bits higher. */
enum {
    UP=1,                          ///< Stick up.
    DOWN=2,                        ///< Stick down.
    LEFT=4,                        ///< Stick to the left.
    RIGHT=8,                       ///< Stick to the right.
    BUTTON=16                      ///< The button on top.
};
/** One press at a fixed time. It lasts 3 frames. */
struct Step {
    int at;                        ///< When, in frames after the screen appeared.
    unsigned bits;                 ///< What is pressed.
};
/** What gets the test player through a screen. */
struct Screen {
    const char* task;              ///< Name of the screen's task.
    std::vector<Step> steps;       ///< Presses at fixed times, in order.
    int again;                     ///< After them the button is pressed every so many frames. 0 for never.
};
/** The screens that autoplay() knows. If two are there at once, the earlier one here counts. */
const Screen screens[]={
    {"CTitleTask",{},60},
    {"CStartTask",{{300,BUTTON}},90},   // the card is read without a press; then "use this card?"
    {"CCustomTask",{},60},
#ifdef PC_EDITION
    {"CSelectGameTask",{{40,UP},{50,UP},{60,UP}},100}, // the same, and past our own cards
#else
    {"CSelectGameTask",{{60,UP}},100}, // away from the tutorial, which comes first
#endif
    {"CSelectMusicTask",{},0},         // see below
    {"CDifficultyTask",{},120},
    {"CResultTask",{},60},{"CRewardTask",{},60},{"CGameOverTask",{},60},{"CTrophyRewardTask",{},60},
    {"CUnlockRewardTask",{},60},{"CEventRewardTask",{},60},{"CStampTask",{},60},
};
}
/** Where the start screen is with the name entry: 0 not there, 1 the letters, 2 a question. In `autoname.cpp`. */
int naming();
namespace {
/**
 * Enters the name "AA": twice the first letter, then up and left to ENTER, then up to "yes".
 * @param where  From naming(): 1 at the letters, 2 at the question.
 * @return What to press in this frame.
 */
unsigned enterName(int where){
    static int last=0,age=0;
    if(where!=last){last=where;age=0;}
    else ++age;
    const Step board[]={{180,BUTTON},{200,BUTTON},{220,UP},{240,LEFT},{260,BUTTON}},question[]={{60,UP},{90,BUTTON}};
    if(where==1){for(auto& s:board)if(age>=s.at&&age<s.at+3)return s.bits;}
    else for(auto& s:question)if(age>=s.at&&age<s.at+3)return s.bits;
    return 0;
}
}
/**
 * What the test player `--auto` presses in this frame. Call it once a frame.
 *
 * In a song it presses both buttons in turn, four times a second.
 * @param guest  True plays without a card.
 * @return The buttons, as for pressForTest().
 */
unsigned autoplay(bool guest);
#ifdef PC_EDITION
int freeWait=0;                    ///< `--idle`: frames that he waits in the song list before he stops.
int freeSongs=-1;                  ///< `--free`: the test player plays so many songs in Free Play and then stops. -1 for
                                   ///< an ordinary game.
/**
 * What the test player presses in Free Play, where it differs from an ordinary game.
 * @param task       Name of the screen's task.
 * @param age        Frames since the screen appeared.
 * @param[out] bits  The buttons.
 * @return False when he does the same as always.
 */
static bool playFree(const char* task,int age,unsigned& bits){
    if(freeSongs<0)return false;
    if(!strcmp(task,"CSelectGameTask")){   // up to the first card, then one down
        bits=age<130?(age>=60&&age%20<3?UP:0):age<150?(age%20<3?DOWN:0):age%100<3?BUTTON:0;
        return true;
    }
    if(!strcmp(task,"CSelectMusicTask")&&Options()->StageCount()-Options()->StagesLeft()>=freeSongs){
        bits=age>=200+freeWait?LEFT|RIGHT<<5:0;
        return true;
    }
    return false;
}
#endif
unsigned autoplay(bool guest){
    if(const int where=naming())return enterName(where);
    static const Screen* now=nullptr;
    static int age=0;
    static unsigned beat=0;
    ++beat;
    const Screen* found=nullptr;
    for(auto& s:screens)if(hasTask(s.task)){found=&s;break;}
    if(found!=now){now=found;age=0;}
    else ++age;
    if(!now){
        // In a song: both buttons in turn, four times a second.
#ifdef PC_EDITION
        // For tests: the left button is down from the loading to the third frame of the song.
        if(pc::setting("test.play",0)==3&&hasTask("CGameMainTask"))return Tune()->Step()!=STEP_PLAY||Tune()->frame<3?BUTTON:0;
        // The same presses in the same frames of a song, or none.
        if(const int kind=pc::setting("test.play",0);kind&&hasTask("CGameMainTask")&&Tune()->Step()==STEP_PLAY){if(kind==2)return 0;beat=unsigned(Tune()->frame);}
#endif
        if(hasTask("CGameMainTask"))return beat%30<3?BUTTON:beat%30>=15&&beat%30<18?BUTTON<<5:0;
        return 0;
    }
#ifdef PC_EDITION
    if(!strcmp(now->task,"CSelectMusicTask")&&pc::setting("link.auto",0))return 0; // he waits for a match, see `room.cpp`
    if(unsigned bits=0;!strcmp(now->task,"CSelectMusicTask")&&pc::followListOrders(bits))return bits;
    if(unsigned bits=0;playFree(now->task,age,bits))return bits;
    // "No" to the card, then a press on the screen that waits for one.
    if(guest&&!cardPutAway()&&!strcmp(now->task,"CStartTask"))return age%97<94?age%6<3?DOWN:0:age%97==96?BUTTON:0;
#endif
    if(guest&&!strcmp(now->task,"CStartTask"))return age%60==59?BUTTON:0;
    // Down and press, again and again: opens a folder, then takes a song in it, however long the list took to load.
    if(!strcmp(now->task,"CSelectMusicTask"))return age%180>=60&&age%180<63?DOWN:age%180>=120&&age%180<123?BUTTON:0;
    int last=0;
    for(auto& s:now->steps){
        if(age>=s.at&&age<s.at+3)return s.bits;
        last=s.at;
    }
    return now->again&&age>last+3&&(age-last)%now->again<3?BUTTON:0;
}
}

namespace flow {
/**
 * The test `--tour`: from the first song of a game on, loads every chart in turn the way the game does and plays its
 * beginning. Once a frame.
 * @param part    Which part of the charts, from 0.
 * @param parts   Into how many parts the charts are divided.
 * @param frames  How many frames of each chart are played.
 * @return False when all are done.
 */
bool tour(int part,int parts,int frames);
bool tour(int part,int parts,int frames){
    if(!hasTask("CGameMainTask"))return true;
    auto* t=Tune();
    if(t->step_==STEP_INTRO)t->step_=STEP_WAIT_START;  // no waiting on the help screen
    if(t->step_!=STEP_PLAY||t->frame<frames)return true;
    static std::vector<std::pair<int,int>> charts;
    static size_t at=0;
    if(charts.empty()){
        const auto* all=Avatars();
        int n=0,first=0;
#ifdef PC_EDITION
        first=pc::setting("tour.from",0);                              // 1000 for the Switch songs, 2000 for custom songs alone
#endif
        for(int i=0;i<all->songCount;++i)if(all->songs[i].id>=first)for(int d=0;d<4;++d)
            if(all->songs[i].chart[d]&&*all->songs[i].chart[d]&&n++%parts==part)charts.push_back({all->songs[i].id,d});
        note("Tour: %u of %d charts",unsigned(charts.size()),n);
    }else{
        size_t notes=0;
        for(auto c:t->stage->noteCounts)notes+=c;
        note("Tour: song %d difficulty %d, %u notes, %.1f s",charts[at].first,charts[at].second,unsigned(notes),t->stage->duration);
        ++at;
    }
    if(at==charts.size())return false;
    t->Free();
    Options()->stageId=charts[at].first;
    Options()->difficulty=charts[at].second;
    t->Start();
    return true;
}
}

namespace flow {
/**
 * What the test player `--wild` presses in this frame, as for pressForTest(). Call it once a frame.
 *
 * He goes through every screen, tab and list, plays some songs without a touch, some by hammering and some perfectly,
 * with a card or as a guest. After every game the log says how much memory the program holds. A screen that is still
 * there after 20,000 frames ends the program with fail().
 */
unsigned wander();
/**
 * Starts the random numbers of wander().
 * @param seed  Any number. The same one gives the same presses.
 */
void startWandering(unsigned seed);
namespace {
/** State of roll(). */
unsigned dice=0;
/**
 * A random number of the test player's own, so that he does not disturb the game's `rand()`.
 * @param sides  How many results are possible.
 * @return 0 to `sides` - 1.
 */
unsigned roll(unsigned sides){dice=dice*1664525+1013904223;return (dice>>8)%sides;}
}
void startWandering(unsigned seed){dice=seed*7919+1;}
unsigned wander(){
    static bool card=false;
#ifdef PC_EDITION
    if(pc::panelOpen()){                   // the screen stands still meanwhile, and does not count as stuck
        if(roll(150)==0)pc::pressMenuKey();
        const unsigned side=roll(2)?1:32;
        return roll(6)?0:(1u<<roll(5))*side;
    }
#endif
    if(const int where=naming())if(card)return enterName(where);
    static const char* const names[]={"CNoticeTask","CTitleTask","CNameEntryTask","CStartTask","CCustomTask","CSelectGameTask","CSelectMusicTask","CDifficultyTask",
        "CGameMainTask","CResultTask","CRewardTask","CTrophyRewardTask","CGameOverTask"};
    static const char* now=nullptr;
    static int age=0,left=0,games=0,style=0,songs=0;
    static unsigned bits=0;
    const char* found=nullptr;
    for(auto* n:names)if(hasTask(n)){found=n;break;}
    if(found!=now){
        if(now&&!strcmp(now,"CGameOverTask")){
            PROCESS_MEMORY_COUNTERS_EX m{sizeof m};
            GetProcessMemoryInfo(GetCurrentProcess(),reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&m),sizeof m);
            DWORD handles=0;
            GetProcessHandleCount(GetCurrentProcess(),&handles);
            note("Game %d is over: %d songs, %u KB, %u handles, %u GDI objects",++games,songs,unsigned(m.PrivateUsage>>10),unsigned(handles),
                 unsigned(GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS)));
        }
        now=found;age=left=0;bits=0;
        if(now&&!strcmp(now,"CGameMainTask")){style=int(roll(4));++songs;}
        if(now&&!strcmp(now,"CStartTask"))card=roll(4)!=0;
    }
    // The longest song takes 200 seconds, the longest countdown 100.
#ifdef PC_EDITION
    if(static int before=0;pc::songRuns()){if(Tune()->frame<before)age=0;before=Tune()->frame;}   // the song has begun again
#endif
    if(++age==20000)fail(std::string("A screen does not end: ")+(now?now:"none"));
    if(!now)return 0;
    if(!strcmp(now,"CGameMainTask")){
        auto* t=Tune();
#ifdef PC_EDITION
        if(roll(4000)==0)pc::pressMenuKey();
#endif
        if(t->step_!=STEP_PLAY)return age%60<3?BUTTON:0;
        if(style==3&&!t->judges.empty()&&t->frame==5)t->judges.back()->SetAuto();
        if(style==0||style==3)return 0;
        if(left--<=0){left=int(roll(style==1?20:8));bits=roll(1024);}
        return left?bits:0;
    }
#ifdef PC_EDITION
    // The key for the menu, now and then: pause in a song, the game's menu elsewhere.
    if(roll(1500)==0)pc::pressMenuKey();
    // The sign for a favorite, now and then.
    static int together=0;
    if(together>0||(!strcmp(now,"CSelectMusicTask")&&roll(200)==0)){
        together=together?together-1:12;
        return RIGHT|LEFT<<5;
    }
    // Nobody pulls the sticks apart for a second by chance, so he does it on purpose after about every sixth song.
    static bool stops=false;
    if(!strcmp(now,"CSelectMusicTask")&&pc::freePlay()){
        if(age==1)stops=roll(6)==0;
        if(stops&&age>300)return LEFT|RIGHT<<5;
    }
#endif
    if(!strcmp(now,"CStartTask")&&card&&age<1500)return age>=300&&age%90<3?BUTTON:0;   // waits until the card is read, then takes it
    if(left--<=0){
        left=int(roll(roll(8)?12:90))+2;
        const unsigned side=roll(2)?1:32,what=roll(16);
        bits=what<5?BUTTON*side:what<13?(1u<<roll(4))*side:what<15?(1u<<roll(4))*33:0;
        if(!strcmp(now,"CTitleTask")&&age>200)bits=BUTTON;
    }
    return left>1?bits:0;          // let go between two presses
}
}
