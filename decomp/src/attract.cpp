/**
 * @file
 * The screens of the attract loop besides the title, see attract.h.
 */
#include "attract.h"
#include "catalog.h"
#include "view.h"

int RandomGuide();                 // selectgame.cpp

/**
 * Makes a matrix that changes nothing.
 * @param[out] matrix  The matrix.
 * @callers CNewsTask::Draw(), CGameOverTask::Draw(), CSelectGameTask::Draw()
 */
// EXTERN: GC471 0x00425e50
void SetIdentity(D3DXMATRIX* matrix);

/** Keeps the script waiting while the task closes. */
static SeqCommand waitForever[] = {
    SeqDelay(1000.0f),
    SeqSkip(-1),
};

// ---- The logos

// FUNCTION: GC471 0x00427700
const char* CSignatureTask::ConfigPath()
{
    if (Region() == 0) {
        return "data/task_cfg/signature.cfg";
    } else {
        return "data/task_cfg/signature_eng.cfg";
    }
}

// FUNCTION: GC471 0x00666ec0
void CSignatureTask::Close()
{
    CSeqTaskBase::Close();
}

// FUNCTION: GC471 0x00666ee0
void CSignatureTask::Draw()
{
    CSeqTaskBase::Draw();
}

// FUNCTION: GC471 0x00666f00
CSignatureTask::~CSignatureTask()
{
}

// FUNCTION: GC471 0x00666f30
void CSignatureTask::Init()
{
    CSeqTaskBase::Init();
    CVarArray* row = config->Table("MovieList")->At(0)->Row();
    ConvertText(row->Text(0), -1, movieFile, 128);
}

// FUNCTION: GC471 0x00666f90
CSignatureTask::CSignatureTask()
{
}

// FUNCTION: GC471 0x00666fd0
void CSignatureTask::OnFrameLabel(Anim::Instance* clip, Anim::Frame* frame)
{
    if (CompareText(frame->name, "tg_VC2_009b") == 0) {
        VoiceTask()->Say(VOICE_SYSTEM, GuestNavigator(), 2, 0, 0, true, -1, NULL);
    } else if (CompareText(frame->name, "tg_VC2_010") == 0) {
        VoiceTask()->Say(VOICE_SYSTEM, GuestNavigator(), 2, 1, 0, true, -1, NULL);
    }
    CSeqTaskBase::OnFrameLabel(clip, frame);
}

// FUNCTION: GC471 0x00667060
void CSignatureTask::Term()
{
    VoiceTask()->Stop();
    CSeqTaskBase::Term();
}

/** Lets the cabinet's lamps breathe, one turn every 2 seconds. Our program has no lamps. */
// FUNCTION: GC471 0x006671f0
static void IdleLights(CSeq_Base* script)
{
    Voice()->Idle(0);
}

/** Runs CSignatureTask: the logo of Taito, then that of ZUNTATA, each for 2 seconds. */
// GLOBAL: GC471 0x007f5e38
static SeqCommand signatureScript[] = {
    SeqDo(IdleLights),
    SeqPlay("jf_tto_start"),
    SeqWaitLabel("tg_tto_start"),
    SeqDelay(2.0f),
    SeqPlay("jf_tto_end"),
    SeqWaitLabel("tg_tto_end"),
    SeqDo(IdleLights),
    SeqPlay("jf_zntt_start"),
    SeqWaitLabel("tg_zntt_start"),
    SeqDelay(2.0f),
    SeqPlay("jf_zntt_end"),
    SeqWaitLabel("tg_zntt_end"),
    SeqDo(CloseTask),
    SeqGo(waitForever),
};

// FUNCTION: GC471 0x00667080
void CSignatureTask::Update()
{
    switch (state) {
    case TASK_LOADED:
        {
            SeqSetup setup = { signatureScript, 0.0f, 0.0f, 0.0f, 0, 1, 1, 0, movieFile, "", 0 };
            CSeq_Base* script = new CSeq_Base;
            script->Setup(this, &setup);
            scripts.push_back(script);
        }
        state = TASK_RUNNING;
        break;
    }
    CSeqTaskBase::Update();
}

