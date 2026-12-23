/**
 * @file
 * The title movie of the attract loop.
 */
#pragma once
#include "flow.h"

/** The title, with its own music and the coin prompt. Stays about 10 seconds. 292 bytes. */
class CTitleTask : public CSeqTaskBase {
public:
    /** Makes the screen. */
    CTitleTask();
    /** Does nothing of its own. */
    virtual ~CTitleTask();
    /** Reads which movie to show and starts the music `REBOOST_TITLE`, which repeats. */
    virtual void Init();
    /** Starts the script once the movie is loaded. */
    virtual void Update();
    /** Draws only the movie. */
    virtual void Draw();
    /** Stops the voice, fades the music out in 200 ms, and hides the tunnel and the coin prompt. */
    virtual void Term();
    /** Nothing beyond the common part. */
    virtual void Close();
    /** `title.cfg` for Japan, `title_eng_rtm.cfg` for Region() 1, `title_eng.cfg` elsewhere. */
    virtual const char* ConfigPath();
    /**
     * Speaks along with the movie: "Groove Coaster", then the name of the version.
     *
     * The first line is said only in Japan and with the network. Navigator 33 speaks in Japan, navigator 1 elsewhere.
     * @param clip   The clip that moved. Only handed on.
     * @param frame  Its new frame. The labels `tg_VC2_001` and `tg_VC2_004` start the lines.
     */
    virtual void OnFrameLabel(Anim::Instance* clip, Anim::Frame* frame);

    char movieFile[128];           ///< +A4 The movie, from the first row of `MovieList`.
};
