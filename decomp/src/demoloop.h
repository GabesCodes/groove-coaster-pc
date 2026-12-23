/**
 * @file
 * The attract loop, which shows one screen after the other until a player starts, and the first and last task of
 * every frame.
 */
#pragma once
#include "flow.h"

/**
 * What the machine does while nobody plays. 172 bytes.
 *
 * CGameTotalTask starts it and goes on to the start screen once it is gone. Its script has no movie: it starts the
 * screens of #AttractScreen as children, waits for each one and begins again.
 */
class CDemoLoopTask : public CSeqTaskBase {
public:
    /** Makes the task, without an announcement. */
    CDemoLoopTask();
    /** Takes the network's announcement off the screen. */
    virtual ~CDemoLoopTask();
    /**
     * Remembers the coins and sets the volumes of the attract loop.
     *
     * The operator sets these as a part of the game's volumes: ScoreRule::unknown30, percent. Entry 1 is music, 2 is
     * effects and voice, and 3 is how much of both the attract loop gets.
     */
    virtual void Init();
    /**
     * Starts the script, then watches for a player.
     *
     * The loop ends with the sound `SE_TITLE` when
     * - the button of a booster is pressed, or credits or coins have changed, and CCoin::CanStart() allows a game, or
     * - a card was read. That needs the network and opening hours, but no credit: the start screen asks for it.
     */
    virtual void Update();
    /** Draws nothing of its own. */
    virtual void Draw();
    /** Nothing beyond the common part. */
    virtual void Term();
    /** Nothing beyond the common part. */
    virtual void Close();

    int credits;                   ///< +A4 Credits at the last frame.
    int coins;                     ///< +A8 Coins towards the next credit at the last frame.
};

/** The first task of every frame, priority 100. Moves the clock on. 40 bytes. */
class CLoopFirstTask : public gw::GWTask {
public:
    /** Does nothing. */
    CLoopFirstTask();
    /** Does nothing. */
    virtual ~CLoopFirstTask();
    /** Does nothing. */
    virtual void Init();
    /** Measures the length of the last frame, see CAppTimerSystem::Tick(). */
    virtual void Update();
    /** Does nothing. */
    virtual void Draw();
    /** Does nothing. */
    virtual void Term();
};
class FrameStates;
/** The last task of every frame, priority 2000. Runs the sound and draws what all others have queued. 44 bytes. */
class CLoopLastTask : public gw::GWTask {
public:
    /** Does nothing. Init() makes #states. */
    CLoopLastTask();
    /** Does nothing. Term() lets go of #states. */
    virtual ~CLoopLastTask();
    /**
     * Makes the render states for 2D drawing.
     *
     * No depth test, no depth writing, no culling, normal mixing by alpha, and points with alpha 0 are left out.
     */
    virtual void Init();
    /** Updates the sound once per frame, after every other task. */
    virtual void Update();
    /**
     * Sorts what the tasks have queued by depth and draws it.
     *
     * It adds #states at depth 100 first. Smaller depths are drawn first, so every frame begins with these states,
     * although they are queued last. Our program ignores them and sets the same ones before each drawing.
     */
    virtual void Draw();
    /** Releases #states. */
    virtual void Term();

    FrameStates* states;           ///< +28 Render states every frame begins with. Owned, released by Term().
};
