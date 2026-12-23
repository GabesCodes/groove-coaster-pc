/**
 * @file
 * The game over screen: news, the navigator's goodbye and the last requests to the network. See gameover.h.
 */
#include "gameover.h"
#include "gametask.h"

/** True while a CGameMainTask exists. Set in `gametask.cpp`. */
extern bool inSong;

/**
 * Makes a matrix that changes nothing.
 * @param[out] matrix  The matrix.
 * @callers CGameOverTask::Draw(), CNewsTask::Draw(), CSelectGameTask::Draw()
 */
// EXTERN: GC471 0x00425e50
void SetIdentity(D3DXMATRIX* matrix);

/** Seconds until the screen may close. Set by EndSession(), counted down by WaitGoodbye(). */
// GLOBAL: GC471 0x007da834
static float goodbyeTime;

// FUNCTION: GC471 0x0042a1e0
const char* CGameOverTask::ConfigPath()
{
    if (Region() == 0) {
        return "data/task_cfg/gameover.cfg";
    } else {
        return "data/task_cfg/gameover_eng.cfg";
    }
}

// FUNCTION: GC471 0x0060d6f0
int CGameOverTask::NoChildren()
{
    if (news != NULL && !news->IsLoaded()) {
        return 0;
    }
    return CSeqTaskBase::NoChildren();
}

// FUNCTION: GC471 0x0060d730
void CGameOverTask::Close()
{
    CSeqTaskBase::Close();
}

// FUNCTION: GC471 0x0060da30
CGameOverTask::~CGameOverTask()
{
}

// FUNCTION: GC471 0x0060da60
CGameOverTask::CGameOverTask()
{
}

// FUNCTION: GC471 0x0060d750
void CGameOverTask::Draw()
{
    if (state == TASK_RUNNING) {
        float alpha = 0.0f;
        if (newsFrames > 0.0f) {
            alpha = newsFrames / 10.0f;
            if (newsShown) {
                alpha = 1.0f - alpha;
            }
            newsFrames -= 1.0f;
        } else if (newsShown) {
            alpha = 1.0f;
        }
        if (alpha > 0.0f) {
            DrawList* list;
            Lists()->Take(&list);
            float shiftX = 0.1f / 720.0f;
            float shiftY = 0.1f / 1280.0f;
            FloatRect place;
            place.left = 64.0f - 0.1f;
            place.top = 560.0f - 0.1f;
            place.right = 656.0f - 0.1f;
            place.bottom = 944.0f - 0.1f;
            FloatRect part;
            part.left = 0.0f + shiftX;
            part.top = 0.0f + shiftY;
            part.right = 592.0f / 1024.0f + shiftX;
            part.bottom = 384.0f / 512.0f + shiftY;
            QuadCall quad;
            quad.kind = 0;
            quad.rects[0] = place;
            quad.rects[1] = part;
            quad.color = DebugColor(255, 255, 255, (unsigned char)(alpha * 255.0f)).value;
            quad.texture = news->Get(NULL, NULL);
            SetIdentity(&quad.matrix);
            AddQuad(list, 1400.0f, quad);
            Lists()->Give(list);
        }
    }
    CSeqTaskBase::Draw();
}

/** Opens the tunnel. Goes on at once. */
// FUNCTION: GC471 0x0060d6d0
static int OpenBackground(CSeq_Base* script)
{
    Common3D()->Open(1);
    return 1;
}

/** Closes the tunnel. Goes on at once. */
// FUNCTION: GC471 0x0060d6b0
static int CloseBackground(CSeq_Base* script)
{
    Common3D()->Close();
    return 1;
}

/** Waits until the request of SaveChoices() (10) is over and the saving sign is gone. */
// FUNCTION: GC471 0x0060d9f0
static int ChoicesSaved(CSeq_Base* script)
{
    Session* session = CurrentSession();
    if (session->RequestState(10) == 4 && !session->IsBusy()) {
        return 1;
    }
    return 0;
}

/** Tells the network that the player has left, and gives the goodbye 5.5 seconds. Goes on at once. */
// FUNCTION: GC471 0x0060daa0
static int EndSession(CSeq_Base* script)
{
    Session* session = CurrentSession();
    session->RequestFinish();
    goodbyeTime = 5.5f;
    return 1;
}

