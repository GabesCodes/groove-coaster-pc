/**
 * @file
 * Measures every frame, see `pace.hpp`.
 */
#include "../flow/flow.hpp"
#include "../../decomp/src/tune.h"
#include "pace.hpp"
#include "store.hpp"
#include <algorithm>
#include <atomic>
#include <thread>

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
} totals[3];                       ///< In menus, in songs, and of these only the frames in which the song runs.
/** A finished part of this frame. */
struct Part {const char* name;double ms;};
std::vector<Part> parts;           ///< The parts of this frame.
long long rate=0,                  ///< Ticks of the clock in a second.
    begun=0,                       ///< When the frame began.
    last=0;                        ///< When the last part ended.
int lines=0;                       ///< Lines in the log so far.
long long read_=0;                 ///< When the switches were read in this frame. 0 once a picture with it was shown.
std::vector<float> ways;           ///< Milliseconds from there to the first picture of the frame, in songs.
/** The clock. */
long long clock(){LARGE_INTEGER t;QueryPerformanceCounter(&t);return t.QuadPart;}
/** Milliseconds between two times of the clock. */
double ms(long long from,long long to){return double(to-from)*1000/double(rate);}
/**
 * Looks over the game's shoulder while a frame hangs, with the setting `pace.stack=1`. Only for tests.
 *
 * A thread of its own stops the game for a moment, copies the addresses on its stack and lets it go on. The game writes
 * them to the log when the frame is over. Nothing else may happen while it stands still, it could hold any lock.
 */
