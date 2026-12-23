/**
 * @file
 * The whole program after booting: notice, attract loop, start screen and a player's game, over and over.
 *
 * See @ref guide_game "From startup to game over".
 */
#pragma once
#include "flow.h"
#include "attract.h"

/** CGameTotalTask::phase, which part of the program runs. 0 after CGameTotalTask::Close(). */
enum TotalPhase {
    PHASE_NOTICE = 1,              ///< CNoticeTask, only once after the program has started.
    PHASE_DEMO,                    ///< CDemoLoopTask, while nobody plays.
    PHASE_START,                   ///< CStartTask, button and card.
    PHASE_GAME                     ///< CGameTask, a player's game.
};

/**
 * CStartTask::result, the two answers that start a game. Any other answer goes back to the attract loop.
 *
 * The two names are the wrong way round. `start.h` has the right ones: 2 is a guest, 3 is a card. It does no harm,
 * because the outer loop treats both the same.
 */
enum StartResult {
    START_GAME = 2,                ///< A guest plays. The same as `START_GUEST`.
    START_GAME_WITHOUT_CARD = 3    ///< Somebody plays with a card. The same as `START_CARD`.
};

// Screens that are not decompiled yet, or that belong to others. Only size, constructor and result matter here.

/** The start screen: button, card and name. 296 bytes. The whole class is in `start.h`. */
class CStartTask : public CSeqTaskBase {
public:
    /** Makes the screen, see `start.cpp`. */
    // EXTERN: GC471 0x005a4010
    CStartTask();
    /** The task's state, `TASK_ENDING` when the answer can be read. */
    // EXTERN: GC471 0x0041b2c0
    int State() { return state; }
    /** How the start screen ended, a #StartResult or something else for the attract loop. */
    // EXTERN: GC471 0x0042a440
    int Result();

    char rest[0x80];               ///< Its other fields, see `start.h`.
    int result;                    ///< +124 Answer for Result().
};

/**
 * The outer loop of the program. 184 bytes.
 *
 * The main step of the program starts it once everything is loaded. It starts the screens of #TotalPhase one after
 * the other and never ends by itself. It also owns the tasks for the menu music and the navigator's voice.
 */
class CGameTotalTask : public CSeqTaskBase {
public:
    /** Makes the task. From now on GameTotalExists() is true. */
    CGameTotalTask();
    /** From now on GameTotalExists() is false. */
    virtual ~CGameTotalTask();
    /** Begins with #PHASE_NOTICE and starts CStageBgmTask and CVoiceTask. */
    virtual void Init();
    /**
     * Runs the current phase: starts its screen, waits until the screen is gone, chooses the next phase.
     *
     * The start screen's answer is read in the one frame in which that screen is ending.
     * @effects Asks every frame whether the network is there. While a player is at the machine a lost connection is
     *          not taken up again, see CGameData::CheckNetwork(). Sets the volumes at the start screen, tells the
     *          operator's statistics when a game begins and ends, and stops the card reader after a game.
     */
    virtual void Update();
    /** Draws nothing of its own. */
    virtual void Draw();
    /** Ends the tasks for music and voice. */
    virtual void Term();
    /** Waits also until the menu music is not loading and the voice is silent. */
    virtual int NoChildren();
    /** Stops the loop, then closes the children too. */
    virtual void Close();

    int phase;                     ///< +A4 A #TotalPhase. 0 after Close(), which does nothing.
    int step;                      ///< +A8 1 starts the screen, 3 waits for it, 99 goes on.
    int startResult;               ///< +AC Answer of the last start screen, a #StartResult or another value. Unset
                                   ///< before the first one.
    CStageBgmTask* music;          ///< +B0 Previews in the song list. Owned, ended by Term().
    CVoiceTask* voice;             ///< +B4 The navigator's voice. Owned, ended by Term().
};
/** Whether a CGameTotalTask exists. Asked by the main step of the original, which is not decompiled. */
bool GameTotalExists();
