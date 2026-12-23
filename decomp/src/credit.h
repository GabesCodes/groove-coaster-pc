/**
 * @file
 * One credit: from the card's rewards to the game over screen.
 *
 * CGameTask starts one child task per screen and decides from what it finds afterwards which screen comes next. The
 * @ref guide_game "guide" shows the order in which a player meets them.
 */
#pragma once
#include "task.h"
#include "flow.h"
#include "trophy.h"
#include "reward.h"
#include "gametask.h"
#include "difficulty.h"
#include "selectmusic.h"
#include "gameover.h"
#include "custom.h"

/**
 * CGameTask::credit, where the credit is.
 *
 * Every screen before the song list has a step in front of it that starts the menu music. The numbers matter: such a
 * step goes on by adding 1. A screen that follows another one directly is entered without its music step.
 */
enum CreditState {
    CREDIT_START = 1,              ///< Sets up the motors, then looks for rewards on the card.
    CREDIT_MUSIC_STAMP,            ///< 2: menu music, then #CREDIT_STAMP.
    CREDIT_STAMP,                  ///< 3: CStampTask.
    CREDIT_MUSIC_EVENT_REWARD,     ///< 4: menu music, then #CREDIT_EVENT_REWARD.
    CREDIT_EVENT_REWARD,           ///< 5: CEventRewardTask with what was waiting on the card.
    CREDIT_MUSIC_TROPHY_REWARD,    ///< 6: menu music, then #CREDIT_TROPHY_REWARD.
    CREDIT_TROPHY_REWARD,          ///< 7: CTrophyRewardTask.
    CREDIT_MUSIC_CUSTOM,           ///< 8: menu music, then #CREDIT_CUSTOM.
    CREDIT_CUSTOM,                 ///< 9: CCustomTask.
    CREDIT_MUSIC_SELECT_GAME,      ///< 10: menu music, then #CREDIT_SELECT_GAME. Only after a tutorial.
    CREDIT_SELECT_GAME,            ///< 11: CSelectGameTask, the kind of game.
    CREDIT_MATCHING,               ///< 12: CMatchingTask, for linked and event games.
    CREDIT_REGULATION,             ///< 13: CEventRegulationTask, for both kinds of event.
    CREDIT_CHOOSE_GAME,            ///< 14: tells the network which kind of game it is, builds the song list and
                                   ///< sets the number of songs.
    CREDIT_JOIN,                   ///< 15: waits for linked machines before the next song. Alone it goes on at once.
    CREDIT_SELECT_MUSIC,           ///< 16: CSelectMusicTask, the song list.
    CREDIT_DIFFICULTY,             ///< 17: CDifficultyTask, difficulty and song settings.
    CREDIT_SONG,                   ///< 18: CGameMainTask, the song. A tutorial comes here directly.
    CREDIT_MUSIC_RESULT,           ///< 19: result music, then #CREDIT_RESULT.
    CREDIT_RESULT,                 ///< 20: the result screen for this kind of game. Uses up one song.
    CREDIT_EVENT_REWARD_AFTER,     ///< 21: CEventRewardTask with what this game earned.
    CREDIT_REWARD,                 ///< 22: CRewardTask.
    CREDIT_UNLOCK_REWARD,          ///< 23: CUnlockRewardTask.
    CREDIT_GAME_OVER,              ///< 24: CGameOverTask.
    CREDIT_END                     ///< 25: waits until no child is left, then closes the task.
};

/** CGameTask::step and CGameTotalTask::step. The value 2 is not used. */
enum {
    STEP_BEGIN = 1,                ///< Starts the screen, the music or the request.
    STEP_WAIT = 3                  ///< Waits until it is over, then chooses what comes next.
};

/** Task ids of the screens. The names are the ones the original gives to the engine. */
enum CreditChild {
    ID_STAMP = 601,                ///< CStampTask.
    ID_EVENT_REWARD = 602,         ///< CEventRewardTask, before and after the game.
    ID_TROPHY_REWARD = 603,        ///< CTrophyRewardTask.
    ID_CUSTOM = 604,               ///< CCustomTask.
    ID_SELECT_GAME = 605,          ///< CSelectGameTask.
    ID_MATCHING = 606,             ///< CMatchingTask.
    ID_EVENT_REGULATION = 607,     ///< CEventRegulationTask.
    ID_SELECT_MUSIC = 608,         ///< CSelectMusicTask.
    ID_DIFFICULTY = 609,           ///< CDifficultyTask.
    ID_GAME_MAIN = 610,            ///< CGameMainTask.
    ID_RESULT = 611,               ///< CResultTask, CResultLocalTask or CResultEventSoloTask.
    ID_REWARD = 612,               ///< CRewardTask.
    ID_GAME_OVER = 613,            ///< CGameOverTask.
    ID_UNLOCK_REWARD = 617         ///< CUnlockRewardTask. 614 to 616 belong to music, voice and tutorial.
};

/**
 * One credit, from the start screen to game over. 172 bytes.
 *
 * CGameTotalTask starts it and waits until it is gone. It has no movie and no script of its own: Update() is one
 * state machine over #CreditState. Each state begins with #STEP_BEGIN and ends in #STEP_WAIT.
 */
