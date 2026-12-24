/**
 * @file
 * Measures every frame, see `pace.hpp`.
 */
#include "../flow/flow.hpp"
#include "../../decomp/src/flow.h"
#include "../../decomp/src/view.h"
#include "pace.hpp"

namespace pc {
namespace {
constexpr double kFrame=1000./60,  ///< Milliseconds of a frame. A longer one can be seen.
    kBad=2*kFrame+1;               ///< From here on the log tells about it.
constexpr int kLines=300;          ///< So many lines at most.
/** What was measured in one kind of place. */
struct Total {
    int frames=0,                  ///< Frames in all.
        slow=0,                    ///< Those longer than #kFrame.
        bad=0;                     ///< Those longer than #kBad.
    double worst=0;                ///< The longest one in milliseconds.
} totals[2];                       ///< In menus, in songs.
/** A finished part of this frame. */
struct Part {const char* name;double ms;};
std::vector<Part> parts;           ///< The parts of this frame.
long long rate=0,                  ///< Ticks of the clock in a second.
    begun=0,                       ///< When the frame began.
    last=0;                        ///< When the last part ended.
int lines=0;                       ///< Lines in the log so far.
/** The clock. */
long long clock(){LARGE_INTEGER t;QueryPerformanceCounter(&t);return t.QuadPart;}
/** Milliseconds between two times of the clock. */
double ms(long long from,long long to){return double(to-from)*1000/double(rate);}
}
void paceBegin(){
    if(!rate){LARGE_INTEGER f;QueryPerformanceFrequency(&f);rate=f.QuadPart;}
    parts.clear();
    begun=last=clock();
}
void paceMark(const char* part){const auto t=clock();parts.push_back({part,ms(last,t)});last=t;}
void paceEnd(){
    const double all=ms(begun,last);
    const bool song=flow::hasTask("CGameMainTask");
    auto& t=totals[song];
    ++t.frames;
    t.slow+=all>kFrame;
    t.bad+=all>kBad;
    if(all>t.worst)t.worst=all;
    if(all<=kBad||++lines>kLines)return;
    const char* where="starting";
    for(auto* task:{"CNoticeTask","CTitleTask","CStartTask","CCustomTask","CSelectGameTask","CSelectMusicTask","CDifficultyTask","CGameMainTask",
                    "CResultTask","CRewardTask","CGameOverTask"})if(flow::hasTask(task))where=task;
    std::string text;
    char one[64];
    for(auto& p:parts)if(p.ms>=1){sprintf_s(one,", %s %.0f",p.name,p.ms);text+=one;}
    if(song)flow::note("Slow frame: %.0f ms in song %d, frame %d of it%s",all,Options()->stageId,Tune()->frame,text.c_str());
    else flow::note("Slow frame: %.0f ms in %s%s",all,where,text.c_str());
}
void paceTotals(){
    for(int i=0;i<2;++i)if(totals[i].frames)
        flow::note("Pace in %s: %d frames, %d took longer than %.1f ms, %d longer than %.0f ms, the longest %.0f ms",i?"songs":"menus",
                   totals[i].frames,totals[i].slow,kFrame,totals[i].bad,kBad,totals[i].worst);
}
}
