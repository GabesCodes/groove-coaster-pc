/**
 * @file
 * The result screen after a song, how a score becomes a rank and coins, and small things that several screens share.
 *
 * CGameTask starts CResultTask after a solo song. Linked and event games have result screens of their own, which our
 * program does not have. Class and function names are working names, except those of the tasks.
 *
 * The two grades of a score, used here and in `reward.cpp`:
 *
 * | Points | Rank | Goal | On the screen |
 * |---|---|---|---|
 * | 990,000 and up | 0 | 2 | S++ |
 * | 950,000 and up | 0 | 1 | S+ |
 * | 900,000 and up | 0 | 0 | S |
 * | 800,000 and up | 1 | 0 | A |
 * | 700,000 and up | 2 | 0 | B |
 * | 500,000 and up | 3 | 0 | C |
 * | 300,000 and up | 4 | 0 | D |
 * | less | 5 | 0 | E |
 * | never played | 6 | 0 | nothing |
 *
 * The goal is called a medal in PlayResult::medal and in the player's records.
 */
#pragma once
#include <stddef.h>
#include <string.h>
#include "game.h"
#include "input.h"
#include "sprite.h"
#include "resource.h"
#include "common2d.h"
#include "common3d.h"
#include "soundtasks.h"
#include "timer.h"
#include "selectmusic.h"

/** The kind of game, CGameData::controllers. The same values as #GameMode in `tune.h`, which also has the demo. */
enum {
    GAME_SOLO = 0,                 ///< One player on one cabinet.
    GAME_LINKED = 1,               ///< Against other cabinets in the same hall.
    GAME_EVENT = 3,                ///< An event game against others.
    GAME_EVENT_SOLO = 4,           ///< An event game alone.
    GAME_TUTORIAL = 5              ///< The tutorial. It has no result screen.
};

/**
 * Whether a navigator has the full set of spoken lines on this version of the game.
 *
 * Decides between the lines of #VOICE_NAVIGATOR and the few common ones of #VOICE_SYSTEM. The working name misleads:
 * NavigatorData::voice 1 means that the full set exists in Japan only, 2 that it exists in every version.
 * @param navigator  Id of the navigator.
 * @return True with the full set. False without it and for an unknown id.
 * @callers Greet(), SayResult(), SayNextSong(), NoNewExtra(), SayBegin(), ShowSongs() and other screens
 */
// EXTERN: GC471 0x005b6ae0
bool SpeaksAbroad(int navigator);

/**
 * Prepares Direct3D for DrawItem(): coordinates in screen pixels from the top left, and normal blending.
 *
 * Remembers the old states in global variables, so it cannot be nested. Every call needs an End2D(). Called by all
 * screens that draw items.
 */
// EXTERN: GC471 0x00566c20
void Begin2D();
/** Puts back the states that Begin2D() remembered. */
// EXTERN: GC471 0x00566ab0
void End2D();
/**
 * Draws the small picture of something a player can own.
 *
 * The picture is loaded when it is first drawn, and nothing shows until it is there.
 * @param item   Id. What it is an id of depends on `size`.
 * @param x      Center, in pixels.
 * @param y      Center, in pixels.
 * @param size   Which picture: 0 to 2 avatar, 3 and 4 item, 5 and 6 skin, 7 player title, 8 message, 9 and 10 tap
 *               sounds, 11 and 12 navigator. 4 is an icon of 32 x 32 pixels, 7 a plate of 256 x 32.
 * @param scale  1 draws at the picture's own size and without smoothing.
 * @param alpha  0 invisible to 1 solid.
 */
// EXTERN: GC471 0x00568580
void DrawItem(int item, float x, float y, int size, float scale, float alpha);

/**
 * The navigator who talks at the bottom of the menus, with the balloon. 136 bytes, working name.
 *
 * A second declaration of the class in `selectgame.h`, with only the functions that these screens call.
 */
class NavigatorWindow {
public:
    /**
     * Fades the window in, which takes 10 frames.
     * @param balloonOnly  True leaves out the navigator's figure.
     */
    // EXTERN: GC471 0x005b6080
    void Open(bool balloonOnly);
    /** Fades the window out while it sinks, which takes 10 frames. */
    // EXTERN: GC471 0x005b6050
    void Close();
    /** Has the window drawn in this frame, behind the movie of the screen. Called by the Draw() of each menu. */
    // EXTERN: GC471 0x005b77f0
    void QueueDraw();

    char unknown00[0x88];          ///< The fields. They are named in `selectgame.h`.
};
/** The one navigator window. It exists from the start of the program to its end. */
// EXTERN: GC471 0x005b6040
NavigatorWindow* Talker();