class CGameTask : public CSeqTaskBase {
public:
    /** Makes the task. Init() sets the first state. */
    CGameTask();
    /** Does nothing of its own. */
    virtual ~CGameTask();
    /** Begins with #CREDIT_START. */
    virtual void Init();
    /**
     * Runs the current state, one step per frame.
     *
     * - **Rewards** come first, but only with a card and without the machine's setting ScoreRule::alternate: stamps,
     *   event rewards, trophy rewards. Each one is skipped if there is nothing to show.
     * - **#CREDIT_CHOOSE_GAME** waits for the network's answer. Then it notes in CGameData what the player had
     *   reached before this game, sets up CGameData::players, and grants the songs: ScoreRule::stages for a solo
     *   game, 3 for an event, the room's number for linked machines.
     * - **After each result** one song is used up. While some are left, the next one follows. After that come the
     *   rewards with a card, or game over at once for a guest.
     * - **The tutorial** uses up no song and leads back to the kind of game. Its song is the first one of kind 5, 6
     *   or 7, by Region().
     *
     * @effects Writes CGameData, the players' names and looks, and for an event the regions the player has met.
     *          Starts and stops the menu music. During a song the input also takes a stick that springs back,
     *          see CInputManager::GuardOff().
     */
    virtual void Update();
    /** Draws nothing of its own. */
    virtual void Draw();
    /** Forgets all choices of the game with CGameData::Reset(). */
    virtual void Term();
    /** Adds nothing to the common check. */
    virtual int NoChildren();
    /** Stops the state machine, then closes the children too. */
    virtual void Close();

    int credit;                    ///< +A4 A #CreditState. 0 after Close(), which does nothing.
    int step;                      ///< +A8 #STEP_BEGIN or #STEP_WAIT.
};

// Screens that are not decompiled, or that belong to others. Only their size and constructor matter here.

/** The stamp card, which the server keeps. 292 bytes. Our program replaces it: the screen ends at once. */
class CStampTask : public CSeqTaskBase {
public:
    /** Makes the screen. */
    // EXTERN: GC471 0x005a7cc0
    CStampTask();
    char rest[0x80];               ///< Not decompiled.
};
/**
 * Rewards of an event, given out by the server. 300 bytes.
 *
 * Shown before a game with what was waiting on the card, and after an event game with what it earned. Our program
 * replaces it: the screen ends at once.
 */
class CEventRewardTask : public CSeqTaskBase {
public:
    /** Makes the screen. */
    // EXTERN: GC471 0x005ba530
    CEventRewardTask();
    /** Shows what this game earned, instead of what was waiting on the card. Called by CGameTask::Update(). */
    // EXTERN: GC471 0x0042a2c0
    void SetAfterGame();

    bool afterGame;                ///< +A4 Set by SetAfterGame(). Read only by code that is not decompiled.
    char rest[0x87];               ///< Not decompiled.
};
/** Finds opponents for a linked game or an event. 296 bytes. Our program replaces it: the screen ends at once. */
class CMatchingTask : public CSeqTaskBase {
public:
    /** Makes the screen. LinkSetup::OpenLocal() or LinkSetup::OpenOnline() has been called before. */
    // EXTERN: GC471 0x005b83d0
    CMatchingTask();
    char rest[0x84];               ///< Not decompiled.
};
/** The rules of an event. 184 bytes. Our program replaces it: the screen ends at once. */
class CEventRegulationTask : public CSeqTaskBase {
public:
    /** Makes the screen. */
    // EXTERN: GC471 0x005bb6a0
    CEventRegulationTask();
    char rest[0x14];               ///< Not decompiled.
};
/**
 * The result of a song with several players, linked or in an event. 296 bytes.
 *
 * Our program replaces it: the screen ends at once.
 */
class CResultLocalTask : public CSeqTaskBase {
public:
    /** Makes the screen. */
    // EXTERN: GC471 0x00606af0
    CResultLocalTask();
    char rest[0x84];               ///< Not decompiled.
};
/** The result of a song in an event played alone. 296 bytes. Our program replaces it: the screen ends at once. */
class CResultEventSoloTask : public CSeqTaskBase {
public:
    /** Makes the screen. */
    // EXTERN: GC471 0x0060acb0
    CResultEventSoloTask();
    char rest[0x84];               ///< Not decompiled.
};
/** Songs unlocked in the server's shop. 296 bytes. Our program replaces it: the screen ends at once. */
class CUnlockRewardTask : public CSeqTaskBase {
public:
    /** Makes the screen. */
    // EXTERN: GC471 0x005f7920
    CUnlockRewardTask();
    char rest[0x84];               ///< Not decompiled.
};
/** The screen for the kind of game. 300 bytes. The whole class is in `selectgame.h`. */
class CSelectGameTask : public CSeqTaskBase {
public:
    /** Makes the screen, see `selectgame.cpp`. */
    // EXTERN: GC471 0x005b4080
    CSelectGameTask();
    char rest[0x88];               ///< Its fields, see `selectgame.h`.
};
