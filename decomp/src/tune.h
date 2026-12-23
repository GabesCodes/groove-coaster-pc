/**
 * @file
 * What the song needs from the rest of the program: its steps, linked cabinets, the service log and a few functions.
 *
 * Linked play and the log were not decompiled. Our program answers for them in `port/flow/offline.cpp` and
 * `port/flow/developer.cpp`.
 */
#pragma once
#include "view.h"
#include "judge.h"
#include "score.h"
#include "avatar.h"
#include "signs.h"
#include "setup.h"
#include "voice.h"
#include "sprite.h"
#include "common2d.h"
#include "params.h"
#include "loaders.h"
#include "staffroll.h"

/**
 * Asks for fresh item pictures, see ReloadItemPictures(). It has nothing to do with the display, despite the name.
 * @return 0 when pictures are still loading and nothing was done. Nobody looks at it.
 * @callers CTuneGameManager::Start(), BeginLoop()
 */
// EXTERN: GC471 0x00568550
int CheckDevice();
/** A color for DebugPrint(). */
struct DebugColor {
    /**
     * Makes a color from its parts, 0 to 255 each.
     * @param red    Red.
     * @param green  Green.
     * @param blue   Blue.
     * @param alpha  Alpha. 0 prints nothing.
     */
    // EXTERN: GC471 0x004045c0
    DebugColor(unsigned char red, unsigned char green, unsigned char blue, unsigned char alpha);
    /** The same bytes in two forms. */
    union {
        D3DCOLOR value;            ///< All four as one Direct3D color.
        unsigned char parts[4];    ///< Blue, green, red, alpha.
    };                             ///< The color.
};
/**
 * Prints text for the developers over the picture. Our program leaves it out.
 * @param x       Pixels from the left.
 * @param y       Pixels from the top.
 * @param color   Color. Nothing is printed with alpha 0.
 * @param format  Text and places for numbers, as for `printf`. The numbers follow.
 */
// EXTERN: GC471 0x00469650
void DebugPrint(float x, float y, DebugColor color, const char* format, ...);
/**
 * Whether a navigator has lines of its own in this version of the game, also in Japan. See NavigatorData::voice.
 *
 * With voice 1 it has them only in the Japanese version, with voice 2 in all three. The working name misleads.
 * @param navigator  Id of the navigator.
 * @return True when its own lines are to be used. False also for an unknown navigator.
 */
// EXTERN: GC471 0x005b6ae0
bool SpeaksAbroad(int navigator);

/** The kind of game, CGameData::controllers. */
enum GameMode {
    MODE_NORMAL = 0,               ///< One player on one cabinet.
    MODE_VERSUS = 1,               ///< Linked cabinets, up to four players.
    MODE_NETWORK = 2,              ///< Two-player input for the judge, not a network game. Nothing ever sets it.
    MODE_EVENT = 3,                ///< An event game on linked cabinets.
    MODE_EVENT_SOLO = 4,           ///< An event game alone.
    MODE_TUTORIAL = 5,             ///< The tutorial.
    MODE_DEMO = 6                  ///< The demo of the attract loop. The program plays.
};

/** The steps of CTuneGameManager::Run(), kept in CTuneGameManager::step_. */
enum TuneStep {
    STEP_WAIT_OTHERS,              ///< Tells linked cabinets that this one is here.
    TUNE_WAIT_OTHERS_2,            ///< Waits for all of them, then goes on in the same frame.
    STEP_CREATE,                   ///< Shows "now loading" and makes the ModelStore.
    STEP_TEXTURES,                 ///< Waits for CTuneGameManager::LoadTextures().
    STEP_BOOST_TEXTURES,           ///< Waits for CTuneGameManager::LoadBoost().
    STEP_STAGE,                    ///< Waits for CTuneGameManager::LoadStage().
    STEP_SKIN,                     ///< Waits for CTuneGameManager::LoadSkin().
    STEP_AVATARS,                  ///< Waits for CTuneGameManager::AvatarsLoaded().
    STEP_SCENERY,                  ///< Puts all models of the chart into their first pose, in one frame.
    STEP_SIGNS,                    ///< Waits for the pictures of the display, SignSet::Load().
    STEP_STAFF_ROLL,               ///< Makes the staff roll, a group per frame. Only for songs that have one.
    STEP_SOUND,                    ///< Asks for the music until the sound manager takes the request.
    STEP_SOUND_WAIT,               ///< Waits for the music, then starts the warm up. Tutorial and demo skip the
                                   ///< introduction.
    STEP_INTRO,                    ///< Shows the introduction for a second, and the navigator speaks.
    STEP_READY,                    ///< Goes on showing it, until a button is pressed or 15.9 seconds are over.
    STEP_COUNT,                    ///< One second in which nothing is drawn.
    STEP_WAIT_START,               ///< Waits until all linked cabinets are ready, then goes on in the same frame.
    STEP_START,                    ///< Sets frame 0, starts the music and forgets the last song.
    STEP_PLAY,                     ///< The song runs.
    STEP_DONE,                     ///< It is over. The task closes.
    STEP_IDLE = 9999               ///< No song. CTuneGameManager::Run() does nothing.
};

