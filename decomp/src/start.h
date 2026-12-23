/**
 * @file
 * The start screen: reads a card or plays without one, asks for a name for a new card, then takes the coin.
 *
 * start.cpp has the screen and its countdown, nameentry.cpp the name entry, which is a script of its own.
 */
#pragma once
#include "flow.h"

/** How the start screen ended. CGameTotalTask::Update() decides with it what comes next. */
enum StartResult {
    START_NONE = 0,                ///< Not decided yet.
    START_DEMO = 1,                ///< The player gave up or ran out of time: back to the attract loop.
    START_GUEST = 2,               ///< A game without a card.
    START_CARD = 3                 ///< A game with a card.
};

/**
 * The start screen. 296 bytes.
 *
 * CGameTotalTask::Update() starts it after the attract loop. All it does is in the script `startScript` in start.cpp.
 * gametotal.h declares the class a second time, with only what CGameTotalTask needs.
 */
class CStartTask : public CSeqTaskBase {
public:
    /** Makes an empty screen. Init() does the rest. */
    CStartTask();
    /** Destroys the screen. */
    virtual ~CStartTask();
    /** Loads the movie of the settings file, starts the music `REBOOST_TITLE` and lets the cabinet's lamps idle. */
    virtual void Init();
    /** Starts the script once the movie is loaded, then runs it. */
    virtual void Update();
    /** Draws the movie, as in every screen. */
    virtual void Draw();
    /** Fades the music out over 200 ms and drops the movie. */
    virtual void Term();
    /** Ends the screen, as in every screen. */
    virtual void Close();
    /** The settings file `data/task_cfg/start.cfg`, or its English copy for the region. It names the movie. */
    virtual const char* ConfigPath();
    /**
     * Tells the script about the labels its movie passes, as in every screen.
     * @param clip   Clip that passed the label.
     * @param frame  Frame with the label.
     */
    virtual void OnFrameLabel(Anim::Instance* clip, Anim::Frame* frame);
    /**
     * Sets how the screen ended.
     * @param newResult  A #StartResult.
     * @callers Init(), PlayWithCard(), PlayAsGuest(), ReturnToDemo()
     */
    void SetResult(int newResult);
    /** How the screen ended, a #StartResult. Read by StartGame(), Leave() and CGameTotalTask::Update(). */
    int Result();

    char movieFile[128];           ///< +A4 Name of the movie, from the first row of `MovieList` in the settings file.
    int result;                    ///< +124 A #StartResult.
};

/**
 * The time left to answer, shown on the time panel. 16 bytes, working name. There is one, see Countdown().
 *
 * It only moves while a step of a script calls Step(), so it stands still while a movie plays.
 */
class StartCountdown {
public:
    /** Makes a countdown that has never been set. CheckOver() then says that it is over. */
    StartCountdown() throw();
    /**
     * Starts a countdown and shows it.
     * @param seconds      Time to count, in seconds. The panel shows whole seconds, rounded down.
     * @param newLoudFrom  Last seconds that beep. -1 for the usual 5, 0 for none.
     * @callers Begin(), StartShortTime(), RestartTime(), BeginEntry()
     */
    void Set(float seconds, int newLoudFrom);
    /** Goes back to the full time. Called by TimedOut() when a coin was put in. */
    void Restart();
    /** Takes off the length of the last frame. Called by the steps that wait for an answer. */
    void Step();
    /**
     * Takes some time off and shows what is left. Does nothing when the countdown was never set.
     * @param seconds  Time to take off, in seconds. The rest never goes below 0.
     * @callers Step()
     */
    void Pass(float seconds);
    /**
     * Looks whether the time is over and notes it for IsOver().
     * @return 1 when nothing is left, otherwise 0.
     * @callers TimedOut(), BonusTimedOut(), AskName(), EnterName()
     */
    int CheckOver();
    /** What the last CheckOver() found, 0 after Set() and Restart(). Called by HasTimedOut(). */
    int IsOver();

private:
    float left;                    ///< Seconds left. -1 before the first Set().
    float total;                   ///< +04 The full time in seconds, for Restart().
    int loudFrom;                  ///< +08 Last seconds that beep. -1 the usual 5, 0 silent.
    int over;                      ///< +0C 1 when CheckOver() found that the time is over.
};
/** The countdown of the start screen and the name entry. The first call makes it. */
StartCountdown* Countdown();

/**
 * The script that asks for a name and stores the card, see nameentry.cpp.
 *
 * The start screen runs it as a part of its own script, with #nameEntered as the first name. Afterwards
 * HasTimedOut() and #nameEntryFailed tell how it went.
 */
extern SeqCommand nameEntryScript[];
/** The network did not take the new card or the new name. Set by the name entry. */
extern bool nameEntryFailed;
/**
 * The name the board begins with: empty for a new card, the old name for a card from an earlier version.
 *
 * Up to 8 letters and a zero byte. The entered name goes to the network, not back in here.
 */
extern char nameEntered[9];
/** The card is from an earlier version: its name is taken over, and the card is stored as a renewed one. */
extern bool nameTakenOver;