// FUNCTION: GC471 0x0060dad0
void CGameOverTask::OnFrameLabel(Anim::Instance* clip, Anim::Frame* frame)
{
    if (CompareText(frame->name, "tg_news_start") == 0) {
        newsShown = true;
        newsFrames = 10.0f;
    } else if (CompareText(frame->name, "tg_news_end") == 0) {
        newsShown = false;
        newsFrames = 10.0f;
    }
    CSeqTaskBase::OnFrameLabel(clip, frame);
}

/** Goodbyes of a navigator who has the full set of lines, see SpeaksAbroad(). LoopCount() picks one in turn. */
// GLOBAL: GC471 0x006ee10c
static const int kGoodbyes[2] = { 1, 2 };

/**
 * Lets the navigator say goodbye. True for a guest, for whom the script leaves out the word that all is saved.
 *
 * A guest, or a player without the network, hears GuestNavigator(). Everybody else hears the navigator they chose.
 */
// FUNCTION: GC471 0x0060deb0
static int SayGoodbye(CSeq_Base* script)
{
    Session* session = CurrentSession();
    if (!Options()->online || !session->SignedIn()) {
        VoiceTask()->Say(VOICE_NAVIGATOR, GuestNavigator(), 20, 4, 0, true, -1, NULL);
    } else if (SpeaksAbroad(Options()->navigatorId)) {
        int line = kGoodbyes[(unsigned)LoopCount() % 2];
        VoiceTask()->Say(VOICE_NAVIGATOR, Options()->navigatorId, 20, line, 0, true, -1, NULL);
    } else {
        VoiceTask()->Say(VOICE_SYSTEM, Options()->navigatorId, 20, 0, 0, true, -1, NULL);
    }
    return session->SignedIn() == 0 ? 1 : 0;
}

/**
 * Waits until the 5.5 seconds are over and the request of EndSession() (11) is done.
 *
 * A button on either booster ends the 5.5 seconds, but not the request. Fades the sound effects out in the end.
 */
// FUNCTION: GC471 0x0060dfa0
static int WaitGoodbye(CSeq_Base* script)
{
    Session* session = CurrentSession();
    if (goodbyeTime > 0.0f) {
        goodbyeTime = max(goodbyeTime - AppTimer()->Seconds(), 0.0f);
        if (Inputs()->IsAnyPressed(EITHER_BUTTON, -1)) {
            goodbyeTime = 0.0f;
        }
    }
    if (goodbyeTime <= 0.0f && session->RequestState(11) == 4 && !session->IsBusy()) {
        GuideVoice()->Stop(SOUND_EFFECT, 500);
        return 1;
    }
    return 0;
}

/** Waits until the boosters' motors are back at the machine's own strength. Goes on at once without motors. */
// FUNCTION: GC471 0x0060e070
static int ResetMotors(CSeq_Base* script)
{
    if (SwitchDown(SWITCH_MOTORS)) {
        int step = Motors()->Setup(Rule()->unknown44[0]);
        if (step == MOTORS_READY || step == MOTORS_FAILED) {
            return 1;
        } else {
            return 0;
        }
    }
    return 1;
}

// FUNCTION: GC471 0x0060e0c0
void CGameOverTask::Term()
{
    VoiceTask()->Stop();
    if (news != NULL) {
        news->Unknown();
        news = NULL;
    }
    Voice()->PlayClear();
    CSeqTaskBase::Term();
}

// FUNCTION: GC471 0x0060e120
void CGameOverTask::Init()
{
    CSeqTaskBase::Init();
    CVarArray* row = config->Table("MovieList")->At(0)->Row();
    ConvertText(row->Text(0), -1, movieFile, 128);
    Voice()->Idle(0);
    loading = 0;
    news = NULL;
    newsShown = false;
    newsFrames = 0.0f;
}

/**
 * Saves what the player wears and where the song list was left. Goes on at once, ChoicesSaved() waits.
 *
 * After an event game against others it also logs that game. In the random list the row is saved, not the song that it
 * drew.
 */