// ---- The notice

// FUNCTION: GC471 0x00425e70
const char* CNoticeTask::ConfigPath()
{
    if (Region() == 0) {
        return "data/task_cfg/notice.cfg";
    } else {
        return "data/task_cfg/notice_eng.cfg";
    }
}

/** The network service, only what the notice needs. The same object as NetFiles() and ThisMachine(). */
class NetworkState {
public:
    /**
     * 1 once the network's thread has got through its first attempt. Our program always says 1.
     * @unsure Whether that includes a machine without a connection. The thread 0059E0C0 sets it in several branches,
     *         but is not decompiled.
     */
    // EXTERN: GC471 0x00425ef0
    int Ready();
};

/** Waits until the network's thread has got through its start, see NetworkState::Ready(). */
// FUNCTION: GC471 0x006543d0
static int WaitNetwork(CSeq_Base* script)
{
    int done = 0;
    if (((NetworkState*)NetFiles())->Ready() == 1) {
        done = 1;
    }
    return done;
}

// FUNCTION: GC471 0x00654400
void CNoticeTask::Close()
{
    CSeqTaskBase::Close();
}

// FUNCTION: GC471 0x00654420
void CNoticeTask::Draw()
{
    CSeqTaskBase::Draw();
}

// FUNCTION: GC471 0x00654440
void CNoticeTask::Term()
{
    CSeqTaskBase::Term();
}

// FUNCTION: GC471 0x00654460
CNoticeTask::~CNoticeTask()
{
}

// FUNCTION: GC471 0x00654490
CNoticeTask::CNoticeTask()
{
}

/** Lets a navigator picked by chance say one of two lines of welcome, before the first turn of the loop. */
// FUNCTION: GC471 0x00654640
static void SayWelcome(CSeq_Base* script)
{
    if (LoopCount() == -1) {
        VoiceTask()->Say(VOICE_SYSTEM, RandomGuide(), 0, RandomNumber() & 1, 0, true, -1, NULL);
    }
}

/** Runs CNoticeTask: shows the notice for 2 seconds, or longer until WaitNetwork() is content. */
// GLOBAL: GC471 0x007f4758
static SeqCommand noticeScript[] = {
    SeqPlay("jf_notice_start"),
    SeqWaitLabel("tg_notice_start"),
    SeqDo(SayWelcome),
    SeqDelay(2.0f),
    SeqWait(WaitNetwork),
    SeqPlay("jf_notice_end"),
    SeqWaitLabel("tg_notice_end"),
    SeqDo(CloseTask),
    SeqGo(waitForever),
};

// FUNCTION: GC471 0x006544d0
void CNoticeTask::Update()
{
    switch (state) {
    case TASK_LOADED:
        {
            SeqSetup setup = { noticeScript, 0.0f, 0.0f, 0.0f, 0, 1, 1, 0, movieFile, "", 0 };
            CSeq_Base* script = new CSeq_Base;
            script->Setup(this, &setup);
            scripts.push_back(script);
        }
        state = TASK_RUNNING;
        break;
    }
    CSeqTaskBase::Update();
}

// FUNCTION: GC471 0x00654680
void CNoticeTask::Init()
{
    CSeqTaskBase::Init();
    CVarArray* row = config->Table("MovieList")->At(0)->Row();
    ConvertText(row->Text(0), -1, movieFile, 128);
    Common2D()->netOut->Show();
    Common2D()->netIn->Show();
    Voice()->Idle(0);
}

// ---- News

/** Goes to the next picture. Goes on at once. */
// FUNCTION: GC471 0x006184a0
static int NextNews(CSeq_Base* script)
{
    CNewsTask* task = (CNewsTask*)script->task;
    task->current++;
    return 1;
}

/** Begins to fade the picture out, over 10 frames. Goes on at once. */
// FUNCTION: GC471 0x006184d0
static int FadeOut(CSeq_Base* script)
{
    CNewsTask* task = (CNewsTask*)script->task;
    task->shown = false;
    task->fadeFrames = 10.0f;
    return 1;
}

