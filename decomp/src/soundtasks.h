/**
 * @file
 * The tasks for the navigator's voice and for the previews in the song list, and the preview of the tap sounds.
 *
 * CVoiceTask and CStageBgmTask are started by CGameTotalTask::Init() and run as long as the program. A screen only
 * tells them what it wants. They wait, load and fade by themselves, one step per frame. The sounds come from
 * CSoundManager (`voice.h`).
 */
#pragma once
#include <list>
#include <string>
#include <vector>
#include "task.h"
#include "voice.h"

/** Which of a navigator's two sets of lines is meant. It is part of the file's name. */
enum VoiceGroup {
    VOICE_SYSTEM = 0,              ///< `system`: announcements. The navigator's picture does not talk.
    VOICE_NAVIGATOR = 1            ///< `navi`: the navigator speaks to the player and moves face and mouth.
};

/** Values of VoiceLine::step. The steps 1 to 11 only wait, a frame each. */
enum {
    LINE_NEW = 0,                  ///< Fades out what is playing.
    LINE_LOAD = 12,                ///< Waits for silence, then asks for the file.
    LINE_WAIT = 13,                ///< The file is being loaded.
    LINE_START = 14,               ///< Starts the voice and the navigator's mouth.
    LINE_PLAYING = 15,             ///< The voice is heard.
    LINE_END = 16                  ///< It is over, or there was no file. The line is dropped.
};

/** A line that the navigator is to say. 40 bytes. */
struct VoiceLine {
    /** Makes a line with nothing set but an empty name. */
    // EXTERN: GC471 0x00429140 ??0VoiceLine@@QAE@XZ
    VoiceLine() {}
    /** Frees the name. */
    // EXTERN: GC471 0x00429160
    ~VoiceLine() {}

    int step;                      ///< #LINE_NEW to #LINE_END.
    bool moves;                    ///< +04 The navigator's picture talks. True for #VOICE_NAVIGATOR.
    int face;                      ///< +08 The navigator's expression meanwhile, see NavigatorWindow::face.
    std::string name;              ///< +0C The file below `data/sound` without `.wav`. Empty for an unknown navigator.
};

/** Called when all lines have been said or were broken off. */
typedef void (*VoiceEnd)();

/** Values of CVoiceTask::state. */
enum {
    VOICE_IDLE = 0,                ///< No line, or one that has not asked for its file yet.
    VOICE_LOADING = 1,             ///< A line is being loaded.
    VOICE_SPEAKING = 2             ///< A line is being said.
};

/**
 * Says the navigator's lines one after the other. 76 bytes. There is one, see VoiceTask().
 *
 * It also has the navigator's window (NavigatorWindow) talk and change its expression.
 */
class CVoiceTask : public gw::GWTask {
public:
    /** Makes the task and has VoiceTask() return it. */
    CVoiceTask();
    /** Has VoiceTask() return NULL again. */
    virtual ~CVoiceTask();
    /** Forgets all lines and what was to be called at their end. */
    virtual void Init();
    /**
     * Carries out Stop() or an interruption, else moves the first line on by a step.
     *
     * A line asks for its file in its 13th frame, so lines that are replaced before that load nothing.
     * @quirk If a line has no file, the task is caught when it is interrupted or stopped in the very next frame: it
     *        waits for a file that nobody has asked for. The navigator stays silent until a Say() without `interrupt`.
     */
    virtual void Update();
    /** Does nothing. */
    virtual void Draw();
    /** Stops a line that is being said and drops it. */
    virtual void Term();

    /**
     * Has the navigator say a line, after those that wait already or in place of them.
     *
     * The file is `data/sound/<key>/<en|jp>_<system|navi>_<key>_<scene>_<number>.wav`, where the key is that of
     * the navigator. A navigator who does not speak the language of this version is replaced by navigator 1 in
     * English. A line without a file is skipped.
     * @param group      #VOICE_SYSTEM or #VOICE_NAVIGATOR.
     * @param navigator  Navigator id.
     * @param scene      Index into the names of the scenes in `soundtasks.cpp`: 0 boot, 1 title and so on.
     * @param number     Number of the line in that scene, from 0.
     * @param face       Expression, 0 to 5, see NavigatorWindow::face. 0 is the normal one.
     * @param interrupt  True drops all lines before it and makes the call of their end now.
     * @param language   0 English, 1 Japanese, -1 what fits navigator and version. Nobody passes anything but -1.
     * @param end        Called when all lines are over, also when they are broken off. NULL keeps an earlier call.
     * @callers The screens, in many places
     * @quirk Fades out the line that is being said in any case, even without `interrupt`. Several lines in a row
     *        therefore only work when they are given together.
     */
    void Say(int group, int navigator, int scene, int number, int face, bool interrupt, int language, VoiceEnd end);
    /** Drops all lines and fades out within 200 ms. Unlike after Stop(), Say() can follow at once. */
    void Clear();
    /**
     * Fades out within 500 ms. The next Update() drops all lines. Called by the screens when they end.
     * @quirk A Say() in the same frame is dropped too.
     */
    void Stop();
    /** Whether no line is being loaded or said, see #VOICE_IDLE. Called by CGameTotalTask::NoChildren(). */
    bool Idle();
    /**
     * Notes the movie of a screen. It has no effect, because nothing reads it.
     * @param newMovie  The movie, or none when the screen ends.
     * @callers LoadParts(), CSelectMusicTask::Term(), CDifficultyTask::Term(), CResultTask::Term()
     */
    void SetMovie(MoviePtr newMovie);
    /**
     * Changes the navigator's expression.
     * @param face  0 to 5, see NavigatorWindow::face. The original leaves the value for others unset.
     * @callers Say(), Clear(), Update()
     */
    void SetFace(int face);
    /** Has the navigator's mouth move. Called by Update(). */
    void Talk();
    /** Has the navigator's mouth stand still. */
    void StopTalking();

