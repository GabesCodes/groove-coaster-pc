/**
 * @file
 * Records plays, see `recorder.hpp`.
 */
#include "../flow/flow.hpp"
#include <algorithm>
#include <cstdio>
#include <ctime>
#include <fstream>
#include <list>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <vector>
/** Opens the private fields of the judge to this file, which only reads them. */
#define private public
#include "../../decomp/src/tune.h"
#undef private
#include "../../decomp/src/input.h"
#include "../../decomp/src/session.h"
#include "../../decomp/tests/judge_state.hpp"
#include "copy.hpp"
#include "practice.hpp"
#include "recorder.hpp"
#include "room.hpp"
#include "store.hpp"

namespace fs=std::filesystem;
namespace pc {
namespace {
std::unique_ptr<PlayWriter> play,  ///< The one that is being recorded.
    live;                          ///< See livePlay().
size_t liveReady=0;                ///< Bytes of #live that can be sent.
int number=0,                      ///< Counts them.
    last=0;                        ///< The song's frame that was seen last.
PlayHead head;                     ///< Its head.
PlayEnd end;                       ///< How it would end now.
fs::path home;                     ///< See playFolder().
FILE* trace_=nullptr;              ///< For traceFrame().
constexpr size_t kKept=500;        ///< Files that stay.
constexpr int kMarkEvery=6;        ///< Frames from one mark in #live to the next, a tenth of a second.
/** What the ten switches of the boosters are now. */
unsigned heldNow(){unsigned bits=0;for(int n=0;n<10;++n)bits|=unsigned(SwitchDown(SWITCH_LEFT+n))<<n;return bits;}
/**
 * What the judge takes for the switches of frame 0, when it asks whether one goes down in the first frame.
 *
 * The game's history of the switches is a ring that is made anew for every song, about as long as that. So this is nothing, unless the
 * number of the game's frame has passed a multiple of its size while the song was loading. Then it is what was held at that moment.
 */
unsigned heldAtZero(){unsigned bits=0;for(int n=0;n<10;++n)bits|=unsigned(Inputs()->IsAnyDown(n,0))<<n;return bits;}
/** The bytes of judge and score. */
const std::vector<char>& state(){
    static std::vector<char> out;
    out.clear();
    auto* t=Tune();
    trace::state(out,*t->judges[0],*t->scores[0]);
    return out;
}
/** Writes a play into its folder, and removes the oldest ones. */
void keep(const PlayWriter& w){
    std::error_code e;
    fs::create_directories(playFolder(),e);
    const time_t when=head.when;
    tm at{};
    localtime_s(&at,&when);
    char name[80];
    strftime(name,40,"%Y-%m-%d-%H%M%S",&at);
    sprintf_s(name+strlen(name),40,"-%d-%d%s.gcplay",head.song,head.difficulty,setting("link.keep",0)?("-"+std::to_string(number)).c_str():"");
    const auto file=playFolder()/name,part=fs::path(file).concat(".new");
    {
        std::ofstream out(part,std::ios::binary);
        out.write(reinterpret_cast<const char*>(w.stream().data()),std::streamsize(w.stream().size()));
        out.close();
        if(!out){flow::note("Cannot write the play");return;}
    }
    fs::rename(part,file,e);
    flow::note("Play kept: %s, %d frames, %u bytes, %u points",name,end.frames,unsigned(w.stream().size()),end.points);
    std::vector<fs::path> all;
    for(auto& f:fs::directory_iterator(playFolder(),e))if(f.path().extension()==".gcplay")all.push_back(f.path());
    if(all.size()<=kKept)return;
    std::sort(all.begin(),all.end());                                  // the names begin with the time
    for(size_t i=0;i<all.size()-kKept;++i)fs::remove(all[i],e);
}
/** The song has begun: writes the head. */
void begin(){
    auto* o=Options();
    head={o->stageId,o->difficulty,o->itemMode,o->skinId,o->soundId,PlayerOf(0)->AvatarId(),PlayerOf(0)->TitleId(),o->navigatorId,
        o->StageCount()-o->StagesLeft()+1,o->StageCount(),Config()->inputDelay};
    head.chart=chartSum();
    head.when=unsigned(time(nullptr));
    if(const char* name=CurrentSession()->SignedIn()?CurrentSession()->Name():"")head.name=std::string(name).substr(0,8);
    play=std::make_unique<PlayWriter>(head);
    live=matchOn()?std::make_unique<PlayWriter>(head):nullptr;
    liveReady=0;
    ++number;
    end={};last=0;
}
}
bool recordsPlays(){return !copying()&&(setting("link.record",0)||setting("link.play",0)||matchOn());}
unsigned chartSum(){
    // Only what the judge looks at. The rest of a note has pointers in it, and places that are never set.
    unsigned sum=0;
    for(auto& lane:Tune()->judges[0]->lanes)for(auto& n:lane){
        const float times[]={n.time,n.earlyStart,n.early,n.late,n.lateEnd,n.missTime,n.length,n.spacing};
        const int kinds[]={int(n.kind),int(n.originalKind),n.adlib,n.children,n.frame};
        sum=playSum(kinds,sizeof kinds,playSum(times,sizeof times,sum));
        sum=playSum(&n.direction,sizeof n.direction,playSum(&n.angle,sizeof n.angle,sum));
    }
    return sum;
}
unsigned judgeSum(){const auto& s=state();return playSum(s.data(),s.size());}
unsigned pointsNow(){auto* s=Tune()->Score(0);return unsigned(s->Base())+unsigned(s->ChainBonus());}
void recordFrame(){
    const bool wanted=recordsPlays()&&!practiceOn();
    if(!wanted&&!play)return;
    auto* t=Tune();
    const bool song=flow::hasTask("CGameMainTask")&&Options()->controllers<MODE_TUTORIAL&&t->judges.size()==1;
    const int step=song?t->step_:STEP_IDLE;
    if(step==STEP_COUNT&&setting("test.ring",0))Inputs()->SetFrame(-1);  // for tests: as if that happened now, see heldAtZero()
    if(play&&(step!=STEP_PLAY||t->frame<last)){                         // over, left, or begun again
        if(live&&step==STEP_DONE){live->end(end);liveReady=live->stream().size();}
        if(step==STEP_DONE||setting("link.keep",0)){
            play->end(end);
            keep(*play);
        }
        play.reset();
    }
    if(!wanted||step!=STEP_PLAY)return;
    if(t->judges[0]->IsAuto()){    // the game plays by itself, so there is nothing of the player
        if(play)flow::note("Song %d plays by itself, so it is not kept",Options()->stageId);
        play.reset();
        return;
    }
    if(!play){
        if(t->frame)return;                                            // switched on in the middle of a song
        begin();
        play->input(0,heldAtZero());
        if(live)live->input(0,heldAtZero());
    }else if(t->frame!=last){
        auto* s=t->Score(0);
        last=end.frames=t->frame;
        end.points=pointsNow();end.chain=unsigned(s->MaxChain());end.cleared=s->IsClear();
        for(int i=0;i<4;++i)end.hits[i]=unsigned(s->CountOf(i));
        if(t->frame%kCheckEvery==0){
            const PlayCheck c{t->frame,end.points,unsigned(s->Chain()),judgeSum()};
            play->check(c);
            if(live)live->check(c);
        }
        traceFrame(heldNow());
    }else return;                                                      // the player leaves, and the song does not go on
    if(const int every=setting("link.stall",0);every&&t->frame%every==0)Sleep(120); // for tests: a computer that stands still now and then
    // What is held now is filed for the next frame of the song, and judged there.
    play->input(t->frame+1,heldNow());
    if(!live)return;
    live->input(t->frame+1,heldNow());
    if(t->frame%kMarkEvery==0){live->known(t->frame+1);liveReady=live->stream().size();}
}
bool testInput(unsigned& bits){
    static std::vector<unsigned> all;
    static bool read=false;
    if(!std::exchange(read,true)){
        std::ifstream in(settingText("test.input",""));
        for(unsigned n;in>>n;)all.push_back(n);
    }
    if(all.empty()||!flow::hasTask("CGameMainTask")||Tune()->step_!=STEP_PLAY)return false;
    // The song goes on by a frame before they are filed, and then for the frame after that.
    const size_t frame=size_t(Tune()->frame)+2;
    bits=frame<all.size()?all[frame]:0;
    return true;
}
void endPlays(){
    if(play&&setting("link.keep",0)){play->end(end);keep(*play);}
    play.reset();
}
const PlayWriter* livePlay(int& n,size_t& ready){n=number;ready=liveReady;return live.get();}
void keepPlays(const wchar_t* profile){home=profile;}
fs::path playFolder(){
    if(const auto other=settingText("link.plays","");!other.empty())return fs::path(std::u8string(other.begin(),other.end()));
    return home/L"plays";
}
bool readPlay(const fs::path& file,PlayReader& out){
    std::ifstream in(file,std::ios::binary);
    std::vector<char> all(1u<<20);
    in.read(all.data(),std::streamsize(all.size()));                   // none is as large as that
    out=PlayReader();
    out.feed(all.data(),size_t(in.gcount()));
    if(out.state()==PlayReader::WAITING||(out.state()==PlayReader::DAMAGED&&!out.head().chart))return false;
    out.close();
    return true;
}
std::vector<KeptPlay> keptPlays(){
    std::vector<KeptPlay> out;
    std::error_code e;
    for(auto& f:fs::directory_iterator(playFolder(),e)){
        if(f.path().extension()!=".gcplay")continue;
        PlayReader r;
        if(readPlay(f.path(),r)&&r.state()==PlayReader::ENDED)out.push_back({f.path(),r.head(),r.end()});
    }
    std::sort(out.begin(),out.end(),[](auto& a,auto& b){return a.head.when!=b.head.when?a.head.when>b.head.when:a.file>b.file;});
    return out;
}
void traceFrame(unsigned held){
    if(!trace_){
        const auto file=settingText("link.trace","");
        if(file.empty())return;
        trace_=_fsopen(file.c_str(),"wb",_SH_DENYWR);
        if(!trace_)return;
    }
    // Song and difficulty, frame, what is held for the next one, a sum of the results of all notes, then judge and score.
    std::vector<char> marks;
    trace::marks(marks,*Tune()->judges[0]);
    const unsigned first[]={unsigned(Options()->stageId*4+Options()->difficulty),unsigned(Tune()->frame),held,playSum(marks.data(),marks.size())};
    fwrite(first,sizeof first,1,trace_);
    const auto& s=state();
    fwrite(s.data(),s.size(),1,trace_);
    fflush(trace_);
}
}
