/**
 * @file
 * The game over screen.
 */
#pragma once
#include "flow.h"

/**
 * "Thank you for playing", with a small news picture. The last screen of a credit. 308 bytes.
 *
 * Saves the player's choices, lets the navigator say goodbye and tells the network that the player has left.
 */
class CGameOverTask : public CSeqTaskBase {
public:
    /** Makes the screen. */
    CGameOverTask();
    /** Does nothing of its own. */
    virtual ~CGameOverTask();
    /** Reads which movie to show. */
    virtual void Init();
    /**
     * Loads the news picture, then starts the script.
     *
     * The picture is NetworkFiles::Picture() 1. Without one, or with ExpConfig::noSpecialGame, it comes from the game
     * data. Our program always shows the one from the game data.
     */
    virtual void Update();
    /** Draws the news picture and moves its fade on, then draws the movie. */
    virtual void Draw();
    /** Stops the voice and drops the news picture. */
    virtual void Term();
    /** Waits also until the news picture is loaded, because a loading one cannot be dropped. */
    virtual int NoChildren();
    /** Nothing beyond the common part. */
    virtual void Close();
    /** `gameover.cfg` for Japan, `gameover_eng.cfg` elsewhere. */
    virtual const char* ConfigPath();
    /**
     * Fades the news picture in or out when the movie says so.
     * @param clip   The clip that moved. Only handed on.
     * @param frame  Its new frame. The label `tg_news_start` fades in, `tg_news_end` fades out.
     */
    virtual void OnFrameLabel(Anim::Instance* clip, Anim::Frame* frame);

    char movieFile[128];           ///< +A4 The movie, from the first row of `MovieList`.
    int loading;                   ///< +124 Before the script: 0 requests the picture, 1 waits, 2 starts the script.
    ResourceBoostTexture* news;    ///< +128 The news picture, NULL before it is requested. Dropped by Term().
    bool newsShown;                ///< +12C True while the picture fades in and stays, false while it fades out.
    float newsFrames;              ///< +130 Frames left of the fade, from 10. 0 when it is over.
};