/** Begins to fade the picture in, over 10 frames. Goes on at once. */
// FUNCTION: GC471 0x00618500
static int FadeIn(CSeq_Base* script)
{
    CNewsTask* task = (CNewsTask*)script->task;
    task->shown = true;
    task->fadeFrames = 10.0f;
    return 1;
}

/** Whether every picture was shown. */
// FUNCTION: GC471 0x00618530
static int NoMoreNews(CSeq_Base* script)
{
    CNewsTask* task = (CNewsTask*)script->task;
    if (task->current < (int)task->pictures.size()) {
        return 0;
    } else {
        return 1;
    }
}

/** Hides the coin prompt. Goes on at once. */
// FUNCTION: GC471 0x00618570
static int HideInsert(CSeq_Base* script)
{
    Common2D()->HideInsert();
    return 1;
}

// FUNCTION: GC471 0x00618590
void CNewsTask::Close()
{
    CSeqTaskBase::Close();
}

// FUNCTION: GC471 0x006185b0
CNewsTask::~CNewsTask()
{
}

// FUNCTION: GC471 0x006185f0
int CNewsTask::NoChildren()
{
    for (unsigned i = 0; i < pictures.size(); i++) {
        if (!pictures.at(i)->IsLoaded()) {
            return 0;
        }
    }
    return CSeqTaskBase::NoChildren();
}

// FUNCTION: GC471 0x00618660
void CNewsTask::Term()
{
    for (unsigned i = 0; i < pictures.size(); i++) {
        if (pictures.at(i) != NULL) {
            pictures.at(i)->Unknown();
            pictures.at(i) = NULL;
        }
    }
    Common2D()->HideInsert();
    CSeqTaskBase::Term();
}

// FUNCTION: GC471 0x00618700
void CNewsTask::Draw()
{
    if (state == TASK_RUNNING && current < (int)pictures.size()) {
        float alpha = 0.0f;
        if (fadeFrames > 0.0f) {
            alpha = fadeFrames / 10.0f;
            if (shown) {
                alpha = 1.0f - alpha;
            }
            fadeFrames -= 1.0f;
        } else if (shown) {
            alpha = 1.0f;
        }
        if (alpha > 0.0f) {
            DrawList* list;
            Lists()->Take(&list);
            float shiftX = 0.1f / 720.0f;
            float shiftY = 0.1f / 1280.0f;
            FloatRect place;
            place.left = 0.0f - 0.1f;
            place.top = 0.0f - 0.1f;
            place.right = 720.0f - 0.1f;
            place.bottom = 1280.0f - 0.1f;
            FloatRect part;
            part.left = 0.0f + shiftX;
            part.top = 0.0f + shiftY;
            part.right = 720.0f / 1024.0f + shiftX;
            part.bottom = 1280.0f / 2048.0f + shiftY;
            QuadCall quad;
            quad.kind = 0;
            quad.rects[0] = place;
            quad.rects[1] = part;
            quad.color = DebugColor(255, 255, 255, (unsigned char)(alpha * 255.0f)).value;
            quad.texture = pictures.at(current)->Get(NULL, NULL);
            SetIdentity(&quad.matrix);
            AddQuad(list, 1400.0f, quad);
            Lists()->Give(list);
        }
    }
    CSeqTaskBase::Draw();
}

// FUNCTION: GC471 0x00618f30
void CNewsTask::Init()
{
    CSeqTaskBase::Init();
    Voice()->Idle(0);
    loading = 0;
    current = 0;
    shown = false;
    fadeFrames = 0.0f;
    voice = 0;
}

/** Shows the coin prompt. If the network sent pictures, GuestNavigator() mentions the news once. Goes on at once. */
// FUNCTION: GC471 0x00618f90
static int SayNews(CSeq_Base* script)
{
    Common2D()->ShowInsert(1);
    CNewsTask* task = (CNewsTask*)script->task;
    if (task->voice == 1) {
        VoiceTask()->Say(VOICE_SYSTEM, GuestNavigator(), 3, 21, 0, true, -1, NULL);
        task->voice = 2;
    }
    return 1;
}

