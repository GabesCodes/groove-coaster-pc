/**
 * @file
 * What the attract loop shows besides the title: the makers' logos, news pictures and a song that plays itself.
 * Also the notice after the program has started.
 *
 * The loop itself is in `demoloop.cpp`.
 */
#pragma once
#include "flow.h"

/** The logos of Taito and ZUNTATA, two seconds each. 292 bytes. */
class CSignatureTask : public CSeqTaskBase {
public:
    /** Makes the screen. */
    CSignatureTask();
    /** Does nothing of its own. */
    virtual ~CSignatureTask();
    /** Reads which movie to show. */
    virtual void Init();
    /** Starts the script once the movie is loaded. */
    virtual void Update();
    /** Draws only the movie. */
    virtual void Draw();
    /** Stops the voice. */
    virtual void Term();
    /** Nothing beyond the common part. */
    virtual void Close();
    /** `signature.cfg` for Japan, `signature_eng.cfg` elsewhere. */
    virtual const char* ConfigPath();
    /**
     * Lets GuestNavigator() say a line for each logo.
     * @param clip   The clip that moved. Only handed on.
     * @param frame  Its new frame. The labels `tg_VC2_009b` and `tg_VC2_010` start the lines.
     */
    virtual void OnFrameLabel(Anim::Instance* clip, Anim::Frame* frame);

    char movieFile[128];           ///< +A4 The movie, from the first row of `MovieList`.
};

/** The first screen after the program has started. Shown once by CGameTotalTask. 292 bytes. */
class CNoticeTask : public CSeqTaskBase {
public:
    /** Makes the screen. */
    CNoticeTask();
    /** Does nothing of its own. */
    virtual ~CNoticeTask();
    /** Reads which movie to show and shows the icons for the network and for linked machines. */
    virtual void Init();
    /** Starts the script once the movie is loaded. */
    virtual void Update();
    /** Draws only the movie. */
    virtual void Draw();
    /** Nothing beyond the common part. */
    virtual void Term();
    /** Nothing beyond the common part. */
    virtual void Close();
    /** `notice.cfg` for Japan, `notice_eng.cfg` elsewhere. */
    virtual const char* ConfigPath();

    char movieFile[128];           ///< +A4 The movie, from the first row of `MovieList`.
};

/**
 * Pictures over the whole screen, one after the other, 15 seconds each. 208 bytes.
 *
 * They come from the network: NetworkFiles::Picture() 0 and 2 to 9. Without any there is one from the game data, for
 * a machine with or without network. Our program always shows the one from the game data.
 */
class CNewsTask : public CSeqTaskBase {
public:
    /** Makes the screen, without pictures. */
    CNewsTask();
    /** Frees the list. Term() has dropped the pictures. */
    virtual ~CNewsTask();
    /** Begins with the first picture, not shown yet. */
    virtual void Init();
    /**
     * Requests the pictures, waits for all of them, then starts the script.
     *
     * ExpConfig::noSpecialGame also keeps the network's pictures away.
     */
    virtual void Update();
    /** Draws the current picture and moves its fade on. The picture is the top left 720 x 1280 of its texture. */
    virtual void Draw();
    /** Drops the pictures and hides the coin prompt. */
    virtual void Term();
    /** Waits also until every picture is loaded, because a loading one cannot be dropped. */
    virtual int NoChildren();
    /** Nothing beyond the common part. */
    virtual void Close();

    int loading;                   ///< +A4 Before the script: 0 requests the pictures, 1 waits, 2 starts the script.
    std::vector<ResourceBoostTexture*> pictures; ///< +A8 In the order shown. Dropped by Term().
    int current;                   ///< +C0 Index of the picture on the screen. Their number after the last one.
    bool shown;                    ///< +C4 True while the picture fades in and stays, false while it fades out.
    float fadeFrames;              ///< +C8 Frames left of the fade, from 10. 0 when it is over.
    int voice;                     ///< +CC 0 for nothing to say, 1 when the network sent pictures and the navigator
                                   ///< will mention them, 2 when that is said.
};

/** A song with the catch phrases of the game. Nobody plays, every note is hit. 292 bytes. */
class CDemoPlayTask : public CSeqTaskBase {
public:
    /** Makes the screen. */
    CDemoPlayTask();
    /** Does nothing of its own. */
    virtual ~CDemoPlayTask();
    /** Reads which movie to show. */
    virtual void Init();
    /** Starts the script once the movie is loaded. */
    virtual void Update();
    /** Queues the song's picture, then the movie with the phrases. */
    virtual void Draw();
    /** Stops the voice, frees the song and forgets the choices made for it. */
    virtual void Term();
    /** Keeps running the song's loader until it can be stopped. */
    virtual int NoChildren();
    /** Nothing beyond the common part. */
    virtual void Close();
    /** `demoplay.cfg` for Japan, `demoplay_eng_rtm.cfg` for Region() 1, `demoplay_eng.cfg` elsewhere. */
    virtual const char* ConfigPath();

    char movieFile[128];           ///< +A4 The movie with the phrases, from the first row of `MovieList`.
};