    int state;                     ///< +28 #VOICE_IDLE, #VOICE_LOADING or #VOICE_SPEAKING.
    bool interrupted;              ///< +2C The line that is running has to be broken off before the next one begins.
    bool stopped;                  ///< +2D Stop() was called. The next Update() drops all lines.
    std::vector<VoiceLine> lines;  ///< +30 The lines to say. The first is the one that is running.
    MoviePtr movie;                ///< +48 The movie of the screen. Nothing reads it.
};
/** The one CVoiceTask. NULL when it is not running. */
CVoiceTask* VoiceTask();

/** Values of CStageBgmTask::state. */
enum {
    MENU_SILENT = 0,               ///< Nothing to play.
    MENU_LOADING = 1,              ///< A song was asked for and is not ready.
    MENU_PLAYING = 2               ///< A preview or a menu tune plays.
};

/** Values of CStageBgmTask::step. The steps 1 to 17 only wait, a frame each. */
enum {
    TUNE_IDLE = 0,                 ///< Waits for a request, or for the end of a fade after CStageBgmTask::Stop().
    TUNE_LOAD = 18,                ///< Waits for silence, then asks for the song. Without its files on to #TUNE_MENU.
    TUNE_WAIT,                     ///< The song is being loaded.
    TUNE_START,                    ///< Starts the song where its preview begins, faded in over 300 ms.
    TUNE_PLAYING,                  ///< Waits for the end of the preview, then fades out over a second.
    TUNE_ENDING,                   ///< Waits for the end of that fade.
    TUNE_MENU,                     ///< Asks for the menu tune.
    TUNE_MENU_WAIT,                ///< The menu tune is being loaded.
    TUNE_MENU_START,               ///< Starts it, faded in over a second.
    TUNE_MENU_PLAYING,             ///< The menu tune plays until something else is wanted.
};

/**
 * Plays the preview of a song once and then a menu tune. 60 bytes. There is one, see StageBgmTask().
 *
 * What to play is given with Request(). For something that is not a song only the menu tune is played.
 */
class CStageBgmTask : public gw::GWTask {
public:
    /** Makes the task and has StageBgmTask() return it. */
    CStageBgmTask();
    /** Has StageBgmTask() return NULL again. */
    virtual ~CStageBgmTask();
    /** Forgets all requests. */
    virtual void Init();
    /**
     * One step per frame, see #TUNE_IDLE and the values after it.
     *
     * A song is loaded only 18 frames after the request, so scrolling through the list loads nothing. The preview
     * uses the files of difficulty Simple and lasts from SongData::previewStart to SongData::previewEnd.
     */
    virtual void Update();
    /** Does nothing. */
    virtual void Draw();
    /**
     * Stops and drops the music that plays.
     * @quirk The original forgot to compare its state with #MENU_PLAYING. That has no effect, because the two other
     *        states are asked for first.
     */
    virtual void Term();

    /**
     * Asks for the preview of a song.
     * @param newSong    Song id. An id without a song, such as that of a folder, gives the menu tune.
     * @param again      True starts it again if it is the present song. Else nothing happens then.
     * @param otherTune  Menu tune after it: false that of the menus, true that of the result. Taken over in any case.
     * @param loopTune   Whether the menu tune is played again and again. Taken over in any case.
     * @callers PlayPreview()
     */
    void Request(int newSong, bool again, bool otherTune, bool loopTune);
    /**
     * Fades out over a second and then drops the music.
     * @callers StopPreview(), Choose()
     */
    void Stop();
    /** Whether nothing is being loaded. Called by CGameTotalTask::NoChildren(). */
    bool Settled();

    int state;                     ///< +28 #MENU_SILENT, #MENU_LOADING or #MENU_PLAYING.
    int step;                      ///< +2C #TUNE_IDLE to #TUNE_MENU_PLAYING.
    int song;                      ///< +30 Id of the present song. -1 for none.
    int next;                      ///< +34 Id of the song that is asked for. -1 for none.
    bool other;                    ///< +38 The menu tune is that of the result, row 2 of `BGMList.csv` and not row 0.
    bool loops;                    ///< +39 The menu tune is played again and again.
    bool stopping;                 ///< +3A Stop() was called and the music has not been dropped yet.
};
/** The one CStageBgmTask. NULL when it is not running. */
CStageBgmTask* StageBgmTask();

/**
 * Lets the player hear a set of tap sounds: ad-lib, right and left booster, one after the other. 8 bytes.
 *
 * Belongs to the page for tap sounds of the song settings, CDifficultyTask.
 */
class CAuditionGameSE {
public:
    /** Makes a silent one. */
    CAuditionGameSE();
    /** Does nothing. */
    virtual ~CAuditionGameSE();
    /** Once per frame: plays the ad-lib sound after 0.2 seconds, the right one after 0.6 and the left one after 1. */
    void Update();
    /**
     * Chooses a set of tap sounds, which stays chosen, and plays it from the beginning.
     * @param tapSound  Id of the set, see SoundSetData.
     * @callers CDifficultyTask::OnFrameLabel(), MoveCursor()
     */
    void Start(int tapSound);
    /** Makes it silent. Called by the constructor. */
    void Reset();

    float time;                    ///< +04 Seconds since Start(). Below 0 is off.
};