/** Runs CNewsTask: each picture for 15 seconds, then closes. */
// GLOBAL: GC471 0x007f4338
static SeqCommand newsScript[] = {
    SeqIfSkip(NoMoreNews, 10),
    SeqWait(FadeIn),
    SeqDelay(0.5f),
    SeqWait(SayNews),
    SeqDelay(15.0f),
    SeqWait(HideInsert),
    SeqWait(FadeOut),
    SeqDelay(0.5f),
    SeqWait(NextNews),
    SeqSkip(-9),
    SeqDo(CloseTask),
    SeqGo(waitForever),
};

// FUNCTION: GC471 0x006189d0
CNewsTask::CNewsTask()
{
}

// FUNCTION: GC471 0x00618a50
void CNewsTask::Update()
{
    switch (state) {
    case TASK_LOADED:
        switch (loading) {
        case 0:
            {
                ResourceBoostTexture* picture;
                if (!Exp()->noSpecialGame) {
                    if (strlen(NetFiles()->Picture(0)) != 0) {
                        picture = OpenPicture(NetFiles()->Picture(0), NULL, 0, 0);
                        picture->Request();
                        pictures.push_back(picture);
                        if (voice == 0) {
                            voice = 1;
                        }
                    }
                    for (int i = 2; i <= 9; i++) {
                        if (strlen(NetFiles()->Picture(i)) != 0) {
                            picture = OpenPicture(NetFiles()->Picture(i), NULL, 0, 0);
                            picture->Request();
                            pictures.push_back(picture);
                            if (voice == 0) {
                                voice = 1;
                            }
                        }
                    }
                }
                if (pictures.empty()) {
                    if (Options()->online && !Exp()->noSpecialGame) {
                        if (Region() == 0) {
                            picture = OpenPicture("data/2d_boost/news/news_big_online.png", NULL, 0, 0);
                        } else {
                            picture = OpenPicture("data/2d_boost/news/news_big_online_eng.png", NULL, 0, 0);
                        }
                    } else if (Region() == 0) {
                        picture = OpenPicture("data/2d_boost/news/news_big_offline.png", NULL, 0, 0);
                    } else {
                        picture = OpenPicture("data/2d_boost/news/news_big_offline_eng.png", NULL, 0, 0);
                    }
                    picture->Request();
                    pictures.push_back(picture);
                }
            }
            loading++;
            break;
        case 1:
            {
                bool ready = true;
                for (unsigned i = 0; i < pictures.size(); i++) {
                    if (!pictures.at(i)->IsLoaded()) {
                        ready = false;
                        break;
                    }
                }
                if (ready) {
                    loading++;
                }
            }
            break;
        case 2:
            {
                SeqSetup setup = { newsScript, 0.0f, 0.0f, 0.0f, 0, 1, 1, 0, "", "", 0 };
                CSeq_Base* script = new CSeq_Base;
                script->Setup(this, &setup);
                scripts.push_back(script);
            }
            state = TASK_RUNNING;
            break;
        }
        break;
    }
    CSeqTaskBase::Update();
}

// ---- The demo

/** How many steps of the catch phrases are done, 0 to 14. Index of the next one in #phraseTimes. */
// GLOBAL: GC471 0x007da828
static int phrase;
/** Seconds since the demo's song began. */
// GLOBAL: GC471 0x007da82c
static float demoTime;
/** Which demo song is next, from 0. Counts to ExpConfig::demoSongCount, 10 in the game data. */
// GLOBAL: GC471 0x007f2468
static int demoSong;

/** When each step of ShowPhrases() comes in Japan, in seconds of the song. The last entry is never reached. */
// GLOBAL: GC471 0x006f0b30
static const float phraseTimes[15] = {
    6.0f, 7.0f, 14.0f, 16.0f, 23.0f, 25.0f, 32.0f, 34.0f, 41.0f, 43.0f, 50.0f, 52.0f, 59.0f, 66.0f, 72.0f
};
/** The same for other regions. The two entries of 99 seconds are skipped, the last one is never reached. */
// GLOBAL: GC471 0x006f0b6c
static const float phraseTimesAbroad[15] = {
    6.0f, 7.0f, 14.0f, 16.0f, 23.0f, 25.0f, 32.0f, 34.0f, 41.0f, 43.0f, 99.0f, 99.0f, 50.0f, 57.0f, 63.0f
};

