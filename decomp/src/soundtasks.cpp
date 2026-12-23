/**
 * @file
 * CVoiceTask, CStageBgmTask and CAuditionGameSE.
 */
#include "soundtasks.h"
#include <stdio.h>
#include "catalog.h"
#include "judge.h"
#include "loaders.h"

/** What StageBgmTask() returns. Set by the task's constructor. */
// GLOBAL: GC471 0x007f24a0
static CStageBgmTask* stageBgmTask;
/** What to call when all lines are over, see CVoiceTask::Say(). NULL for nothing. Set to NULL when it was called. */
// GLOBAL: GC471 0x007f24a4
static VoiceEnd voiceEnd;
/** What VoiceTask() returns. Set by the task's constructor. */
// GLOBAL: GC471 0x007f24a8
static CVoiceTask* voiceTask;
/** Guards CVoiceTask::lines. The original made it for a thread that it does not use. */
// GLOBAL: GC471 0x007f6678
extern EngineLock voiceLock;

/** The version of the game, which decides about the language. Described in `params.h`. */
int Region();

/** The navigator's window, NavigatorWindow, reduced to what the voice needs. */
class NavigatorView {
public:
    /** Has the mouth stand still, see NavigatorWindow::StopTalking(). */
    // EXTERN: GC471 0x004290f0
    void StopTalking();
    /** Has the mouth move, see NavigatorWindow::Talk(). */
    // EXTERN: GC471 0x004290d0
    void Talk();
    /**
     * Changes the expression, see NavigatorWindow::SetFace().
     * @param face  0 to 5. 0 is the normal one.
     */
    // EXTERN: GC471 0x0044e620 ?SetFace@NavigatorView@@QAEXH@Z
    void SetFace(int face);
};
/** The one navigator window. The same object as Talker(). */
// EXTERN: GC471 0x005b6040
NavigatorView* TheNavigator();

/** The program's clock, reduced to what this file needs. */
struct FrameTimer {
    /** Length of the present frame in seconds. */
    // EXTERN: GC471 0x006350c0 ?Seconds@FrameTimer@@QAEMXZ
    float Seconds();
};
/** The one clock. */
// EXTERN: GC471 0x00404580
FrameTimer* TheTimer();

#if 0                              // library functions this file calls, for match.py
// EXTERN: GC471 0x006ad360
void imp__OutputDebugStringA(const char* text);
#endif

/**
 * @def END_VOICE(text)
 * Tells whoever asked for the lines that they are over, see voiceEnd. Only once, and not when nobody wants to know.
 * @param text  Reason, for the debugger's output.
 */
#define END_VOICE(text)         \
    if (voiceEnd != NULL) {     \
        OutputDebugStringA(text); \
        voiceEnd();             \
        voiceEnd = NULL;        \
    }

/** Start of a voice file's name, by language: 0 English, 1 Japanese. */
// GLOBAL: GC471 0x007818a8
static const char* const LANGUAGES[2] = { "en", "jp" };
/** Part of a voice file's name, by #VoiceGroup. */
// GLOBAL: GC471 0x007818b0
static const char* const GROUPS[2] = { "system", "navi" };
/** Part of a voice file's name, by the `scene` of CVoiceTask::Say(). */
// GLOBAL: GC471 0x007818b8
static const char* const SCENES[24] = {
    "boot", "title", "logo", "demo", "tutorial", "card", "take", "start", "customize", "mode", "select", "difficulty",
    "resultp", "resultm", "resulte", "resultse", "resultsa", "reward", "matching", "unlock", "gameover", "tips", "pv", "se",
};

// FUNCTION: GC471 0x0060f210
bool CVoiceTask::Idle()
{
    return state == VOICE_IDLE;
}

// FUNCTION: GC471 0x0060f230
void CVoiceTask::Draw()
{
}

// FUNCTION: GC471 0x0060f240
CVoiceTask* VoiceTask()
{
    return voiceTask;
}

// FUNCTION: GC471 0x0060f250
void CVoiceTask::StopTalking()
{
    TheNavigator()->StopTalking();
}

// FUNCTION: GC471 0x0060f270
void CVoiceTask::Talk()
{
    TheNavigator()->Talk();
}

// FUNCTION: GC471 0x0060f290
void CVoiceTask::SetFace(int face)
{
    int shown UNSET(0);
    switch (face) {
    case 0:
        shown = 0;
        break;
    case 1:
        shown = 1;
        break;
    case 2:
        shown = 2;
        break;
    case 3:
        shown = 3;
        break;
    case 4:
        shown = 4;
        break;
    case 5:
        shown = 5;
        break;
    }
    TheNavigator()->SetFace(shown);
}

// FUNCTION: GC471 0x0060f320
void CVoiceTask::SetMovie(MoviePtr newMovie)
{
    movie = newMovie;
}