// FUNCTION: GC471 0x0060e1c0
static int SaveChoices(CSeq_Base* script)
{
    Session* session = CurrentSession();
    if (Options()->controllers == GAME_EVENT && LinkUp()->EventGame() != -1) {
        char card[64];
        session->CopyCard(card);
        session->LogGame(card, Event()->id, Options()->unknownD2C, LinkUp()->EventGame(),
                         PlayerOf(Options()->localPlayer));
    }
    PlayerData* player = PlayerOf(Options()->localPlayer);
    int oneSorting = 0;
    SongPlace place;
    place.folder = Options()->unknownCCC;
    place.difficulty = Options()->difficulty;
    if (place.folder == 5) {
        place.song = Options()->unknownCE8;
    } else {
        place.song = Options()->stageId;
    }
    if (place.folder == 0) {
        oneSorting = Options()->unknownCD4;
    }
    session->SaveChoices(player->AvatarId(), player->TitleId(), Options()->navigatorId, &place, oneSorting);
    return 1;
}

/**
 * Whether a song runs, which hides the text that runs across the screen.
 * @return True while a CGameMainTask exists.
 * @callers RunningText::Draw(), and the coin counter 00634590, which is not decompiled
 */
// FUNCTION: GC471 0x0060e310
bool TextCovered()
{
    return inSong;
}

/** Keeps the script waiting while the task closes. */
static SeqCommand waitForever[] = {
    SeqDelay(1000.0f),
    SeqSkip(-1),
};

/**
 * Runs CGameOverTask.
 *
 * Resets the motors, saves the choices, says goodbye, shows "thank you for playing", ends the session, and leaves.
 */
// GLOBAL: GC471 0x007f6698
static SeqCommand gameOverScript[] = {
    SeqWait(OpenBackground),
    SeqWait(ResetMotors),
    SeqWait(SaveChoices),
    SeqWait(ChoicesSaved),
    SeqIfSkip(SayGoodbye, 3),
    SeqPlay("jf_gmov_tx_on"),                          // "saved"
    SeqSkip(2),
    SeqPlay("jf_gmov_tx_off"),
    SeqPlay("jf_gameover_start"),
    SeqWaitLabel("tg_gmov_tx"),
    SeqDelay(0.5f),
    SeqWait(EndSession),
    SeqWait(WaitGoodbye),
    SeqPlay("jf_gameover_end"),
    SeqWaitLabel("tg_gameover_end"),
    SeqWait(CloseBackground),
    SeqDelay(1.0f),
    SeqDo(CloseTask),
    SeqGo(waitForever),
};

// FUNCTION: GC471 0x0060db60
void CGameOverTask::Update()
{
    switch (state) {
    case TASK_LOADED:
        switch (loading) {
        case 0:
            if (!Exp()->noSpecialGame && strlen(NetFiles()->Picture(1)) != 0) {
                news = OpenPicture(NetFiles()->Picture(1), NULL, 0, 0);
            }
            if (news == NULL) {
                if (Options()->online && !Exp()->noSpecialGame) {
                    if (Region() == 0) {
                        news = OpenPicture("data/2d_boost/news/news_small_online.png", NULL, 0, 0);
                    } else {
                        news = OpenPicture("data/2d_boost/news/news_small_online_eng.png", NULL, 0, 0);
                    }
                } else if (Region() == 0) {
                    news = OpenPicture("data/2d_boost/news/news_small_offline.png", NULL, 0, 0);
                } else {
                    news = OpenPicture("data/2d_boost/news/news_small_offline_eng.png", NULL, 0, 0);
                }
            }
            news->Request();
            loading++;
            break;
        case 1:
            if (news->IsLoaded()) {
                loading++;
            }
            break;
        case 2:
            {
                SeqSetup setup = { gameOverScript, 0.0f, 0.0f, 0.0f, 0, 1, 1, 0, movieFile, "", 0 };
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

// Written by the compiler for the virtual destructors.
// FUNCTION: GC471 0x0042a210 ??_GCGameOverTask@@UAEPAXI@Z
// FUNCTION: GC471 0x0042a240 ??_ECGameOverTask@@WCI@AEPAXI@Z
// FUNCTION: GC471 0x0042a250 ??_ECGameOverTask@@WEI@AEPAXI@Z
