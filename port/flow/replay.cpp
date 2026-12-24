/**
 * @file
 * The test `--replay LIST FOLDER`: plays charts in the running game with the input of plays that `trace_judge` has
 * recorded, and records what the game's own judge and score do on every frame.
 *
 * `decomp/tests/test_whole.py` then gives the same notes and input to the original code and compares. The files it
 * reads and writes have the same layout, 4 bytes a number: a mark, song, level, item, whether an item changed the
 * notes, the tempos, the notes, the number of frames, the state before the first frame, input and state of each frame.
 * What it writes has the results of all notes at the end.
 */
#include "flow.hpp"
/** Opens the private fields of the judge to this file. */
#define private public
#include "../../decomp/src/tune.h"
#undef private
#include "../../decomp/src/input.h"
#include "../../decomp/tests/judge_state.hpp"
#include <filesystem>
#include <fstream>
#include <map>

namespace flow {
namespace {
/** A recorded play. */
struct Play {
    int song=0,                    ///< Song id.
        level=0,                   ///< Difficulty, 0 to 3.
        item=0;                    ///< Item in play, id. 0 for none.
    std::vector<int> input;        ///< What the boosters hold in each frame, as for pressForTest(). Empty if the file
                                   ///< could not be read.
    std::string name;              ///< Name of the file, also for the result.
};
std::vector<Play> plays;           ///< All plays of the test. Empty without it.
size_t at=0;                       ///< The play that runs, an index of #plays.
std::vector<char> out;             ///< Its result so far. Empty before open().
size_t countAt=0;                  ///< Where in #out the number of frames goes.
int recorded=0,                    ///< Frames of this play that are in #out.
    last=0;                        ///< The song's frame that was recorded last.
std::string folder;                ///< Where the results go.
/**
 * Reads a recorded play. Notes and states in the file are skipped.
 * @param path  Path of the file.
 * @return The play. Without input if the file is missing. If it ends early, with the input up to there.
 */
Play load(const std::string& path){
    std::ifstream in(path,std::ios::binary);
    auto next=[&]{int v=0;in.read(reinterpret_cast<char*>(&v),4);return v;};
    Play p;
    next();p.song=next();p.level=next();p.item=next();next();
    in.seekg(8ll*next(),std::ios::cur);
    int lanes=next();
    while(lanes-->0)in.seekg(0x11Cll*next(),std::ios::cur);
    const int frames=next(),state=trace::stateSize;
    in.seekg(state,std::ios::cur);
    for(int f=0;f<frames&&in;++f){p.input.push_back(next());in.seekg(state,std::ios::cur);}
    if(!in&&!in.eof())p.input.clear();
    p.name=std::filesystem::path(path).filename().string();
    return p;
}
/**
 * Starts the song of a play, in the running game.
 * @param p  The play.
 */
void begin(const Play& p){
    auto* t=Tune();
    t->Free();
    Options()->stageId=p.song;
    Options()->difficulty=p.level;
    Options()->itemMode=p.item;
    t->Start();
    out.clear();recorded=0;last=0;
}
/** Writes what comes before the first frame of play, before anything is judged. */
void open(){
    auto* t=Tune();
    const auto& p=plays[at];
    trace::put(out,int(0x32474A47));trace::put(out,p.song);trace::put(out,p.level);trace::put(out,p.item);trace::put(out,int(t->stage->changed));
    trace::put(out,int(t->stage->tempoCount));
    for(int i=0;i<int(t->stage->tempoCount);++i){trace::put(out,int(t->stage->tempoTimes[i]));trace::put(out,int(t->stage->tempos[i]));}
    trace::notes(out,*t->judges[0]);
    countAt=out.size();
    trace::put(out,0);
    trace::state(out,*t->judges[0],*t->scores[0]);
}
/**
 * Writes the result of a play and starts the next.
 * @return False when there is none.
 */
bool finish(){
    auto* t=Tune();
    trace::marks(out,*t->judges[0]);
    memcpy(out.data()+countAt,&recorded,4);
    std::ofstream(folder+"/"+plays[at].name,std::ios::binary).write(out.data(),std::streamsize(out.size()));
    note("Replay: %s, %d frames",plays[at].name.c_str(),recorded);
    if(++at==plays.size())return false;
    begin(plays[at]);
    return true;
}
}
/**
 * Loads the plays for the test.
 * @param list  Text file with the path of a recorded play in each line.
 * @param to    Folder for the results. It must exist.
 */
void openReplay(const char* list,const char* to){
    std::ifstream in(list);
    for(std::string line;std::getline(in,line);)if(!line.empty())plays.push_back(load(line));
    folder=to;
}
/** Whether the test runs. */
bool replaying(){return !plays.empty();}
#ifdef PC_EDITION
/** The song begins again, see `port/pc/song.cpp`: the result of the play too. */
void replayAgain();
void replayAgain(){out.clear();recorded=0;last=0;}
/** Frames by which the player is late, as if he saw everything later. The judge has to be set to that. */
extern int replayLate;
int replayLate=0;
#endif
/**
 * What the boosters hold in the frame that is judged next, as for pressForTest(). 0 behind the end of the recording,
 * ~0 while no song runs.
 */
unsigned replayInput(){
    auto* t=Tune();
    if(!hasTask("CGameMainTask")||!t||t->step_!=STEP_PLAY||out.empty())return ~0u;
    const auto& p=plays[at];
#ifdef PC_EDITION
    if(t->frame+1<replayLate)return 0;
    const size_t f=size_t(t->frame)+1-size_t(replayLate);
#else
    const size_t f=size_t(t->frame)+1;
#endif
    return f<p.input.size()?unsigned(p.input[f]):0;
}
/** Records this frame. Once a frame, after the tasks. False at the end of the last play, or when a play goes wrong. */
bool replay(){
    auto* t=Tune();
    if(!hasTask("CGameMainTask"))return true;
    static bool started=false;
    if(!started){if(t->step_!=STEP_PLAY)return true;started=true;begin(plays[0]);return true;}
    if(t->step_==STEP_INTRO)t->step_=STEP_WAIT_START;
    if(t->step_!=STEP_PLAY){
        if(!out.empty()){fail("Replay: the song ended before its input");return false;}
        return true;
    }
    if(out.empty()){
        if(t->frame){fail("Replay: missed the start");return false;}
        open();
        return true;
    }
    if(t->frame!=last+1){fail("Replay: a frame was skipped");return false;}
    last=t->frame;
#ifdef PC_EDITION
    if(t->frame<=replayLate)return true;   // for the judge the song has not begun
#endif
    int held=0;                    // what the judge was given, after the game's own filter
    for(int b=0;b<10;++b)if(Inputs()->IsDown(0,b,t->frame))held|=1<<b;
    trace::put(out,held);
    trace::state(out,*t->judges[0],*t->scores[0]);
    ++recorded;
    // The song ends the play a moment before the recorded input does.
    const bool over=max(0.0f,(t->frame+2)*(1000.0f/60.0f)/1000.0f)>=t->stage->duration||t->endFrame>=0;
    return !over&&size_t(recorded+1)<plays[at].input.size()?true:finish();
}
}