// FUNCTION: GC471 0x0060f380 ??1CVoiceTask@@UAE@XZ
CVoiceTask::~CVoiceTask()
{
    voiceTask = NULL;
    voiceEnd = NULL;
}

// FUNCTION: GC471 0x0060f410
void CVoiceTask::Init()
{
    voiceEnd = NULL;
    state = VOICE_IDLE;
    stopped = false;
    interrupted = false;
    movie.Clear(0);
    lines.clear();
}

// FUNCTION: GC471 0x0060f460 ??0CVoiceTask@@QAE@XZ
CVoiceTask::CVoiceTask()
{
    voiceTask = this;
    voiceEnd = NULL;
}

/**
 * Puts together the name of a line's file, relative to `data/sound` and without `.wav`.
 *
 * NavigatorData::voice decides who speaks:
 *
 * | Voice | In Japan | Elsewhere |
 * |---|---|---|
 * | 0 | Navigator 1 in English | Navigator 1 in English |
 * | 1 | The navigator in Japanese | Navigator 1 in English |
 * | 2 | The navigator in Japanese | The navigator in English |
 * @param[out] out   The name. Unchanged when the result is false.
 * @param group      #VOICE_SYSTEM or #VOICE_NAVIGATOR.
 * @param navigator  Navigator id.
 * @param scene      Index into SCENES.
 * @param number     Number of the line, from 0. Written with two digits.
 * @param language   0 English, 1 Japanese, -1 as in the table. Does not change who speaks.
 * @return False when there is no such navigator. Whether the file exists is not asked.
 * @callers CVoiceTask::Say()
 */
// FUNCTION: GC471 0x0060f4e0
static bool VoiceName(std::string* out, int group, int navigator, int scene, int number, int language)
{
    bool found = false;
    NavigatorData* rowNo = NULL;
    rowNo = Avatars()->Navigator(navigator);
    if (rowNo != NULL) {
        int spokenNo = 0;
        int speaker = 1;
        if (rowNo->voice == 0) {
        } else if (rowNo->voice == 1) {
            if (Region() == 0) {
                spokenNo = 1;
                speaker = navigator;
            }
        } else if (rowNo->voice == 2) {
            if (Region() == 0) {
                spokenNo = 1;
                speaker = navigator;
            } else if (Region() == 1 || Region() == 2) {
                spokenNo = 0;
                speaker = navigator;
            }
        }
        if (language != -1) {
            spokenNo = language;
        }
        rowNo = Avatars()->Navigator(speaker);
        if (rowNo != NULL) {
            char name[256] = "";
            _snprintf_s(name, sizeof(name), _TRUNCATE, "%s/%s_%s_%s_%s_%02d", rowNo->key, LANGUAGES[spokenNo], GROUPS[group], rowNo->key,
                        SCENES[scene], number);
            *out = name;
            found = true;
        }
    }
    return found;
}

// FUNCTION: GC471 0x0060f660
void CVoiceTask::Stop()
{
    END_VOICE("Voice end. [stop]\n");
    GuideVoice()->Stop(SOUND_VOICE, 500);
    stopped = true;
    interrupted = true;
}

// FUNCTION: GC471 0x0060f6b0
void CVoiceTask::Clear()
{
    {
        LockGuard guard(&voiceLock);
        interrupted = true;
        lines.clear();
        END_VOICE("Voice end. [clear]\n");
    }
    if (GuideVoice()->IsPlaying(SOUND_VOICE)) {
        GuideVoice()->Stop(SOUND_VOICE, 200);
        StopTalking();
        SetFace(0);
    }
}

// FUNCTION: GC471 0x0060f780
void CVoiceTask::Say(int group, int navigator, int scene, int number, int face, bool interrupt, int language, VoiceEnd end)
{
    VoiceLine line;
    VoiceName(&line.name, group, navigator, scene, number, language);
    line.step = LINE_NEW;
    line.moves = group != VOICE_SYSTEM ? true : false;
    line.face = face;
    {
        LockGuard guard(&voiceLock);
        interrupted = interrupt;
        if (interrupted) {
            END_VOICE("Voice end. [Play the next]\n");
            lines.clear();
        }
        lines.push_back(line);
        if (end != NULL) {
            voiceEnd = end;
        }
    }
    if (GuideVoice()->IsPlaying(SOUND_VOICE)) {
        GuideVoice()->Stop(SOUND_VOICE, 200);
        StopTalking();
        SetFace(0);
    }
}

// FUNCTION: GC471 0x0060f8e0
void CVoiceTask::Term()
{
    if (state == VOICE_IDLE) {
    } else if (state == VOICE_LOADING) {
    } else if (state == VOICE_SPEAKING) {
        GuideVoice()->Stop(SOUND_VOICE, 0);
        GuideVoice()->DropVoice();
        Init();
    }
}

