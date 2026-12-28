/**
 * @file
 * Moves the running song to another place, see `jump.hpp`.
 */
#include "../flow/flow.hpp"
#include <algorithm>
#include <cmath>
#include <vector>
/** Opens the private fields of the game's classes to this file: it sets judge, score and switches to another moment. */
#define private public
#define protected public
#include "../../decomp/src/tune.h"
#include "../../decomp/src/input.h"
#undef private
#undef protected
#include "../../decomp/src/sound.h"
#include "../../decomp/src/voice.h"
#include "jump.hpp"
#include "plays.hpp"

namespace pc {
namespace {
constexpr float kFrame=1000.f/60;  ///< Milliseconds of a frame, as in the game.
constexpr int kSparks=120;         ///< Frames for which the sparks drift before the picture that is wanted. None lives longer than some beats.
/** The judge of the player. */
Judge& judge(){return *Tune()->judges[size_t(Options()->localPlayer)];}
/** His score. */
ScoreState& score(){return *Tune()->scores[size_t(Options()->localPlayer)];}
/**
 * Goes through all hits of the chart: a note has one, a spin several.
 * @param what  Gets the note, the state of the hit, and when it is due.
 */
template<class What> void eachHit(What what){
    auto& j=judge();
    for(size_t l=0;l<j.lanes.size();++l)for(size_t n=0;n<j.lanes[l].size();++n){
        auto& note=j.lanes[l][n];
        if(IsNone(&note,false))continue;
        auto& states=*j.states[l][n];
        for(size_t c=0;c<states.size();++c)what(note,*states[c],note.time+MerryOffset(&note,unsigned(c)));
    }
}
/** A hit is over with a GREAT. */
void settle(MarkState& s,int start,int finish){
    for(auto& h:s.sides){h.start=h.last=start;h.finish=finish;h.grade=RESULT_GREAT;}
    s.finish=finish;
    s.grade=RESULT_GREAT;
    s.firstHit=start;
}
/** Opens all notes again, apart from those before a time, which are hit. The items count anew. */
void setJudge(float time){
    auto& j=judge();
    for(size_t l=0;l<j.lanes.size();++l){
        int before=-1;                                                 // the last note that is over
        for(size_t n=0;n<j.lanes[l].size();++n){
            auto& states=*j.states[l][n];
            for(auto* s:states)s->Clear();
            const auto& note=j.lanes[l][n];
            if(note.time<time&&!IsNone(&note,false))before=int(n);
        }
        j.current[l]=j.pending[0][l]=j.pending[1][l]=0;                // the judge itself goes on to the first open one
        j.hitIndex[l]=before;j.hitChild[l]=before<0?-1:0;
        j.hits[l]=false;j.muted[l]=true;
        j.laneKind[l]=MARK_NONE;j.laneSides[l]=SIDE_NONE;j.laneCount[l]=0;j.laneIndex[l]=j.laneChild[l]=-1;
    }
    eachHit([&](const Note& n,MarkState& s,float at){if(at<time)settle(s,int(at),int(IsLong(&n,false)?n.late:at));});
    j.feedback=0;j.feedbackTime=-1;j.feedbackAngle=0;j.feedbackAdlib=false;
    const int item=Options()->itemMode;
    j.shields=item==1?10:item==11?20:0;                                // as in Judge::Setup()
    j.breaks=item==20?10:0;
}
/** The score begins with the first note from a time on. */
void setScore(float from){
    auto& j=judge();
    auto& s=score();
    for(size_t l=0;l<s.next.size();++l){
        s.next[l]=s.nextChild[l]=s.ticks[l]=0;
        if(l<j.lanes.size())while(s.next[l]<int(j.lanes[l].size())&&j.lanes[l][size_t(s.next[l])].time<from)++s.next[l];
    }
    s.base=s.chainBonus=s.units=0;
    s.chain=s.lastChain=s.brokenChain=s.best=s.adlibSeen=s.adlibHit=0;
    s.brokenAt=s.bonusAt=s.finishedAt=-1;
    s.shownGauge=s.gauge=s.startGauge;
    s.noMiss=s.allGreat=s.allAdlib=true;
    for(int& c:s.counts)c=0;
    for(int i=0;i<2;++i){s.lastResult[i]=s.lastTime[i]=s.lastLevel[i]=s.lastDiff[i]=0;s.lastSaved[i]=false;}
    Tune()->bonusFrame=0;
}
/** What the switches are now, a bit for each. */
unsigned short held(){unsigned bits=0;for(int n=0;n<10;++n)bits|=unsigned(SwitchDown(SWITCH_LEFT+n))<<n;return static_cast<unsigned short>(bits);}
/**
 * The history of the switches begins anew at a frame. What is down now was down before, so it is no press.
 *
 * It has to be emptied: when the number of the frame goes back, the game adds to what it has noted there the last time.
 */
void setSwitches(int frame){
    auto* in=Inputs();
    auto* d=static_cast<CBooster*>(in->device);
    const size_t size=d->history.size();
    d->history.clear();d->history.resize(size);
    in->frame=frame;
    if(size)for(int f=std::max(0,frame-1);f<=frame;++f)d->history[size_t(d->Slot(f,0))].Set(held());
    d->lastFrame=frame;
}
/** The channels of the music and its hit audio. */
constexpr unsigned kMusic[]={CHANNEL_MUSIC,CHANNEL_MUSIC+1};
}
float timeOf(int frame){return float(int(float(frame)*kFrame));}
int frameOf(float time){int f=std::max(0,int(time/kFrame)-1);while(timeOf(f)<time)++f;return f;}
int lastFrame(){return std::max(1,int(Tune()->stage->duration*60)-3);}
void showSongAt(int frame,bool sparks){
    auto* t=Tune();
    const int before=std::clamp(frame,1,lastFrame())-1;                // the game's step goes on from here
    const float time=timeOf(before);
    setJudge(time);
    setScore(time);
    setSwitches(before);
    t->frame=before;
    // The memory of the drawing functions, as at the beginning of a song.
    std::fill(t->hitIndex.begin(),t->hitIndex.end(),-1);std::fill(t->hitChild.begin(),t->hitChild.end(),-1);
    std::fill(t->firstNote.begin(),t->firstNote.end(),0);std::fill(t->firstOpen.begin(),t->firstOpen.end(),0);
    t->trailPart=-1;
    std::fill(t->trailShown.begin(),t->trailShown.end(),false);
    t->hintLane=t->hintNote=-1;
    t->guideTime=t->guideDiff=0;
    t->endFrame=-1;
    t->endVoicePlayed=false;
    auto* all=Sprites();
    for(auto& first:all->firsts)while(first)all->Remove(first);
    Sparks()->Clear();
    if(sparks)for(int f=std::max(1,before-kSparks);f<=before;++f){
        const float at=timeOf(f);
        Sparks()->Update(kFrame,60000.f/float(t->stage->tempos[t->stage->TempoIndex(int(at))]),at,t->stage);
    }
    stepSong();
}
void stepSong(){Tune()->Run();}
void drawSongAgain(){if(Tune()->step_==STEP_PLAY)Tune()->pass=3;}
void playsItself(bool on){if(on)judge().SetAuto();else judge().ClearAuto();}
void beginPart(float from){
    const int now=int(timeOf(Tune()->frame));
    playsItself(false);
    // A note that lasts and was begun by the game is over now: the player does not hold its button.
    eachHit([&](const Note&,MarkState& s,float at){if(at<from&&!s.IsDone()&&at<=float(now))settle(s,int(at),now);});
    setScore(from);
}
void hitBefore(float from){
    const float now=timeOf(Tune()->frame);
    eachHit([&](const Note& n,MarkState& s,float at){if(n.time<from&&!s.IsDone()&&at<=now)settle(s,int(at),int(now));});
}
float firstPress(float from){
    float first=from;
    eachHit([&](const Note& n,MarkState&,float){if(n.time>=from)first=std::min(first,n.earlyStart);});
    return first;
}
float overAt(float from,float to){
    float last=to;
    eachHit([&](const Note& n,MarkState&,float at){if(n.time>=from&&n.time<to)last=std::max(last,IsLong(&n,false)?n.late:at+n.late-n.time);});
    return last;
}
PartResult resultOf(float from,float to){
    PartResult r;
    eachHit([&](const Note& n,MarkState& s,float){
        if(n.time<from||n.time>=to||(IsAdlib(&n)&&!(s.IsDone()&&s.grade)))return;
        ++r.notes;
        if(s.IsDone())++r.hits[std::clamp(s.grade,0,3)];
    });
    return r;
}
unsigned sumOf(float from,float to){
    unsigned sum=0;
    eachHit([&](const Note& n,MarkState& s,float at){
        if(n.time<from||n.time>=to)return;
        const int all[]={int(at),s.finish,s.grade,int(s.saved),int(s.spent),s.firstHit,s.sides[0].finish,s.sides[0].grade,s.sides[0].start,s.sides[0].last,
            s.sides[1].finish,s.sides[1].grade,s.sides[1].start,s.sides[1].last};
        sum=playSum(all,sizeof all,sum);
    });
    return sum;
}
std::vector<float> beatsOfSong(){
    const auto* s=Tune()->stage;
    const float end=timeOf(lastFrame());
    std::vector<float> out;
    for(int k=0;k<s->tempoCount;++k){
        const double from=std::max(0,s->tempoTimes[k]),to=k+1<s->tempoCount?double(s->tempoTimes[k+1]):double(end);
        if(s->tempos[k]<1)continue;
        double each=60000./s->tempos[k];
        while(each<250)each*=2;
        for(int n=0;;++n){
            const double at=from+n*each;
            if(at>=to-each/4||at>end)break;                            // a short rest before another tempo is no beat
            out.push_back(float(int(at)));
        }
    }
    if(out.empty()||out[0]>0)out.insert(out.begin(),0);
    return out;
}
std::vector<float> fullness(int pieces){
    std::vector<float> out(size_t(pieces),0.f);
    const float each=(timeOf(lastFrame())+1)/float(pieces);
    const auto add=[&](float at,float weight){if(const int n=int(at/each);n>=0&&n<pieces)out[size_t(n)]+=weight;};
    eachHit([&](const Note& n,MarkState&,float at){
        if(IsAdlib(&n))return;
        add(at,1);
        if(IsLong(&n,false))for(float t=at+each;t<n.late;t+=each)add(t,.5f); // something to do all the time
    });
    const float most=std::max(1.f,*std::max_element(out.begin(),out.end()));
    for(auto& v:out)v/=most;
    return out;
}
void startMusic(){
    GuideVoice()->SeekMusic(std::max(0,int(float(Tune()->frame+1)*kFrame)-Config()->musicDelay));
    GuideVoice()->StartMusic(0,false);
}
void haltMusic(){for(const unsigned c:kMusic)SoundDevice()->Stop(c);}
void fadeMusic(float to){for(const unsigned c:kMusic)SoundDevice()->SetFade(c,std::clamp(to,0.f,1.f));}
void renewItem(){if(Options()->itemMode==20&&judge().breaks<=0)judge().breaks=10;}
}
