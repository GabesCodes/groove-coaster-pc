/**
 * @file
 * The rewards for the trophies a player has won.
 */
#pragma once
#include "flow.h"

/**
 * Shows each reward for the player's trophies and gives it. 296 bytes.
 *
 * CGameTask starts it at the beginning of a credit when TrophyRewards() finds something. The number of trophies comes
 * from the server. In our program each cleared chart counts as one.
 */
class CTrophyRewardTask : public CSeqTaskBase {
public:
    /** Makes the screen. */
    CTrophyRewardTask();
    /** Does nothing of its own. */
    virtual ~CTrophyRewardTask();
    /** Reads which movie to show. */
    virtual void Init();
    /** Starts the script once the movie is loaded. */
    virtual void Update();
    /** Queues the reward's picture, then draws the movie. */
    virtual void Draw();
    /** Frees the list of rewards. */
    virtual void Term();
    /** Adds nothing to the common check. */
    virtual int NoChildren();
    /** Nothing beyond the common part. */
    virtual void Close();
    /** `trophy.cfg` for Japan, `trophy_eng.cfg` elsewhere. */
    virtual const char* ConfigPath();
    /**
     * Shows the reward's picture when the movie has made room for it.
     * @param clip   The clip that moved. Only handed on.
     * @param frame  Its new frame. The label is `tg_trophy_dds`.
     */
    virtual void OnFrameLabel(Anim::Instance* clip, Anim::Frame* frame);

    int voice;                     ///< +A4 0 for nothing to say, 1 when the navigator will speak at the first reward,
                                   ///< 2 when that is said.
    char movieFile[128];           ///< +A8 The movie, from the first row of `MovieList`.
};