// FUNCTION: GC471 0x00424f90
const char* CDemoPlayTask::ConfigPath()
{
    if (Region() == 0) {
        return "data/task_cfg/demoplay.cfg";
    } else if (Region() == 1) {
        return "data/task_cfg/demoplay_eng_rtm.cfg";
    } else {
        return "data/task_cfg/demoplay_eng.cfg";
    }
}

// FUNCTION: GC471 0x00667210
void CDemoPlayTask::Close()
{
    CSeqTaskBase::Close();
}

// FUNCTION: GC471 0x00667230
CDemoPlayTask::~CDemoPlayTask()
{
}

// FUNCTION: GC471 0x00667260
void CDemoPlayTask::Init()
{
    CSeqTaskBase::Init();
    CVarArray* row = config->Table("MovieList")->At(0)->Row();
    ConvertText(row->Text(0), -1, movieFile, 128);
}

// FUNCTION: GC471 0x006672c0
CDemoPlayTask::CDemoPlayTask()
{
}

static int LoadDemo(CSeq_Base* script);
static int WaitDemoSong(CSeq_Base* script);
static int RunDemo(CSeq_Base* script);

/** Runs CDemoPlayTask: loads a song, plays it for about a minute, closes. */
// GLOBAL: GC471 0x007f3140
static SeqCommand demoScript[] = {
    SeqWait(LoadDemo),
    SeqWait(WaitDemoSong),
    SeqWait(RunDemo),
    SeqDelay(1.0f),
    SeqDo(CloseTask),
    SeqGo(waitForever),
};

// FUNCTION: GC471 0x00667300
void CDemoPlayTask::Update()
{
    switch (state) {
    case TASK_LOADED:
        {
            SeqSetup setup = { demoScript, 0.0f, 0.0f, 0.0f, 0, 1, 1, 0, movieFile, "", 0 };
            CSeq_Base* script = new CSeq_Base;
            script->Setup(this, &setup);
            scripts.push_back(script);
        }
        state = TASK_RUNNING;
        break;
    }
    CSeqTaskBase::Update();
}

/**
 * Shows and says the catch phrases of the game while the demo runs.
 *
 * At most one step per frame. In Japan navigator 33 says five phrases, elsewhere navigator 1 says four. Then the music
 * fades out in a second.
 * @param script  The demo's script, for its movie.
 * @return True at the end of the demo, after 66 seconds in Japan and 57 elsewhere.
 * @callers RunDemo()
 */