/**
 * The picture for a rank and a goal, as an index into the clips `jf_rs_x`, `e`, `d`, `c`, `b`, `a`, `s`, `ss`, `sss`.
 * @param rank  0 best to 5, 6 for never played, see RankOf().
 * @param goal  0 to 2, see GoalOf(). Any goal above 0 beats every rank.
 * @return 7 or 8 for a goal, 6 to 1 for the ranks 0 to 5, and 0 for anything else.
 * @callers SetupResult(), FillScreen()
 */
int BadgeOf(int rank, int goal);
/**
 * The rank for a score, see the table at the top of this file.
 * @param points  Whole score with both bonuses.
 * @return 0 best (900,000 and up) to 5 (under 300,000). Never 6.
 * @callers CTuneGameManager::Run()
 */
int RankOf(float points);
/**
 * Which of the goals above rank S a score reaches.
 * @param points  Whole score with both bonuses.
 * @return 2 from 990,000, 1 from 950,000, otherwise 0.
 * @callers CTuneGameManager::Run()
 */
int GoalOf(float points);
/**
 * The coins for one song.
 *
 * - 10, or 20 for a clear, 30 for NO MISS, 40 for FULL CHAIN, 50 for PERFECT.
 * - 10 for rank E to 60 for S, 70 for S+, 80 for S++.
 * - For a clear with an item that makes the song harder: 10 (MIRROR, NO WAY, REVERSE), 20 (HIDDEN, SUDDEN),
 *   30 (JUST, STEALTH), 40 (NOTHING, IMPOSSIBLE) or 50 (BREAK).
 * - Then double with GC BOOSTER and five times as much with MAX BOOSTER, also without a clear.
 * - Then three times as much in a game of one song and 1.5 times in a game of two, so that short games pay the same.
 * - Then the rate of the operator's campaign for this kind of game, usually 1. Fractions are dropped.
 * - Then `TestConfig::cheatCoins`, usually 1.
 * @param stages     Songs in this game.
 * @param clear      The song was cleared.
 * @param noMiss     Nothing was missed.
 * @param fullChain  NO MISS, and every AD-LIB was hit or the song has none.
 * @param perfect    The score is perfect.
 * @param rank       See RankOf().
 * @param goal       See GoalOf().
 * @param item       Id of the item used, 0 for none.
 * @return Coins, for PlayResult::reward.
 * @callers CTuneGameManager::Run()
 */
int RewardOf(int stages, bool clear, bool noMiss, bool fullChain, bool perfect, int rank, int goal, int item);

// Builders for script tables, in addition to those of selectmusic.h.
/**
 * Script command: run another table and come back.
 * @param to  The table. It must end with SeqReturn().
 * @return A row for a script table.
 */
inline SeqCommand SeqSub(SeqCommand* to) { return SeqMake(SEQ_SUB, to); }
/** Script command: go back to the row after the SeqSub() that led here. */
inline SeqCommand SeqReturn() { return SeqMake(SEQ_RETURN); }

/**
 * The result screen of one song. 296 bytes, original name.
 *
 * CGameTask::Update() makes one after every solo song. It shows the last PlayResult of the local player: counts,
 * score, rank, what is a new record, and pop-ups for a higher level limit or a newly opened Extra chart. The records
 * themselves are only updated as it closes, by SaveResult(). What it does is in the table `resultScript`.
 */
class CResultTask : public CSeqTaskBase {
public:
    /** Sets nothing. Init() does the work. */
    CResultTask();
    /** Frees nothing. Term() has done that. */
    virtual ~CResultTask();
    /** Asks for the movie of the screen and clears its variables. */
    virtual void Init();
    /** Starts the script `resultScript` once the movie is loaded, then runs it. */
    virtual void Update();
    /** Queues the movie, the song's pictures on top of it, and the navigator behind it. */
    virtual void Draw();
    /** Stops the navigator's voice and frees the song's pictures. */
    virtual void Term();
    /** Whether the task may go away: all children are gone, and the song's pictures are not still loading. */
    virtual int NoChildren();
    /** Ends the screen. Adds nothing to CSeqTaskBase::Close(). */
    virtual void Close();
    /** The settings with the name of the movie: `result.cfg` in Japan, `result_eng.cfg` elsewhere. */
    virtual const char* ConfigPath();
    /**
     * Starts the next part of the count when one part of the movie ends: GREAT to MISS, chain, points, bonus, score,
     * rank. After the last part it sets `countingDone`. Does none of that once the player has skipped the count.
     * @param clip   Clip that reached a label.
     * @param frame  Frame with the label.
     */
    virtual void OnFrameLabel(Anim::Instance* clip, Anim::Frame* frame);

    char movieFile[128];           ///< +A4 Name of the screen's movie, from the settings.
    int step;                      ///< +124 0 at first, then 2: start the script. 1 would wait forever, but nothing
                                   ///< sets it.
};
