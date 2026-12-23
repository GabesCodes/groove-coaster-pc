/**
 * @file
 * Our own log of how a song goes, and a developers' function that does nothing.
 */
#include "flow.hpp"
#include "../../decomp/src/tune.h"
#include "../../decomp/src/text.h"
void GWTextFont::Load(){}
namespace flow {
/**
 * Writes step, frame, time, score and place of the music to the log, at every new step and every 300 frames.
 *
 * For `GC471_TRACE`. It compares the clock with the music, to see whether they drift apart.
 */
void traceTune();
void traceTune(){
    auto* t=Tune();
    static int last=-1;
    if(!t||(t->step_==last&&t->frame%300))return;
    last=t->step_;
    static unsigned long began=0;          // by the clock, to see frames and music drift
    if(t->frame<=1)began=timeGetTime();
    note("Tune step %d frame %d time %.0f of %.1f s, score %.0f, clock %lu, music %d",t->step_,t->frame,t->time,t->stage?t->stage->duration:0.f,
         t->Score(0)?t->Score(0)->Base():0.f,timeGetTime()-began,GuideVoice()->IsPlaying(SOUND_MUSIC)?GuideVoice()->Position(SOUND_MUSIC):-1);
}
}