// FUNCTION: GC471 0x00667470
static bool ShowPhrases(CSeq_Base* script)
{
    float next = 0.0f;
    if (Region() == 0) {
        next = phraseTimes[phrase];
    } else {
        next = phraseTimesAbroad[phrase];
    }
    if (next <= demoTime) {
        phrase++;
        if (Region() != 0 && phrase == 10) {
            phrase = 12;
        }
        switch (phrase) {
        case 1:
            script->Movie()->Goto("jf_catch_start");
            break;
        case 2:
            if (Region() == 0) {
                script->Movie()->Goto("jf_catchcopy01_start");
            } else {
                script->Movie()->Goto("jf_catchcopy01_start");
            }
            if (Region() == 0) {
                VoiceTask()->Say(VOICE_SYSTEM, 33, 3, 0, 0, true, -1, NULL);
            } else {
                VoiceTask()->Say(VOICE_SYSTEM, 1, 3, 0, 0, true, -1, NULL);
            }
            break;
        case 3:
            if (Region() == 0) {
                script->Movie()->Goto("jf_catchcopy01_end");
            } else {
                script->Movie()->Goto("jf_catchcopy01_end");
            }
            break;
        case 4:
            if (Region() == 0) {
                script->Movie()->Goto("jf_catchcopy02_start");
            } else {
                script->Movie()->Goto("jf_catchcopy03_start");
            }
            if (Region() == 0) {
                VoiceTask()->Say(VOICE_SYSTEM, 33, 3, 1, 0, true, -1, NULL);
            } else {
                VoiceTask()->Say(VOICE_SYSTEM, 1, 3, 1, 0, true, -1, NULL);
            }
            break;
        case 5:
            if (Region() == 0) {
                script->Movie()->Goto("jf_catchcopy02_end");
            } else {
                script->Movie()->Goto("jf_catchcopy03_end");
            }
            break;
        case 6:
            if (Region() == 0) {
                script->Movie()->Goto("jf_catchcopy03_start");
            } else {
                script->Movie()->Goto("jf_catchcopy04_start");
            }
            if (Region() == 0) {
                VoiceTask()->Say(VOICE_SYSTEM, 33, 3, 2, 0, true, -1, NULL);
            } else {
                VoiceTask()->Say(VOICE_SYSTEM, 1, 3, 5, 0, true, -1, NULL);
            }
            break;
        case 7:
            if (Region() == 0) {
                script->Movie()->Goto("jf_catchcopy03_end");
            } else {
                script->Movie()->Goto("jf_catchcopy04_end");
            }
            break;
        case 8:
            if (Region() == 0) {
                script->Movie()->Goto("jf_catchcopy04_start");
            } else {
                script->Movie()->Goto("jf_catchcopy05_start");
            }
            if (Region() == 0) {
                VoiceTask()->Say(VOICE_SYSTEM, 33, 3, 3, 0, true, -1, NULL);
            } else {
                VoiceTask()->Say(VOICE_SYSTEM, 1, 3, 6, 0, true, -1, NULL);
            }
            break;
        case 9:
            if (Region() == 0) {
                script->Movie()->Goto("jf_catchcopy04_end");
            } else {
                script->Movie()->Goto("jf_catchcopy05_end");
            }
            break;
        case 10:
            if (Region() == 0) {
                script->Movie()->Goto("jf_catchcopy05_start");
            }
            if (Region() == 0) {
                VoiceTask()->Say(VOICE_SYSTEM, 33, 3, 4, 0, true, -1, NULL);
            }
            break;
        case 11:
            if (Region() == 0) {
                script->Movie()->Goto("jf_catchcopy05_end");
            }
            break;
        case 12:
            script->Movie()->Goto("jf_catch_end");
            break;
        case 13:
            GuideVoice()->Stop(SOUND_MUSIC, 1000);
            break;
        case 14:
            return true;
        }
    }
    return false;
}

/** One row of the network's hit chart. 0x2A0 bytes. The same as in `selectmusic.cpp`. */
struct SongRanking {
    char unknown000[8];            ///< Not used here.
    int song;                      ///< +008 Song id, 0 for an empty row.
    char unknown00C[0x294];        ///< Not used here.
};
/** The hit chart, the most played song first. */
typedef std::vector<SongRanking> SongRankings;

/**
 * The song that is due in the demo.
 *
 * Taken from the network's hit chart, without songs that cannot be played here. When the chart is shorter than
 * #demoSong, or missing as in our program, it is from the list `DemoPlayStageList` in `expconfig.cfg`.
 * @return Song id.
 * @callers LoadDemo()
 */
// FUNCTION: GC471 0x006678c0
static int ChooseDemoSong()
{
    CNesysCommTask* session = CurrentSession();
    SongRankings songs;
    if (Options()->online && session->Ranking4() != NULL) {
        songs = *(SongRankings*)session->Ranking4();
    }
    SongRankings::iterator rowNo = songs.begin();
    while (rowNo != songs.end()) {
        int song = rowNo->song;
        if (!Event()->HasSong(song) && !session->IsMusicOpen(song) && !session->IsMusicEarly(song)) {
            rowNo = songs.erase(rowNo);
        } else if (song == 0 || Avatars()->Song(song) == NULL) {
            rowNo = songs.erase(rowNo);
        } else if (Region() != 0 && !Avatars()->Song(song)->overseas) {
            rowNo = songs.erase(rowNo);
        } else {
            ++rowNo;
        }
    }
    if (demoSong < (int)songs.size()) {
        return songs.at(demoSong).song;
    } else {
        return Exp()->demoSongs.at(demoSong);
    }
}