// FUNCTION: GC471 0x0060f940
void CVoiceTask::Update()
{
    LockGuard guard(&voiceLock);
    if (stopped) {
        lines.clear();
        END_VOICE("Voice end. [bStop]\n");
        stopped = false;
        return;
    }
    if (interrupted) {
        bool busy = false;
        if (state == VOICE_LOADING) {
            if (GuideVoice()->VoiceLoading()) {
                busy = true;
            } else {
                GuideVoice()->DropVoice();
                state = VOICE_IDLE;
            }
        } else if (state == VOICE_SPEAKING) {
            StopTalking();
            SetFace(0);
            if (GuideVoice()->IsPlaying(SOUND_VOICE)) {
                GuideVoice()->Stop(SOUND_VOICE, 200);
            }
            state = VOICE_IDLE;
        }
        if (state == VOICE_IDLE && GuideVoice()->IsPlaying(SOUND_VOICE)) {
            busy = true;
        }
        if (busy) {
            return;
        }
        interrupted = false;
    }
    if (!lines.empty()) {
        std::vector<VoiceLine>::iterator it = lines.begin();
        switch ((*it).step) {
        case LINE_NEW:
            if (GuideVoice()->IsPlaying(SOUND_VOICE)) {
                GuideVoice()->Stop(SOUND_VOICE, 200);
            }
            (*it).step++;
            break;
        case LINE_LOAD:
            if (GuideVoice()->IsPlaying(SOUND_VOICE)) {
                break;
            }
            state = VOICE_LOADING;
            if (GuideVoice()->LoadVoice((*it).name.c_str())) {
                GuideVoice()->VoiceRequested();
                (*it).step++;
            } else {
                (*it).step = LINE_END;
            }
            break;
        case LINE_WAIT:
            if (GuideVoice()->VoiceLoading()) {
                break;
            }
            (*it).step++;
            state = VOICE_SPEAKING;
            break;
        case LINE_START:
            GuideVoice()->StartVoice();
            if ((*it).moves) {
                SetFace((*it).face);
                Talk();
            }
            (*it).step++;
            break;
        case LINE_PLAYING:
            if (GuideVoice()->IsPlaying(SOUND_VOICE)) {
                break;
            }
            (*it).step++;
            break;
        case LINE_END:
            StopTalking();
            SetFace(0);
            lines.erase(it);
            state = VOICE_IDLE;
            if (lines.empty()) {
                END_VOICE("Voice end. [empty]\n");
                StopTalking();
                SetFace(0);
            }
            break;
        default:
            (*it).step++;
            break;
        }
    }
}

// FUNCTION: GC471 0x0060fd80
void CStageBgmTask::Request(int newSong, bool again, bool otherTune, bool loopTune)
{
    if (again || song != newSong) {
        next = newSong;
    }
    other = otherTune;
    loops = loopTune;
}

// FUNCTION: GC471 0x0060fdc0
bool CStageBgmTask::Settled()
{
    return state != MENU_LOADING;
}

// FUNCTION: GC471 0x0060fde0
void CStageBgmTask::Draw()
{
}

// FUNCTION: GC471 0x0060fdf0
void CStageBgmTask::Init()
{
    state = MENU_SILENT;
    step = TUNE_IDLE;
    song = -1;
    next = -1;
    other = false;
    loops = false;
    stopping = false;
}

// FUNCTION: GC471 0x0060fe40 ??1CStageBgmTask@@UAE@XZ
CStageBgmTask::~CStageBgmTask()
{
    stageBgmTask = NULL;
}

// FUNCTION: GC471 0x0060fe70 ??0CStageBgmTask@@QAE@XZ
CStageBgmTask::CStageBgmTask()
{
    stageBgmTask = this;
}

// FUNCTION: GC471 0x0060fea0
CStageBgmTask* StageBgmTask()
{
    return stageBgmTask;
}

// FUNCTION: GC471 0x0060feb0
void CStageBgmTask::Stop()
{
    GuideVoice()->Stop(SOUND_MUSIC, 1000);
    song = -1;
    next = -1;
    stopping = true;
}

// FUNCTION: GC471 0x0060fef0
void CStageBgmTask::Term()
{
    if (state == MENU_SILENT) {
    } else if (state == MENU_LOADING) {
    } else if (MENU_PLAYING) {     // the original forgot to compare
        GuideVoice()->Stop(SOUND_MUSIC, 0);
        GuideVoice()->DropMusic();
        Init();
    }
}