struct Watcher {
    static constexpr int kLooks=4, ///< So many looks at one frame at most.
        kDeep=6000;                ///< Values of the stack that are copied.
    std::atomic<long long> since=0;///< When the frame began. 0 while the game waits for the next one.
    std::atomic<int> looks=0;      ///< Finished looks at this frame.
    double when[kLooks]{};         ///< Milliseconds into the frame.
    DWORD stack[kLooks][kDeep+1]{},///< Where the game was, then its stack.
        size[kLooks]{},            ///< Values in it.
        top=0;                     ///< End of the stack's memory.
    HANDLE game=nullptr;           ///< The thread of the game.
    std::jthread thread;           ///< The one that looks.
    /** Begins, on the thread of the game. */
    void start(){
        DuplicateHandle(GetCurrentProcess(),GetCurrentThread(),GetCurrentProcess(),&game,0,FALSE,DUPLICATE_SAME_ACCESS);
        top=DWORD(reinterpret_cast<NT_TIB*>(NtCurrentTeb())->StackBase);
        thread=std::jthread([this](std::stop_token end){while(!end.stop_requested()){Sleep(5);look();}});
    }
    /** One look, if the frame hangs: after 60 ms and then every 200. */
    void look(){
        const long long from=since;
        const int n=looks;
        if(!from||n>=kLooks||ms(from,clock())<60+200*n)return;
        CONTEXT c{};
        c.ContextFlags=CONTEXT_CONTROL;
        if(SuspendThread(game)==DWORD(-1))return;
        const bool same=since==from&&GetThreadContext(game,&c);
        if(same){
            size[n]=(std::min)(DWORD(kDeep),(top-c.Esp)/4);
            stack[n][0]=c.Eip;
            memcpy(stack[n]+1,reinterpret_cast<void*>(c.Esp),size[n]*4);
            when[n]=ms(from,clock());
            looks=n+1;
        }
        ResumeThread(game);
    }
    /** Writes the looks to the log: every address on the stack that follows a call, as module and offset. */
    void tell(){
        for(int i=0;i<looks;++i){
            std::string text;
            int found=0;
            for(DWORD k=0;k<=size[i]&&found<60;++k){
                const DWORD at=stack[i][k];
                HMODULE m=nullptr;
                MEMORY_BASIC_INFORMATION page{};
                if(at<0x10000||!VirtualQuery(reinterpret_cast<void*>(at),&page,sizeof page)||page.Type!=MEM_IMAGE||
                   !(page.Protect&(PAGE_EXECUTE|PAGE_EXECUTE_READ|PAGE_EXECUTE_READWRITE|PAGE_EXECUTE_WRITECOPY)))continue;
                const auto* b=reinterpret_cast<const BYTE*>(at);
                if(k&&(at-DWORD(page.BaseAddress)<7||(b[-5]!=0xe8&&b[-2]!=0xff&&b[-3]!=0xff&&b[-6]!=0xff&&b[-7]!=0xff)))continue;
                if(!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                       reinterpret_cast<LPCSTR>(at),&m))continue;
                char file[MAX_PATH]{},one[MAX_PATH+16];
                GetModuleFileNameA(m,file,sizeof file);
                const char* name=strrchr(file,'\\');
                sprintf_s(one," %s+%x",name?name+1:file,at-DWORD(m));
                text+=one;
                ++found;
            }
            flow::note("  after %.0f ms:%s",when[i],text.c_str());
        }
    }
};
std::unique_ptr<Watcher> watcher;  ///< Only with the setting.
}
void paceBegin(){
    if(!rate){LARGE_INTEGER f;QueryPerformanceFrequency(&f);rate=f.QuadPart;if(setting("pace.stack",0)){watcher=std::make_unique<Watcher>();watcher->start();}}
    parts.clear();
    begun=last=clock();
    if(watcher){watcher->looks=0;watcher->since=begun;}
}
void paceMark(const char* part){const auto t=clock();parts.push_back({part,ms(last,t)});last=t;if(!strcmp(part,"devices"))read_=t;}
/** Whether a song runs in this frame, and not only its loading or its introduction. */
static bool plays(){return flow::hasTask("CGameMainTask")&&Tune()->Step()==STEP_PLAY;}
void pacePicture(){
    if(!read_||!plays()||ways.size()>100000)return;
    ways.push_back(float(ms(read_,clock())));
    read_=0;
}
void paceEnd(){
    if(watcher)watcher->since=0;
    const double all=ms(begun,last);
    const bool song=flow::hasTask("CGameMainTask");
    auto& t=totals[song];
    ++t.frames;
    t.slow+=all>kFrame;
    t.bad+=all>kBad;
    if(all>t.worst)t.worst=all;
    if(song&&plays()){auto& p=totals[2];++p.frames;p.slow+=all>kFrame;p.bad+=all>kBad;p.worst=std::max(p.worst,all);}
    if(all<=kBad||++lines>kLines)return;
    SYSTEMTIME at;
    GetLocalTime(&at);             // to compare it with other programs
    const char* where="starting";
    for(auto* task:{"CNoticeTask","CTitleTask","CStartTask","CCustomTask","CSelectGameTask","CSelectMusicTask","CDifficultyTask","CGameMainTask",
                    "CResultTask","CRewardTask","CGameOverTask"})if(flow::hasTask(task))where=task;
    std::string text;
    char one[64];
    for(auto& p:parts)if(p.ms>=1){sprintf_s(one,", %s %.0f",p.name,p.ms);text+=one;}
    sprintf_s(one,", at %02d:%02d:%02d.%03d",at.wHour,at.wMinute,at.wSecond,at.wMilliseconds);
    text+=one;
    if(song)flow::note("Slow frame: %.0f ms in song %d, frame %d of it%s",all,Options()->stageId,Tune()->frame,text.c_str());
    else flow::note("Slow frame: %.0f ms in %s%s",all,where,text.c_str());
    if(watcher)watcher->tell();
}
void paceTotals(){
    watcher.reset();
    for(int i=0;i<2;++i)if(totals[i].frames)
        flow::note("Pace in %s: %d frames, %d took longer than %.1f ms, %d longer than %.0f ms, the longest %.0f ms",i?"songs":"menus",
                   totals[i].frames,totals[i].slow,kFrame,totals[i].bad,kBad,totals[i].worst);
    if(const auto& t=totals[2];t.frames)flow::note("Pace while a song runs: %d frames, %d took longer than %.1f ms, the longest %.1f ms",t.frames,t.slow,kFrame,t.worst);
    if(ways.size()<100)return;
    std::sort(ways.begin(),ways.end());
    double all=0;
    for(const float w:ways)all+=w;
    flow::note("From the buttons to the picture: %.2f ms on average, half below %.2f, 99 of 100 below %.2f, %.1f at most",all/double(ways.size()),ways[ways.size()/2],ways[ways.size()*99/100],ways.back());
}
}