// FUNCTION: GC471 0x00667b00
void CDemoPlayTask::Term()
{
    VoiceTask()->Stop();
    Tune()->Free();
    Options()->Reset();
    Common2D()->HideDemo();
    Common2D()->HideInsert();
    CSeqTaskBase::Term();
}

/**
 * Chooses the next song and starts loading it, on Simple, without item and in the kind of game for the demo.
 *
 * Goes on at once.
 */
// FUNCTION: GC471 0x00667b50
static int LoadDemo(CSeq_Base* script)
{
    int song = ChooseDemoSong();
    Options()->players = 1;
    Options()->localPlayer = 0;
    Options()->controllers = 6;
    Options()->avatarId = 0;
    PlayerOf(Options()->localPlayer)->SetAvatarId(Options()->avatarId);
    Options()->titleId = 0;
    PlayerOf(Options()->localPlayer)->SetTitleId(Options()->titleId);
    Options()->navigatorId = 0;
    Options()->stageId = song;
    Options()->unknownCCC = -1;
    Options()->difficulty = 0;
    Options()->itemMode = 0;
    Options()->skinId = 0;
    Options()->soundId = 0;
    Tune()->Start();
    demoTime = 0.0f;
    phrase = 0;
    demoSong = (demoSong + 1) % Exp()->demoSongCount;
    return 1;
}

// FUNCTION: GC471 0x00667cb0
int CDemoPlayTask::NoChildren()
{
    if (!Tune()->Interruptible()) {
        Tune()->Run();
        return 0;
    }
    return CSeqTaskBase::NoChildren();
}

/** Runs song and phrases, one frame at a time, until ShowPhrases() ends the demo. */
// FUNCTION: GC471 0x00667cf0
static int RunDemo(CSeq_Base* script)
{
    Tune()->Run();
    demoTime += AppTimer()->Seconds();
    if (ShowPhrases(script)) {
        Common2D()->HideDemo();
        Common2D()->HideInsert();
        return 1;
    } else {
        return 0;
    }
}

/** Loads the song and waits until it plays (`STEP_PLAY`, 18). Then shows the demo sign and the coin prompt. */
// FUNCTION: GC471 0x00667d50
static int WaitDemoSong(CSeq_Base* script)
{
    Tune()->Run();
    if (Tune()->Step() == 18) {
        Common2D()->ShowDemo();
        Common2D()->ShowInsert(2);
        return 1;
    } else {
        return 0;
    }
}

// FUNCTION: GC471 0x00667da0
void CDemoPlayTask::Draw()
{
    Tune()->QueueDraw();
    CSeqTaskBase::Draw();
}

// Written by the compiler for the virtual destructors.
// FUNCTION: GC471 0x00425090 ??_GCDemoPlayTask@@UAEPAXI@Z
// FUNCTION: GC471 0x00425370 ??_ECDemoPlayTask@@WCI@AEPAXI@Z
// FUNCTION: GC471 0x00425380 ??_ECDemoPlayTask@@WEI@AEPAXI@Z
// FUNCTION: GC471 0x00425b40 ??_GCNewsTask@@UAEPAXI@Z
// FUNCTION: GC471 0x00425da0 ??_ECNewsTask@@WCI@AEPAXI@Z
// FUNCTION: GC471 0x00425db0 ??_ECNewsTask@@WEI@AEPAXI@Z
// FUNCTION: GC471 0x00425ea0 ??_GCNoticeTask@@UAEPAXI@Z
// FUNCTION: GC471 0x00425ed0 ??_ECNoticeTask@@WCI@AEPAXI@Z
// FUNCTION: GC471 0x00425ee0 ??_ECNoticeTask@@WEI@AEPAXI@Z
// FUNCTION: GC471 0x00427730 ??_GCSignatureTask@@UAEPAXI@Z
// FUNCTION: GC471 0x00427760 ??_ECSignatureTask@@WCI@AEPAXI@Z
// FUNCTION: GC471 0x00427770 ??_ECSignatureTask@@WEI@AEPAXI@Z
