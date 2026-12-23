/**
 * @file
 * The rewards screen after the last song: the coins of this game, new player titles, and how far the player is.
 *
 * Only a player with a card gets here. The rules that give a title are in `reward.cpp`, see IsTitleWon() and
 * FindTitles().
 */
#pragma once
#include "flow.h"

/**
 * The rewards screen at the end of a game. 296 bytes, original name.
 *
 * CGameTask::Update() makes one after the last song, unless the player is a guest or the operator's setting
 * ScoreRule::alternate is on. The table `rewardScript` says what happens in which order. New titles are given to the
 * player here. The coins of each song were already added by its result screen.
 */
class CRewardTask : public CSeqTaskBase {
public:
    /** Sets nothing. Init() does the work. */
    CRewardTask();
    /** Frees nothing. Term() has done that. */
    virtual ~CRewardTask();
    /** Asks for the movie of the screen and clears its variables. */
    virtual void Init();
    /** Starts the script `rewardScript` once the movie is loaded, then runs it. */
    virtual void Update();
    /** Queues the movie, the title in the window on top of it, and the navigator behind it. */
    virtual void Draw();
    /** Stops the navigator's voice, frees the song pictures and empties the lists of songs and new titles. */
    virtual void Term();
    /** Whether the task may go away: all children are gone, and no song picture is still loading. */
    virtual int NoChildren();
    /** Ends the screen. Adds nothing to CSeqTaskBase::Close(). */
    virtual void Close();
    /** The settings with the name of the movie: `reward.cfg` in Japan, `reward_eng.cfg` elsewhere. */
    virtual const char* ConfigPath();
    /**
     * Follows the movie: shows a song's picture once its panel is open, and the timer and the control hints once the
     * page about coins has opened or closed. Each of these ends a wait on `moving`.
     * @param clip   Clip that reached a label.
     * @param frame  Frame with the label.
     */
    virtual void OnFrameLabel(Anim::Instance* clip, Anim::Frame* frame);

    char movieFile[128];           ///< +A4 Name of the screen's movie, from the settings.
    int loading;                   ///< +124 0 at first, then 2: start the script. 1 would wait forever, but nothing
                                   ///< sets it.
};