// FUNCTION: GC471 0x0060ff50
void CStageBgmTask::Update()
{
    if (step == TUNE_IDLE) {
        state = MENU_SILENT;
        if (stopping) {
            if (!GuideVoice()->IsPlaying(SOUND_MUSIC)) {
                GuideVoice()->DropMusic();
                stopping = false;
            }
        } else if (next != -1) {
            state = MENU_LOADING;
            song = next;
            next = -1;
            if (GuideVoice()->IsPlaying(SOUND_MUSIC)) {
                GuideVoice()->Stop(SOUND_MUSIC, 300);
            }
            step++;
        }
    } else if (step < TUNE_LOAD) {
        step++;
    } else if (step == TUNE_LOAD) {
        if (!GuideVoice()->IsPlaying(SOUND_MUSIC)) {
            if (next != -1 || stopping) {
                step = TUNE_IDLE;
            } else {
                SongData* row = Avatars()->Song(song);
                if (row == NULL || !GuideVoice()->LoadMusic(row->folder, row->music[0], row->shots[0], row->musicVolume[0] / 100.0f,
                                                            row->shotVolume[0] / 100.0f, true)) {
                    step = TUNE_MENU;
                } else {
                    GuideVoice()->MusicRequested();
                    step++;
                }
            }
        }
    } else if (step == TUNE_WAIT) {
        if (!GuideVoice()->MusicLoading()) {
            state = MENU_PLAYING;
            step++;
        }
    } else if (step == TUNE_START) {
        if (next == -1 && !stopping) {
            GuideVoice()->SeekMusic(Avatars()->Song(song)->previewStart);
            GuideVoice()->StartMusic(300, false);
        }
        step++;
    } else if (step == TUNE_PLAYING) {
        if (next != -1 || stopping) {
            step = TUNE_IDLE;
        } else if (GuideVoice()->Position(SOUND_MUSIC) >= Avatars()->Song(song)->previewEnd) {
            GuideVoice()->Stop(SOUND_MUSIC, 1000);
            step++;
        }
    } else if (step == TUNE_ENDING) {
        if (next != -1 || stopping) {
            step = TUNE_IDLE;
        } else if (!GuideVoice()->IsPlaying(SOUND_MUSIC)) {
            step++;
        }
    } else if (step == TUNE_MENU) {
        if (next != -1 || stopping) {
            step = TUNE_IDLE;
        } else {
            state = MENU_LOADING;
            if (!other) {
                GuideVoice()->LoadListedMusic(0, false);
            } else {
                GuideVoice()->LoadListedMusic(2, false);
            }
            GuideVoice()->MusicRequested();
            step++;
        }
    } else if (step == TUNE_MENU_WAIT) {
        if (!GuideVoice()->MusicLoading()) {
            state = MENU_PLAYING;
            step++;
        }
    } else if (step == TUNE_MENU_START) {
        if (next == -1 && !stopping) {
            GuideVoice()->SeekMusic(0);
            GuideVoice()->StartMusic(1000, loops);
        }
        step++;
    } else if (step == TUNE_MENU_PLAYING) {
        if (next != -1 || stopping) {
            step = TUNE_IDLE;
        }
    }
}

// FUNCTION: GC471 0x00616a00
void CAuditionGameSE::Reset()
{
    time = -1.0f;
}

// FUNCTION: GC471 0x00616a20 ??1CAuditionGameSE@@UAE@XZ
CAuditionGameSE::~CAuditionGameSE()
{
}

// FUNCTION: GC471 0x00616a40 ??0CAuditionGameSE@@QAE@XZ
CAuditionGameSE::CAuditionGameSE()
{
    Reset();
}

// FUNCTION: GC471 0x00616a60
void CAuditionGameSE::Update()
{
    if (time < 0.0f) {
        return;
    }
    float adlibNo = 0.2f;
    float first = 0.6f;
    float second = 1.0f;
    float beforeInfo = time;
    time += TheTimer()->Seconds();
    if (beforeInfo < adlibNo && time >= adlibNo) {
        GuideVoice()->Play(0);
    } else if (beforeInfo < first && time >= first) {
        GuideVoice()->PlayFreeTap(true, 0);
    } else if (beforeInfo < second && time >= second) {
        GuideVoice()->PlayFreeTap(false, 0);
    }
}

// FUNCTION: GC471 0x00616b50
void CAuditionGameSE::Start(int tapSound)
{
    GuideVoice()->SetTapSound(tapSound);
    time = 0.0f;
}

// Written by the compiler for the virtual destructors.
// FUNCTION: GC471 0x00427810 ??_GCAuditionGameSE@@UAEPAXI@Z
// FUNCTION: GC471 0x00429030 ??_GCStageBgmTask@@UAEPAXI@Z
// FUNCTION: GC471 0x00429110 ??_GCVoiceTask@@UAEPAXI@Z
// FUNCTION: GC471 0x004299f0 ??0VoiceLine@@QAE@ABU0@@Z
