/**
 * @file
 * Plays recorded plays, see `copy.hpp`.
 */
#include "../flow/flow.hpp"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <list>
#include <map>
#include <sstream>
#include <string>
#include <vector>
/** Opens the private fields of the running song to this file, which starts it and passes over its pages. */
#define private public
#include "../../decomp/src/tune.h"
#undef private
#include "../../decomp/src/gametask.h"
#include "../../decomp/src/common2d.h"
#include "../../decomp/src/input.h"
#include "board.hpp"
#include "copy.hpp"
#include "handover.hpp"
#include "hold.hpp"
#include "live.hpp"
#include "recorder.hpp"
#include "store.hpp"

namespace fs=std::filesystem;
namespace flow {
/** Finds a task by name, or NULL. In `engine.cpp`. */
gw::GWTask* findTask(const char* name);
}
namespace pc {
namespace {
bool on=false,                     ///< See copying().
    hidden=false;                  ///< See hiddenCopy().
std::vector<fs::path> files;       ///< What is left to watch.
std::wstring name_;                ///< See copyName().
Board* board=nullptr;              ///< The memory of the running game. NULL when files are watched.
HANDLE host=nullptr;               ///< The running game, to notice its end.
PlayReader play;                   ///< What is being played.
LONG order=0,                      ///< The song of #board that is being played.
    taken=0;                       ///< Bytes of its stream that were read.
bool busy=false,                   ///< There is a song.
    demo=false,                    ///< The demo player plays it.
    lost=false;                    ///< The running game is gone.
int wrong=0,                       ///< Checks that did not agree.
    right=0,                       ///< Those that did.
    songs=0,                       ///< Songs so far.
    failed=0;                      ///< Plays that could not be played.
size_t checked=0;                  ///< Checks that were looked at.
constexpr int kSongTask=610;       ///< Number of the song's screen, `ID_GAME_MAIN` of the game.
int blind=0,                       ///< Frames that were not drawn.
    drawn=0,                       ///< Those that were.
    waits=0;                       ///< Passes without a frame.
/** Tells the running game what this copy does. */
void tell(CopyState s){if(board){InterlockedExchange(&board->about,order);InterlockedExchange(&board->state,s);}}
/** Takes what has arrived of the play. */
void listen(){
    if(!board||demo)return;
    const LONG there=std::min(LONG(board->written),LONG(kStreamRoom)),all=board->complete;
    MemoryBarrier();
    if(there>taken){play.feed(const_cast<const BYTE*>(board->stream)+taken,size_t(there-taken));taken=there;}
    if(all&&there==board->written&&play.state()!=PlayReader::ENDED)play.close();
}
/** Why a play cannot be played here. Empty when it can. */
std::string refuse(int song,int difficulty){
    const auto* s=Avatars()->Song(song);
    if(!s)return "there is no such song";
    const int there=flow::playableCharts(song);
    if(!there||!s->chart[difficulty]||!*s->chart[difficulty]||(difficulty==3&&there<2))return "its chart is not there";
    return {};
}
/** Begins a song, the way the game's own screen for it does. */
bool start(int song,int difficulty){
    if(const auto why=refuse(song,difficulty);!why.empty()){
        flow::note("Song %d, difficulty %d cannot be played: %s",song,difficulty,why.c_str());
        ++failed;
        tell(COPY_FAILED);
        return false;
    }
    auto* o=Options();
    o->players=1;o->localPlayer=0;o->controllers=0;
    o->stageId=song;o->difficulty=difficulty;
    static const int usual=Config()->inputDelay;
    const auto h=demo?PlayHead{}:play.head();
    o->itemMode=h.item;o->skinId=h.skin;o->soundId=h.sound;
    // A friend may have the Switch songs, whose avatars are missing here. The game does not look whether there is one.
    const int avatar=Avatars()->Find(h.avatar)?h.avatar:0,title=Avatars()->Title(h.title)?h.title:0;
    o->avatarId=avatar;o->titleId=title;o->navigatorId=Avatars()->Navigator(h.navigator)?h.navigator:0;
    Config()->inputDelay=demo?usual:h.judge;
    char name[9]{};
    memcpy(name,h.name.data(),std::min<size_t>(h.name.size(),8));
    PlayerOf(0)->SetName(name);PlayerOf(0)->SetAvatarId(avatar);PlayerOf(0)->SetTitleId(title);
    // The song's display says which song of the game it is. StagesLeft() counts down from the number of all.
    const int all=std::clamp(h.tunes,1,99),left=std::clamp(all-h.tune+1,1,99);
    o->SetStageCount(all);
    if(o->StagesLeft()>left)o->UseStages(o->StagesLeft()-left);else o->AddStages(left-o->StagesLeft());
    Common2D()->HideFoot();Common2D()->HideHead();
    checked=0;busy=true;++songs;
    TaskPlace(600,kSongTask,"CGameMainTask").Start(new CGameMainTask);
    Inputs()->GuardOff();
    flow::note("Plays song %d, difficulty %d%s, %d points in the end",song,difficulty,demo?" by itself":"",int(play.end().points));
    tell(COPY_LOADING);
    return true;
}
/** Looks for the next song. */
void look(){
    if(board){
        const LONG now=board->order;
        if(now==order||board->stop>=now)return;
        MemoryBarrier();
        if(!board->demo){          // the head has to be there
            if(taken&&order!=now)taken=0;
            PlayReader first;
            const LONG there=std::min(LONG(board->written),LONG(kStreamRoom));
            first.feed(const_cast<const BYTE*>(board->stream),size_t(there));
            if(first.state()==PlayReader::WAITING&&!board->complete)return;
            play=std::move(first);
            taken=there;
        }
        order=now;
        forgetHandOver();
        demo=board->demo!=0;
        if(!demo&&!play.head().chart){++failed;tell(COPY_FAILED);return;}
        start(demo?board->song:play.head().song,demo?board->difficulty:play.head().difficulty);
        return;
    }
    if(files.empty())return;
    const auto file=files.front();
    files.erase(files.begin());
    if(!readPlay(file,play)){flow::note("%s is no play",file.filename().string().c_str());++failed;return;}
    start(play.head().song,play.head().difficulty);
}
/** Compares judge and score with the checks of the play. */
void compare(int frame){
    const auto& all=play.checks();
    for(;checked<all.size()&&all[checked].frame<=frame;++checked){
        const auto& c=all[checked];
        if(c.frame<frame)continue;
        const bool same=c.points==pointsNow()&&c.chain==unsigned(Tune()->Score(0)->Chain())&&c.sum==judgeSum();
        ++(same?right:wrong);
        if(!same&&wrong==1)flow::note("The play goes another way here: frame %d, %u points instead of %u",frame,pointsNow(),c.points);
        if(board){InterlockedExchange(&board->wrong,wrong);InterlockedExchange(&board->right,right);}
    }
}
}
bool copying(){return on;}
bool hiddenCopy(){return hidden;}
void beCopy(const std::wstring& watch,const std::wstring& copy){
    on=true;
    if(!watch.empty()){
        const fs::path file=watch;
        if(file.extension()!=L".txt"){files.push_back(file);return;}
        std::ifstream in(file);    // a list
        for(std::string line;std::getline(in,line);)if(!line.empty())files.push_back(fs::path(std::u8string(line.begin(),line.end())));
        return;
    }
    hidden=true;
    name_=copy;
    const HANDLE map=OpenFileMappingW(FILE_MAP_ALL_ACCESS,FALSE,copy.c_str());
    if(map)board=static_cast<Board*>(MapViewOfFile(map,FILE_MAP_ALL_ACCESS,0,0,sizeof(Board)));
    if(!board||board->mark!=kBoardMark||board->size!=LONG(sizeof(Board))){board=nullptr;lost=true;return;}
    // The name ends with the number of the running game's process.
    if(const auto at=copy.find_last_of(L'-');at!=copy.npos)host=OpenProcess(SYNCHRONIZE,FALSE,DWORD(_wtoi(copy.c_str()+at+1)));
}
void beLive(const std::wstring& name){on=hidden=true;if(!openLive(name))lost=true;}
void beTrial(const std::wstring& what){on=true;beTry(what);}
Board* copyBoard(){return board;}
const std::wstring& copyName(){return name_;}
CopyTurn copyTurn(){
    if(living())return liveTurn();
    if(trying())return tryTurn();
    if(host&&WaitForSingleObject(host,0)==WAIT_OBJECT_0)lost=true;
    static bool started=false;
    if(!started){started=true;runFrames(true);tell(COPY_READY);}
    auto* t=Tune();
    if(!busy){
        look();
        if(!busy){++waits;return flow::hasTask("CGameMainTask")?COPY_BLIND:COPY_WAIT;}
    }
    if(!board||board->order==order)listen();
    if(board&&(board->stop>=order||board->order!=order)){              // another song, or none: this one ends, wherever the running game is
        static LONG closed=0;
        if(t->step_!=STEP_PLAY)Sleep(1);                               // the game cannot end a song that is being loaded
        else if(closed!=order&&flow::hasTask("CGameMainTask")){static_cast<CGameMainTask*>(flow::findTask("CGameMainTask"))->Close();closed=order;}
        return COPY_BLIND;
    }
    if(t->step_!=STEP_PLAY){Sleep(1);return COPY_BLIND;}               // files are being read
    // The next frame needs its switches, and must not be ahead of the running game.
    const int next=t->frame+1,known=demo?0x7fffffff:play.known(),due=board?board->frame-board->behind+kAhead:known;
    if(next>known||next>due){++waits;finishHandOver();return COPY_WAIT;}
    return board&&due-next>2*kAhead?COPY_BLIND:COPY_FRAME;
}
void copyInput(){
    if(living()){liveInput();return;}
    if(trying()){tryFrame();return;}
    auto* t=Tune();
    static bool was=false;
    const bool there=flow::hasTask("CGameMainTask");
    if(busy&&was&&!there){         // the song's screen is gone
        busy=false;
        flow::note("Played: %d checks right, %d wrong",right,wrong);
        finishHandOver();
        tell(COPY_DONE);
    }
    was=there;
    if(!busy||!there){flow::pressForTest(0);return;}
    // The music is left out in a hidden copy, and nobody has to read the page before a song.
    if(hidden&&t->step_==STEP_SOUND)t->step_=STEP_SOUND_WAIT;
    if(t->step_==STEP_INTRO||t->step_==STEP_READY){t->step_=STEP_COUNT;t->loadTime=0;}
    if(t->step_==STEP_AVATARS&&demo&&!t->judges.empty())t->judges[0]->SetAuto();
    if(t->step_!=STEP_PLAY){
        // The next frame that is filed is number 0, as the judge will see it, see heldAtZero() in `recorder.cpp`.
        if(t->step_==STEP_COUNT)Inputs()->SetFrame(-1);
        flow::pressForTest(demo?0:play.down(0));
        return;
    }
    if(!t->frame){
        if(!demo&&chartSum()!=play.head().chart){
            flow::note("The chart of song %d is another one here",Options()->stageId);
            ++wrong;
            if(board)InterlockedExchange(&board->wrong,wrong);
        }
        tell(COPY_PLAYING);
    }else{
        if(Common2D()->netIn->IsShown()){Common2D()->netIn->Hide();Common2D()->netOut->Hide();} // signs of a service that is not there
        if(!demo)compare(t->frame);
        traceFrame(demo?0:play.down(t->frame+1));
    }
    flow::pressForTest(demo?0:play.down(t->frame+1));
    if(board)InterlockedExchange(&board->reached,t->frame);
}
void copyFrameDone(){frameDone();}
bool copyOver(){return trying()?tryOver():living()?lost||liveOver():lost||(!board&&!busy&&files.empty()&&!flow::hasTask("CGameMainTask"));}
void copyTotals(){
    if(!on)return;
    flow::note("Copy: %d songs, %d checks right, %d wrong, %d could not be played; %d frames drawn, %d not, %d waits",songs,right,wrong,failed,drawn,blind,waits);
}
}
