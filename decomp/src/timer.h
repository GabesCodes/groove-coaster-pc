/**
 * @file
 * The clock of the program: how long the last frame took.
 *
 * Countdowns, fades and the waits of the scripts use it. The song does not: it counts frames.
 */
#pragma once
#include <windows.h>

/** Measures the length of each frame. 28 bytes. There is one, see AppTimer(). */
class CAppTimerSystem {
public:
    /** Sets Windows' timer to its finest step, usually 1 ms, and starts the clock. */
    CAppTimerSystem() throw();
    /** Gives Windows' timer its normal step back. */
    virtual ~CAppTimerSystem();
    /** Starts the clock again, with a last frame of 0 seconds. Called by the constructor. */
    void Restart();
    /** Measures the frame that has just ended. Called by CLoopFirstTask::Update(), the first task of every frame. */
    void Tick();
    /** Length of the last frame in seconds, normally about 0.017. */
    float Seconds();

    TIMECAPS caps;                 ///< +04 Finest and coarsest step of Windows' timer, in ms.
    unsigned start;                ///< +0C When Restart() was called, in ms of `timeGetTime()`. Nothing in the
                                   ///< decompiled source reads it.
    unsigned now;                  ///< +10 When the last Tick() was, in the same ms.
    unsigned last;                 ///< +14 When the Tick() before that was.
    float seconds;                 ///< +18 Time from #last to #now in seconds.
};
/** The program's clock. Made by the first call. */
// EXTERN: GC471 0x00404580
CAppTimerSystem* AppTimer();