/**
 * Linked cabinets for a game of up to four.
 *
 * Not decompiled. In our program a cabinet is always alone: nothing arrives, and every waiting point counts as reached.
 */
class LinkPlay {
public:
    /**
     * What this cabinet does in the link.
     * @return 0 alone, 1 collects the scores and sends everybody's, 2 sends its own and gets everybody's.
     * @callers CTuneGameManager::Run(), SignSet::Load()
     */
    // EXTERN: GC471 0x0043b4c0
    int Role();
    /**
     * Takes the next message of another cabinet.
     * @param player     Whose. A cabinet with role 2 always asks for 0.
     * @param[out] data  The message, a LinkScore or LinkScores.
     * @param size       Its size in bytes.
     * @param[out] from  Who sent it. The caller does not look.
     * @return Not 0 when there was one. Always 0 in our program.
     * @callers CTuneGameManager::Run()
     */
    // EXTERN: GC471 0x0055f300
    int Receive(int player, void* data, int size, int* from);
    /**
     * Sends a message to the others.
     * @param data  The message.
     * @param size  Its size in bytes.
     * @return Not used by the caller.
     * @callers CTuneGameManager::Run()
     */
    // EXTERN: GC471 0x0055f560
    int Send(const void* data, int size);
    /**
     * Tells the others that this cabinet has come to a point where all wait for each other.
     * @param point  Which one: 1 before the song is chosen, 8 before loading, 32 before the start.
     * @return 0 without a link.
     * @callers CTuneGameManager::Run(), CGameTask::Update()
     */
    // EXTERN: GC471 0x0055f710
    int Reach(int point);
    /**
     * Whether all cabinets have come to a point.
     * @param point  As for Reach().
     * @return Not 0 when they have. Always 1 in our program.
     * @callers CTuneGameManager::Run(), CGameTask::Update()
     */
    // EXTERN: GC471 0x0055f6e0
    int AllReached(int point);
};
/** The link to other cabinets. */
// EXTERN: GC471 0x0063bb10
LinkPlay* Link();

/** One player's score, sent to the cabinet that collects them every fourth frame. 24 bytes. */
struct LinkScore {
    int step;                      ///< Step of the sender, a #TuneStep. The rest only counts with #STEP_PLAY.
    float base;                    ///< ScoreState::Base().
    float chainBonus;              ///< ScoreState::ChainBonus().
    int feedback;                  ///< Judge::Feedback().
    int feedbackTime;              ///< Judge::FeedbackTime(), in ms.
    int misses;                    ///< ScoreState::Misses().
};

/** The scores of all players, sent by the cabinet that collects them every fourth frame. 84 bytes. */
struct LinkScores {
    int step;                      ///< Step of the sender, a #TuneStep. The rest only counts with #STEP_PLAY.
    float base[4];                 ///< ScoreState::Base() by player, as the next four.
    float chainBonus[4];           ///< ScoreState::ChainBonus().
    int feedback[4];               ///< Judge::Feedback().
    int feedbackTime[4];           ///< Judge::FeedbackTime(), in ms.
    int misses[4];                 ///< ScoreState::Misses().
};

/**
 * The service log: a line of values separated by commas for every song, sent to the maker's server.
 *
 * Only with `DebugProfiler` in `debug.cfg`. Not decompiled, and our program never writes it. The same object as
 * MainWindow in `draw.h`.
 */
