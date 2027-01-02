/**
 * @file
 * The rounds of practice, and how a song gets there, see `practice.hpp`.
 */
#include "../flow/flow.hpp"
#include "../../decomp/src/input.h"
#include "../../decomp/src/selectmusic.h"
#include "../../decomp/src/session.h"
#include "../../decomp/src/soundtasks.h"
#include "../../decomp/src/tune.h"
#include "courses.hpp"
#include "copy.hpp"
#include "finder.hpp"
#include "free_play.hpp"
#include "jump.hpp"
#include "pages.hpp"
#include "practice.hpp"
#include "room.hpp"
#include "song.hpp"
#include "store.hpp"
#include "theme.hpp"
#include "words.hpp"
#include <algorithm>
#include <cmath>
#include <iterator>
#include <utility>

namespace pc {
namespace {
constexpr int kLeads[]={2,4,8,16}, ///< What leadBeats() can be.
    kFade=8;                       ///< Frames in which sound and picture go before the song jumps, and come back after it.
constexpr float kLeast=1000,       ///< Milliseconds that the game plays at least before a part.
    kRest=2500;                    ///< The longest time that a note may last beyond the end of a part.
/** How far practice is. */
enum State {OFF,                   ///< The song counts, or there is none.
    CHOOSING,                      ///< The page is open.
    LEADING,                       ///< The game plays the beats before the part.
    PLAYING                        ///< The player plays.
} state=OFF;                       ///< See there.
int wantedSong=-1,                 ///< The song that was chosen in the song list, -1 for none.
    wantedChart=0;                 ///< Its difficulty.
bool arrives=false;                ///< The next song is practiced as soon as it runs.
Part part;                         ///< See practicePart().
int number=0,                      ///< The round, from 1.
    first=0,                       ///< Its first frame.
    final=0;                       ///< Its last one.
float takeover=0;                  ///< When the player can hit his first note.
PartResult last,                   ///< The round before.
    best;                          ///< The best one of this part.
float dark=0;                      ///< How dark the picture is, 0 to 1.
Sprite plate;                      ///< What stands still on the strip.
Part playedPart;                   ///< The part that #best belongs to.
constexpr float kLeft=44,          ///< Left end of the strip's line.
    kWide=632,                     ///< Its length.
    kTop=1170;                     ///< Upper edge of the strip.
/** Where the part of this chart is kept in `pc.ini`. */
std::string keyOf(){return "practice."+std::to_string(Options()->stageId)+"-"+std::to_string(Options()->difficulty);}
/** Whether a round was better than another one: fewer misses, then better grades. */
bool better(const PartResult& a,const PartResult& b){
    if(!b.notes||a.hits[0]!=b.hits[0])return !b.notes||a.hits[0]<b.hits[0];
    const auto worth=[](const PartResult& r){return r.hits[1]*2+r.hits[2]*3+r.hits[3]*4;};
    return worth(a)>worth(b);
}
/** A round in words. */
std::wstring told(const PartResult& r){
    return r.notes&&r.hits[3]==r.notes?L"all GREAT":std::to_wstring(r.hits[0])+L" MISS,  "+std::to_wstring(r.hits[3])+L" of "+std::to_wstring(r.notes)+L" GREAT";
}
/** Draws what stands still during a round. */
void makePlate(){
    if(flow::noPicture)return;
    dropPictures();                // or the picture of the last round would stay
    Sheet s(720,110,2);
    s.clear();
    s.startAt(kTop);
    theme::strip(s,kTop,100,false,24,672);
    theme::lettering(s,L"ROUND "+std::to_wstring(number),44,kTop+21,19,150,PAINT_YELLOW);
    const int pieces=79;
    const auto full=fullness(int(kWide/8*float(lastFrame())/float(std::max(60,final-first))));  // pieces of 8 pixels
    const float all=timeOf(lastFrame())+1,from=timeOf(first),each=(timeOf(final)-from)/float(pieces);
    s.box(kLeft-6,kTop+36,kWide+12,32,PAINT_FIELD);
    const float x1=kLeft+kWide*(part.from-from)/(timeOf(final)-from),x2=kLeft+kWide*(part.to-from)/(timeOf(final)-from);
    s.box(x1,kTop+36,std::max(2.f,std::min(x2,kLeft+kWide)-x1),32,0x50ff2199);
    const auto high=[&](int n){return full[size_t(std::clamp(int((from+(float(n)+.5f)*each)/all*float(full.size())),0,int(full.size())-1))];};
    float most=.01f;
    for(int n=0;n<pieces;++n)most=std::max(most,high(n));
    for(int n=0;n<pieces;++n){
        const float at=from+(float(n)+.5f)*each,h=26*high(n)/most;
        if(h>0)s.box(kLeft+8*float(n)+1,kTop+66-h,6,h,at>=part.from&&at<part.to?0xffff78c8:0x907896eb);
    }
    s.box(x1-1.5f,kTop+34,3,36,theme::pink);
    if(last.notes){
        s.write(L"Last round:  "+told(last),44,kTop+72,16,PAINT_SOFT,SIDE_LEFT,false,310);
        s.write(L"Best:  "+told(best),676,kTop+72,16,PAINT_YELLOW,SIDE_RIGHT,false,310);
    }else s.write(L"The game plays up to the pink line. Then it is your turn.   Esc or Start: another part",360,kTop+72,16,PAINT_SOFT,SIDE_MIDDLE,false,640);
    plate.width=s.across();plate.height=s.down();
    plate.dots.assign(s.pixels(),s.pixels()+size_t(plate.width)*size_t(plate.height));
}
/** The last frame that has to do with a part: the last note is over, and the picture has gone. */
int finalOf(const Part& p){return std::clamp(frameOf(std::clamp(overAt(p.from,p.to)+50,p.to+150,p.to+kRest))+kFade,1,lastFrame());}
/** The next round begins. */
void begin(){
    ++number;
    const auto beats=beatsOfSong();
    // So many beats before the part, but long enough to see what is coming.
    auto at=std::lower_bound(beats.begin(),beats.end(),part.from-1);
    float from=part.from;
    for(int n=0;at!=beats.begin()&&(n<leadBeats()||part.from-from<kLeast);++n)from=*--at;
    first=std::clamp(frameOf(from),1,lastFrame()-1);
    final=std::max(first+1,finalOf(part));
    takeover=firstPress(part.from);
    showSongAt(first,true);
    playsItself(true);
    startMusic();
    fadeMusic(0);
    dark=1;
    // The step of this frame has asked for the switches of the next one, as in the main loop.
    Inputs()->Update();
    state=LEADING;
    makePlate();
}
/** The round is over: remembers how it was. */
void finish(){
    last=resultOf(part.from,part.to);
    if(better(last,best))best=last;
    flow::note("Practice: round %d of song %d %d, %d to %d ms, frames %d to %d: %d notes, %d %d %d %d, sum %08x",number,Options()->stageId,Options()->difficulty,
               int(part.from),int(part.to),first,final,last.notes,last.hits[0],last.hits[1],last.hits[2],last.hits[3],sumOf(part.from,part.to));
}
/**
 * For tests, both once. `test.song` is a chart such as `411:2` that the song list takes by itself, for practice with `test.practice=1`. With
 * `test.part`, two times in milliseconds, the log tells how that part of a song went that is not practiced.
 */
void test(){
    static bool chosen=false;
    int song=0,chart=0,from=0,to=0;
    if(!chosen&&canChoosePractice()&&sscanf_s(settingText("test.song","").c_str(),"%d:%d",&song,&chart)==2){
        chosen=true;
        wantedSong=song;wantedChart=chart;
    }
    if(state!=OFF||arrives||!songRuns()||sscanf_s(settingText("test.part","").c_str(),"%d %d",&from,&to)!=2)return;
    const Part p{float(from),float(to)};
    if(Tune()->frame!=finalOf(p))return;
    const auto r=resultOf(p.from,p.to);
    flow::note("Part of song %d %d, %d to %d ms: %d notes, %d %d %d %d, sum %08x",Options()->stageId,Options()->difficulty,from,to,r.notes,r.hits[0],r.hits[1],r.hits[2],r.hits[3],
               sumOf(p.from,p.to));
}
/** The song is not practiced any more. */
void end(){
    if(state==OFF)return;
    state=OFF;
    arrives=false;
    if(!panelOpen())dropPictures();
    flow::note("Practice is over");
}
/** Begins practice with the part that is kept for this chart, or with all of the song. */
void enter(){
    state=CHOOSING;
    number=0;last={};best={};playedPart={};
    int from=0,to=0;
    const float end=timeOf(lastFrame());
    part={0,end};
    if(sscanf_s(settingText(keyOf().c_str(),"").c_str(),"%d %d",&from,&to)==2&&from>=0&&to-from>=int(kLeast)/2&&float(to)<=end+1)part={float(from),std::min(float(to),end)};
}
}
bool practiceOn(){return state!=OFF||(arrives&&flow::hasTask("CGameMainTask"));}
bool canPractice(){return songRuns()&&!copying()&&!matchOn()&&!courseRuns()&&!flow::hasTask("CTutorial2DTask")&&Options()->controllers==MODE_NORMAL&&!Tune()->Find(unsigned(Options()->localPlayer))->IsAuto();}
void openPractice(){
    if(state==OFF){
        arrives=false;
        if(!canPractice())return;
        const float now=timeOf(Tune()->frame);
        flow::note("Song %d %d is practiced from frame %d on, and does not count",Options()->stageId,Options()->difficulty,Tune()->frame);
        enter();
        // The part around the place where the player has stopped.
        const auto beats=beatsOfSong();
        const int at=int(std::lower_bound(beats.begin(),beats.end(),now)-beats.begin()),many=int(beats.size());
        part.from=beats[size_t(std::clamp(at-12,0,many-1))];
        part.to=at+4<many?beats[size_t(at+4)]:timeOf(lastFrame());
    }
    state=CHOOSING;
    openSkim();
}
bool canChoosePractice(){return canFind()&&!matchOn()&&!inRoom()&&!courseBegins()&&!freePlayStopped()&&wantedSong<0;}
void choosePractice(){
    if(!canChoosePractice())return;
    openPicker([](int song,int difficulty){
        if(!canChoosePractice())return;
        wantedSong=song;wantedChart=difficulty;
        flow::note("Practice: song %d %d is chosen",song,difficulty);
        closePanel();
    },true,true);
}
bool practiceBegins(){return wantedSong>=0;}
bool nextPracticeSong(){
    const int song=std::exchange(wantedSong,-1);
    if(song<0)return false;
    // What the song list does with a song that was chosen, as nextCourseSong() does it.
    auto* o=Options();
    o->stageId=song;
    o->difficulty=wantedChart;
    o->unknownCD4=0;
    o->unknownCE4=0;
    o->keysEarned+=CurrentSession()->KeysFor(unsigned(song));
    AddDrawn(song);
    StageBgmTask()->Request(song,false,false,true);
    arrives=settingText("test.song","").empty()||setting("test.practice",0);
    return true;
}
Part& practicePart(){return part;}
int leadBeats(){return kLeads[std::clamp(setting("practice.lead",1),0,3)];}
void changeLead(int by){set("practice.lead",(std::clamp(setting("practice.lead",1),0,3)+by+4)%4);}
void beginRounds(){
    if(state==OFF||!songRuns())return;
    if(part.from!=playedPart.from||part.to!=playedPart.to){number=0;last={};best={};}
    playedPart=part;
    set(keyOf().c_str(),std::to_string(int(part.from))+" "+std::to_string(int(part.to)));
    begin();
}
void repeatRound(){
    if(state!=LEADING&&state!=PLAYING)return;
    --number;                      // it does not count
    begin();
}
void playForReal(){
    end();
    restartSong();
}
void watchPractice(){
    test();
    if(flow::hasTask("CSelectMusicTask")&&wantedSong<0)arrives=false;  // that song never came
    if(!flow::hasTask("CGameMainTask")){end();return;}
    auto* t=Tune();
    if(arrives){
        if(!songRuns()){skipIntroduction();return;}
        if(t->frame<1)return;
        arrives=false;
        if(!canPractice())return;
        flow::note("Song %d %d is practiced, and does not count",Options()->stageId,Options()->difficulty);
        enter();
        openSkim();
        return;
    }
    if(state!=LEADING&&state!=PLAYING)return;
    takeBackHits();
    renewItem();
    const int f=t->frame;
    if(state==LEADING&&timeOf(f)>=takeover){beginPart(part.from);state=PLAYING;}
    if(state==PLAYING)hitBefore(part.from);
    if(f>=final){finish();begin();return;}
    const float there=std::min(float(f-first+1),float(final-f))/kFade;
    if(there<=1||dark>0){dark=std::clamp(1-there,0.f,1.f);fadeMusic(1-dark);}
}
void showPracticeStrip(){
    if((state!=LEADING&&state!=PLAYING)||flow::noPicture||!songRuns()||plate.dots.empty())return;
    if(dark>0)showBar(0,0,720,1280,unsigned(dark*255)<<24);
    showSprite(&plate,360,kTop+55,720,110);
    const float now=timeOf(Tune()->frame),from=timeOf(first);
    if(state==LEADING){
        const float beat=Tune()->beatRest;
        showWord(L"GET READY",460,kTop+21,20,theme::pink,SIDE_MIDDLE,.55f+.45f*beat);
    }else{
        static constexpr struct {const wchar_t* name;int grade;float x;unsigned color;} all[]={{L"GREAT",3,196,0xffffe27a},{L"COOL",2,324,0xff6fd3ff},{L"GOOD",1,444,0xffa5e88f},{L"MISS",0,568,0xffff7a6b}};
        const auto r=resultOf(part.from,part.to);
        for(auto& a:all){
            showWord(a.name,a.x,kTop+21,16,a.color);
            showNumber(std::to_wstring(r.hits[a.grade]),a.x+(a.grade==3?62.f:a.grade==1?56.f:52.f),kTop+21,20,PAINT_WHITE);
        }
    }
    showBar(kLeft+kWide*std::clamp((now-from)/(timeOf(final)-from),0.f,1.f)-1.5f,kTop+34,3,36,PAINT_WHITE);
}
}
