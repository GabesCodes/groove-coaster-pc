/**
 * @file
 * The running song as a screen of the game.
 */
#pragma once
#include "task.h"
#include "common2d.h"

/** More states of CGameMainTask, next to `TASK_LOADED` and `TASK_RUNNING`. */
enum {
    SONG_TUTORIAL = 4,             ///< Waits until the pages of the tutorial are loaded.
    SONG_BEGIN = 5,                ///< Starts CTuneGameManager.
    SONG_LOADING = 6               ///< Song loads and shows its introduction, up to the first frame of play.
};

/**
 * The screen in which a song is played. 172 bytes.
 *
 * CGameTask starts it. All work is done by CTuneGameManager, which outlives this task. The song to play is in
 * CGameData::stageId and the fields next to it. The attract loop's demo uses CDemoPlayTask instead.
 */
class CGameMainTask : public CSeqTaskBase {
public:
    /** Makes the task. From now on TextCovered() is true. */
    CGameMainTask();
    /** From now on TextCovered() is false. */
    virtual ~CGameMainTask();
    /** Prepares the task. The song starts in Update(). */
    virtual void Init();
    /**
     * Starts the song, then runs it one frame at a time until CTuneGameManager is done.
     *
     * For the tutorial it first loads the pages with CTutorial2DTask.
     */
    virtual void Update();
    /** Queues the song's picture. */
    virtual void Draw();
    /** Frees everything the song has loaded, and ends the tutorial's pages. */
    virtual void Term();
    /** Keeps running the song's loader until it can be stopped, and waits for the tutorial's pages. */
    virtual int NoChildren();
    /** Nothing beyond the common part. */
    virtual void Close();

private:
    /**
     * Developers' menu to start any song. True once a song is chosen.
     *
     * Not decompiled. Our program does not have it and never asks, because `pickByHand` stays false.
     */
    // EXTERN: GC471 0x0060e450
    static bool PickByHand();

public:
    CTutorial2DTask* tutorial;     ///< +A4 Pages of the tutorial, owned. NULL for every other song.
    bool unknownA8;                ///< Unknown. Init() sets false, and nothing in the decompiled source sets true.

    /** The value of #unknownA8. CGameTask::Update() asks for it and does nothing with the answer. */
    // EXTERN: GC471 0x0042a2e0
    bool UnknownA8() { return unknownA8; }
};