class TuneLog {
public:
    /**
     * Adds a value and a comma to the text.
     * @param text  The value.
     * @return Whether there was room for it. Nobody looks at it.
     * @callers CTuneGameManager::Start()
     */
    // EXTERN: GC471 0x0061c9a0
    int Write(const char* text);
    /**
     * Ends the line.
     * @return Whether there was room for it. Nobody looks at it.
     * @callers CTuneGameManager::Start()
     */
    // EXTERN: GC471 0x0061c950
    int EndLine();
    /**
     * Adds a time to the text.
     * @param stored  0 writes the present date and time. Anything else writes a text that the log has kept.
     * @callers CTuneGameManager::Start()
     */
    // EXTERN: GC471 0x0061cac0
    void WriteTime(int stored);
    /**
     * Sends the text to the server, in a thread of its own.
     * @return True when that was started.
     * @callers CTuneGameManager::Free()
     */
    // EXTERN: GC471 0x0061ccb0
    bool Save();
    /** Empties the text and sets #changed to false. Called by CTuneGameManager::Free(). */
    // EXTERN: GC471 0x0061c930
    void Clear();
    /**
     * Sends another text to the server: what happened to each note, from Judge::WriteLog().
     * @param text    The text.
     * @param size    Its length in bytes.
     * @param cardId  A number for the server. The song code always passes 200, and Save() passes 0.
     * @return True when that was started.
     * @callers CTuneGameManager::Run()
     */
    // EXTERN: GC471 0x0061cc60
    bool SaveMarks(const char* text, int size, int cardId);

    char unknown00[0x1C];          ///< The text's buffer: +04 its size, +08 its start, +0C where the next value goes.
    bool running;                  ///< +1C Set from the fourth frame of a song, as MainWindow::ready, to its end.
    bool changed;                  ///< +1D There is something new to send.
    char unknown1E[0x52];          ///< From +30 on the text for WriteTime(). The rest is unknown.
    int plays;                     ///< +70 Songs since the start of the program, without the demo.
};
/** The service log. */
// EXTERN: GC471 0x0063bb30
TuneLog* Logger();

/** The cabinet as the server knows it. Not decompiled. Used here for the service log only. */
struct Machine {
    /** Number of the arcade, `tenpo_id` for the server. 0 in our program. */
    // EXTERN: GC471 0x00424e90
    int Number();
    /** The network card's address, `mac` for the server. Empty in our program. */
    // EXTERN: GC471 0x00424e70
    const char* Name();
};
/** This cabinet. */
// EXTERN: GC471 0x0063bb20
Machine* ThisMachine();

/** The program's timer. The same object as CAppTimerSystem. */
struct TimeStep {
    /** Length of the last frame in seconds. Real time, not song time. */
    // EXTERN: GC471 0x006350c0
    float Seconds();
};
/** The program's timer. The same function as AppTimer(). */
// EXTERN: GC471 0x00404580
TimeStep* Clock();


/**
 * The rank for a score, see the description in `result.h`.
 * @param points  Whole score with both bonuses.
 * @return 0 for S to 5 for E.
 */
// EXTERN: GC471 0x005cd740
int RankOf(float points);
/**
 * Which of the goals above rank S a score reaches, see the description in `result.h`.
 * @param points  Whole score with both bonuses.
 * @return 0, 1 or 2.
 */
// EXTERN: GC471 0x005cd6f0
int GoalOf(float points);
/**
 * The coins for one song, see the description in `result.h`.
 * @param stages     Songs in this game.
 * @param clear      The song was cleared.
 * @param noMiss     Nothing was missed.
 * @param fullChain  NO MISS, and every AD-LIB was hit or the song has none.
 * @param perfect    The score is perfect.
 * @param rank       See RankOf().
 * @param goal       See GoalOf().
 * @param item       Id of the item used, 0 for none.
 * @return Coins.
 */
// EXTERN: GC471 0x0066c8b0
int RewardOf(int stages, bool clear, bool noMiss, bool fullChain, bool perfect, int rank, int goal, int item);
/**
 * Points for clearing a song.
 * @param difficulty  0 to 3. Both callers pass 0, but the value is the same for all.
 * @return 50,000, or 0 if the operator has set ScoreRule::alternate.
 * @callers CTuneGameManager::Run(), ScoreState::IsPerfect()
 */
float ClearBonus(int difficulty);
