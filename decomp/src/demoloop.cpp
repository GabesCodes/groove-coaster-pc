/**
 * @file
 * The attract loop: signature, news, title, hit chart, demo song, ranking and again.
 *
 * Also CLoopFirstTask and CLoopLastTask, which frame every frame.
 */
#include "demoloop.h"
#include "attract.h"
#include "title.h"
#include "text.h"

/** The screens of the attract loop, in the order in which ShowNext() goes through them. */
enum AttractScreen {
    ATTRACT_SIGNATURE,             ///< CSignatureTask, the makers' logos.
    ATTRACT_NEWS,                  ///< CNewsTask, news pictures.
    ATTRACT_TITLE,                 ///< CTitleTask, the title.
    ATTRACT_HIT_CHART,             ///< CHitChartTask, the most played songs.
    ATTRACT_DEMO,                  ///< CDemoPlayTask, a song that plays itself.
    ATTRACT_RANKING,               ///< CRankingTask, the best players.
    ATTRACT_AGAIN,                 ///< No screen: begins the next turn with BeginLoop().
    ATTRACT_END                    ///< Number of the values above. Never reached.
};
/** Task ids of the screens of the attract loop. */
enum AttractChild {
    ID_SIGNATURE = 402,            ///< CSignatureTask.
    ID_TITLE = 403,                ///< CTitleTask.
    ID_NEWS = 404,                 ///< CNewsTask.
    ID_HIT_CHART = 405,            ///< CHitChartTask.
    ID_DEMO = 406,                 ///< CDemoPlayTask.
    ID_RANKING = 407,              ///< CRankingTask.
    ID_RECRUIT = 408               ///< CRecruitTask.
};

/**
 * Declares a screen that is not decompiled. Only its size and constructor matter here.
 *
 * Our program replaces these screens: they end at once.
 * @param name  Name of the class.
 * @param rest  Bytes it adds to CSeqTaskBase.
 */
#define ATTRACT_TASK(name, rest)                                                                                       \
    class name : public CSeqTaskBase {                                                                                 \
    public:                                                                                                            \
        name();                                                                                                        \
        char unknownA4[rest];                                                                                          \
    }
/** The hit chart of the server. 292 bytes. */
// EXTERN: GC471 0x00665af0 ??0CHitChartTask@@QAE@XZ
ATTRACT_TASK(CHitChartTask, 0x80);
/** The rankings of the server. 292 bytes. */
// EXTERN: GC471 0x00616c20 ??0CRankingTask@@QAE@XZ
ATTRACT_TASK(CRankingTask, 0x80);
/** Invites players while another machine of the hall gathers them for a tournament. 292 bytes. */
// EXTERN: GC471 0x00653fd0 ??0CRecruitTask@@QAE@XZ
ATTRACT_TASK(CRecruitTask, 0x80);

// Starting a child compiles to one function for every class.
// EXTERN: GC471 0x0042a400 ??$Start@VCSignatureTask@@@TaskPlace@@QAEPAVCSignatureTask@@PAV1@@Z
template CSignatureTask* TaskPlace::Start(CSignatureTask* task);
// EXTERN: GC471 0x0042a400 ??$Start@VCNewsTask@@@TaskPlace@@QAEPAVCNewsTask@@PAV1@@Z
template CNewsTask* TaskPlace::Start(CNewsTask* task);
// EXTERN: GC471 0x0042a400 ??$Start@VCTitleTask@@@TaskPlace@@QAEPAVCTitleTask@@PAV1@@Z
template CTitleTask* TaskPlace::Start(CTitleTask* task);
// EXTERN: GC471 0x0042a400 ??$Start@VCHitChartTask@@@TaskPlace@@QAEPAVCHitChartTask@@PAV1@@Z
template CHitChartTask* TaskPlace::Start(CHitChartTask* task);
// EXTERN: GC471 0x0042a400 ??$Start@VCDemoPlayTask@@@TaskPlace@@QAEPAVCDemoPlayTask@@PAV1@@Z
template CDemoPlayTask* TaskPlace::Start(CDemoPlayTask* task);
// EXTERN: GC471 0x0042a400 ??$Start@VCRankingTask@@@TaskPlace@@QAEPAVCRankingTask@@PAV1@@Z
template CRankingTask* TaskPlace::Start(CRankingTask* task);
// EXTERN: GC471 0x0042a400 ??$Start@VCRecruitTask@@@TaskPlace@@QAEPAVCRecruitTask@@PAV1@@Z
template CRecruitTask* TaskPlace::Start(CRecruitTask* task);

/** CSeqTaskBase with a function to ask for its state. Used for every child of the loop. */
class ScreenTask : public CSeqTaskBase {
public:
    /** The task's state, `TASK_LOADING` and so on. */
    int State();
};

// FUNCTION: GC471 0x0041b2c0
int ScreenTask::State()
{
    return state;
}

/** Turns of the attract loop since the program started, from 0. -1 before the first. See LoopCount(). */
// GLOBAL: GC471 0x00781dbc
static int loops = -1;
/** Announcement of CCommon2DTask that runs the network's text across the screen. -1 for none. */
// GLOBAL: GC471 0x00781dc0
static int telop = -1;
/** Left or right was pressed on the ranking, so the next ranking follows instead of a new turn. */
// GLOBAL: GC471 0x007f2466
static bool rankingAgain;

// FUNCTION: GC471 0x00619f10
int LoopCount()
{
    return loops;
}

/**
 * Counts a turn of the attract loop.
 * @callers BeginLoop()
 */
// FUNCTION: GC471 0x00619f20
void CountLoop()
{
    loops++;
}

// FUNCTION: GC471 0x00619f40
void CDemoLoopTask::Close()
{
    CSeqTaskBase::Close();
}

// FUNCTION: GC471 0x00619f60
void CDemoLoopTask::Draw()
{
    CSeqTaskBase::Draw();
}

// FUNCTION: GC471 0x00619f80
void CDemoLoopTask::Term()
{
    CSeqTaskBase::Term();
}

// FUNCTION: GC471 0x00619fa0
CDemoLoopTask::~CDemoLoopTask()
{
    if (telop >= 0 && Common2D() != NULL) {
        Common2D()->DropAnnouncement(telop);
        telop = -1;
    }
}

// FUNCTION: GC471 0x0061a040
CDemoLoopTask::CDemoLoopTask()
{
    telop = -1;
}

// FUNCTION: GC471 0x0061a160
void CDemoLoopTask::Init()
{
    CSeqTaskBase::Init();
    float attract = Rule()->unknown30[3] / 100.0f;
    GuideVoice()->SetVolume(SOUND_MUSIC, Rule()->unknown30[1] / 100.0f * attract);
    GuideVoice()->SetVolume(SOUND_EFFECT, Rule()->unknown30[2] / 100.0f * attract);
    GuideVoice()->SetVolume(SOUND_VOICE, Rule()->unknown30[2] / 100.0f * attract);
    credits = Coin()->Credits();
    coins = Coin()->Coins();
}

static void WaitRecruit(CSeq_Base* script);
static void WaitSignature(CSeq_Base* script);
static void WaitNews(CSeq_Base* script);
static void WaitTitle(CSeq_Base* script);
static void WaitHitChart(CSeq_Base* script);
static void WaitDemo(CSeq_Base* script);
static void WaitRanking(CSeq_Base* script);
static void BeginLoop(CSeq_Base* script);

/** Keeps the script waiting while its function for each frame does the work. Closing the task ends it. */
static SeqCommand waitForever[] = {
    SeqDelay(1000.0f),
    SeqSkip(-1),
};
/** Begins a turn of the loop with BeginLoop(). CDemoLoopTask starts with it. */
// GLOBAL: GC471 0x007f2bc0
static SeqCommand loopScript[] = { SeqDo(BeginLoop), SeqGo(waitForever) };
/** While the call for players is on: WaitRecruit() in every frame. */
// GLOBAL: GC471 0x007f2c70
static SeqCommand recruitScript[] = { SeqEachFrame(WaitRecruit), SeqGo(waitForever) };
/** While the logos are on: WaitSignature() in every frame. */
// GLOBAL: GC471 0x007f2d20
static SeqCommand signatureScript[] = { SeqEachFrame(WaitSignature), SeqGo(waitForever) };
/** While the news is on: WaitNews() in every frame. */
// GLOBAL: GC471 0x007f2dd0
static SeqCommand newsScript[] = { SeqEachFrame(WaitNews), SeqGo(waitForever) };
/** While the title is on: WaitTitle() in every frame. */
// GLOBAL: GC471 0x007f2e80
static SeqCommand titleScript[] = { SeqEachFrame(WaitTitle), SeqGo(waitForever) };
/** While the hit chart is on: WaitHitChart() in every frame. */
// GLOBAL: GC471 0x007f2f30
static SeqCommand hitChartScript[] = { SeqEachFrame(WaitHitChart), SeqGo(waitForever) };
/** While the demo is on: WaitDemo() in every frame. */
// GLOBAL: GC471 0x007f2fe0
static SeqCommand demoScript[] = { SeqEachFrame(WaitDemo), SeqGo(waitForever) };
/** While the ranking is on: WaitRanking() in every frame. */
// GLOBAL: GC471 0x007f3090
static SeqCommand rankingScript[] = { SeqEachFrame(WaitRanking), SeqGo(waitForever) };

/**
 * Starts a screen, or the first one after it that is not switched off.
 *
 * The switches are in `expconfig.cfg`, ExpConfig::noSignature to ExpConfig::noRanking. In the first turn logos and
 * title are shown in any case.
 * @param script  The loop's script. Goes on with the script that waits for the new screen.
 * @param screen  An #AttractScreen. #ATTRACT_AGAIN begins the next turn.
 * @callers BeginLoop(), WaitSignature(), WaitNews(), WaitTitle(), WaitHitChart(), WaitDemo(), WaitRanking()
 * @quirk With the demo switched off the ranking follows the hit chart even without the network or any rankings. Only
 *        WaitDemo() and BeginLoop() ask for those.
 */
// FUNCTION: GC471 0x0061a220
static void ShowNext(CSeq_Base* script, int screen)
{
    int next = screen;
    while (next < ATTRACT_END) {
        if (next == ATTRACT_SIGNATURE) {
            if (LoopCount() == 0 || !Exp()->noSignature) {
                CSignatureTask* task = TaskPlace(400, ID_SIGNATURE, "CSignatureTask").Start(new CSignatureTask);
                if (task != NULL) {
                    task->Join(script->task);
                }
                RunScript(script, signatureScript, 1);
                return;
            }
            next = ATTRACT_NEWS;
        }
        if (next == ATTRACT_NEWS) {
            if (!Exp()->noNews) {
                CNewsTask* task = TaskPlace(400, ID_NEWS, "CNewsTask").Start(new CNewsTask);
                if (task != NULL) {
                    task->Join(script->task);
                }
                RunScript(script, newsScript, 1);
                return;
            }
            next = ATTRACT_TITLE;
        }
        if (next == ATTRACT_TITLE) {
            if (LoopCount() == 0 || !Exp()->noTitle) {
                CTitleTask* task = TaskPlace(400, ID_TITLE, "CTitleTask").Start(new CTitleTask);
                if (task != NULL) {
                    task->Join(script->task);
                }
                RunScript(script, titleScript, 1);
                return;
            }
            next = ATTRACT_HIT_CHART;
        }
        if (next == ATTRACT_HIT_CHART) {
            if (!Exp()->noHitChart) {
                CHitChartTask* task = TaskPlace(400, ID_HIT_CHART, "CHitChartTask").Start(new CHitChartTask);
                if (task != NULL) {
                    task->Join(script->task);
                }
                RunScript(script, hitChartScript, 1);
                return;
            }
            next = ATTRACT_DEMO;
        }
        if (next == ATTRACT_DEMO) {
            if (!Exp()->noDemo) {
                CDemoPlayTask* task = TaskPlace(400, ID_DEMO, "CDemoPlayTask").Start(new CDemoPlayTask);
                if (task != NULL) {
                    task->Join(script->task);
                }
                RunScript(script, demoScript, 1);
                return;
            }
            next = ATTRACT_RANKING;
        }
        if (next == ATTRACT_RANKING) {
            if (!Exp()->noRanking) {
                CRankingTask* task = TaskPlace(400, ID_RANKING, "CRankingTask").Start(new CRankingTask);
                if (task != NULL) {
                    task->Join(script->task);
                }
                RunScript(script, rankingScript, 1);
                return;
            }
            next = ATTRACT_AGAIN;
        }
        if (next == ATTRACT_AGAIN) {
            RunScript(script, loopScript, 1);
            return;
        }
    }
}

/** Waits for the end of the call for players, then shows the logos. */
// FUNCTION: GC471 0x0061a080
static void WaitRecruit(CSeq_Base* script)
{
    if (!script->task->HasChild(ID_RECRUIT)) {
        CSignatureTask* task = TaskPlace(400, ID_SIGNATURE, "CSignatureTask").Start(new CSignatureTask);
        if (task != NULL) {
            task->Join(script->task);
        }
        RunScript(script, signatureScript, 1);
    }
}

/**
 * Waits for the end of the ranking, then begins a new turn.
 *
 * Left or right on either booster closes the ranking and starts the screen again, which shows the next one. A
 * tournament closes it too.
 */
// FUNCTION: GC471 0x0061a720
static void WaitRanking(CSeq_Base* script)
{
    if (LinkUp()->InTournament()) {
        ScreenTask* task = (ScreenTask*)script->task->Child(ID_RANKING);
        if (task != NULL && task->State() != TASK_ENDING && task->State() != TASK_ENDED) {
            task->Close();
        }
    }
    if (Inputs()->IsAnyPressed(EITHER_LEFT, -1) || Inputs()->IsAnyPressed(EITHER_RIGHT, -1)) {
        ScreenTask* task = (ScreenTask*)script->task->Child(ID_RANKING);
        if (task != NULL && task->State() != TASK_ENDING && task->State() != TASK_ENDED) {
            task->Close();
            rankingAgain = true;
        }
    }
    if (!script->task->HasChild(ID_RANKING)) {
        if (rankingAgain) {
            ShowNext(script, ATTRACT_RANKING);
            rankingAgain = false;
        } else {
            ShowNext(script, ATTRACT_AGAIN);
        }
    }
}

/**
 * Waits for the end of the demo, then shows the ranking.
 *
 * Without the network or without rankings a new turn begins instead. In a tournament the demo is closed.
 */
// FUNCTION: GC471 0x0061a840
static void WaitDemo(CSeq_Base* script)
{
    if (LinkUp()->InTournament()) {
        ScreenTask* task = (ScreenTask*)script->task->Child(ID_DEMO);
        if (task != NULL && task->State() != TASK_ENDING && task->State() != TASK_ENDED) {
            task->Close();
        }
    }
    if (!script->task->HasChild(ID_DEMO)) {
        if (LinkUp()->InTournament()) {
            ShowNext(script, ATTRACT_AGAIN);
        } else if (!Options()->online || !CurrentSession()->HasRankings() || Exp()->noRanking) {
            ShowNext(script, ATTRACT_AGAIN);
        } else {
            ShowNext(script, ATTRACT_RANKING);
        }
    }
}

/** Waits for the end of the hit chart, then shows the demo. In a tournament it closes it for a new turn. */
// FUNCTION: GC471 0x0061a920
static void WaitHitChart(CSeq_Base* script)
{
    if (LinkUp()->InTournament()) {
        ScreenTask* task = (ScreenTask*)script->task->Child(ID_HIT_CHART);
        if (task != NULL && task->State() != TASK_ENDING && task->State() != TASK_ENDED) {
            task->Close();
        }
    }
    if (!script->task->HasChild(ID_HIT_CHART)) {
        if (LinkUp()->InTournament()) {
            ShowNext(script, ATTRACT_AGAIN);
        } else {
            ShowNext(script, ATTRACT_DEMO);
        }
    }
}

/** Waits for the end of the title, then shows the hit chart. In a tournament it closes it and begins a new turn. */
// FUNCTION: GC471 0x0061a9c0
static void WaitTitle(CSeq_Base* script)
{
    if (LinkUp()->InTournament()) {
        ScreenTask* task = (ScreenTask*)script->task->Child(ID_TITLE);
        if (task != NULL && task->State() != TASK_ENDING && task->State() != TASK_ENDED) {
            task->Close();
        }
    }
    if (!script->task->HasChild(ID_TITLE)) {
        if (LinkUp()->InTournament()) {
            ShowNext(script, ATTRACT_AGAIN);
        } else {
            ShowNext(script, ATTRACT_HIT_CHART);
        }
    }
}

/** Waits for the end of the news, then shows the title. In a tournament it closes them and begins a new turn. */
// FUNCTION: GC471 0x0061aa60
static void WaitNews(CSeq_Base* script)
{
    if (LinkUp()->InTournament()) {
        ScreenTask* task = (ScreenTask*)script->task->Child(ID_NEWS);
        if (task != NULL && task->State() != TASK_ENDING && task->State() != TASK_ENDED) {
            task->Close();
        }
    }
    if (!script->task->HasChild(ID_NEWS)) {
        if (LinkUp()->InTournament()) {
            ShowNext(script, ATTRACT_AGAIN);
        } else {
            ShowNext(script, ATTRACT_TITLE);
        }
    }
}

/** Waits for the end of the logos, then shows the news. In a tournament it closes them and begins a new turn. */
// FUNCTION: GC471 0x0061ab00
static void WaitSignature(CSeq_Base* script)
{
    if (LinkUp()->InTournament()) {
        ScreenTask* task = (ScreenTask*)script->task->Child(ID_SIGNATURE);
        if (task != NULL && task->State() != TASK_ENDING && task->State() != TASK_ENDED) {
            task->Close();
        }
    }
    if (!script->task->HasChild(ID_SIGNATURE)) {
        if (LinkUp()->InTournament()) {
            ShowNext(script, ATTRACT_AGAIN);
        } else {
            ShowNext(script, ATTRACT_NEWS);
        }
    }
}

/** Texts of the test menu and the error screens, from `data/texts`. See also `common2d.cpp`. */
class TextTable {
public:
    /**
     * The texts of one row.
     * @param row         Row number.
     * @param[out] count  How many texts it has. NULL if that is not needed.
     * @return Pointers to the texts. Row 48 begins with the font of the announcement.
     */
    // EXTERN: GC471 0x005762c0
    const char** Row(int row, int* count);
};
/** The texts. In our program they are all empty, except for one font name in every row. */
// EXTERN: GC471 0x005768f0
TextTable* Texts();
/**
 * Starts over with a fresh set of item pictures. The same as ReloadItemPictures().
 *
 * Despite the name it does nothing about a lost device.
 * @return 1 if it has done so, 0 while a picture is loading. BeginLoop() does not use it.
 */
// EXTERN: GC471 0x00568550
int CheckDevice();
/**
 * Fetches the texts the network has changed. Our program has none.
 * @return How many have changed, 0 in our program. BeginLoop() does not use it.
 */
// EXTERN: GC471 0x005766b0
int UpdateShops();

/**
 * Begins a turn of the loop.
 *
 * Asks the network for rankings, rewards, songs, events and offers. If it has a text for the machine, that runs across
 * the top of the screen from now on. Then the first screen starts: CRecruitTask in a tournament, after a game the
 * ranking if there is one, else the logos.
 * @quirk The text's file is read without a check, so an empty file shows whatever was in the memory.
 */
// EXTERN: GC471 0x005075e7 _fgets
// FUNCTION: GC471 0x0061aba0
static void BeginLoop(CSeq_Base* script)
{
    CheckDevice();
    CountLoop();
    CurrentSession()->RequestRankings();
    CurrentSession()->RequestUnlockRewards();
    CurrentSession()->RequestMusic();
    Event()->Load();
    Offers()->Load();
    Targets()->Load();
    NetFiles()->SetGame(Offers()->gameId, 0, 0, 0);
    NetFiles()->SetSlot(0, 2100, NULL, NULL);
    UpdateShops();
    char path[260];
    ConvertText(NetFiles()->Text(0), -1, path, 260);
    if (path[0] != 0) {
        FILE* file = fopen(path, "r");
        if (file != NULL) {
            char text[256];
            fgets(text, 256, file);
            const char** font = Texts()->Row(48, NULL);
            if (telop < 0) {
                telop = Common2D()->AddAnnouncement(5, text, *font, 24, 0, 1.0f, 0xFFFFFFFF, 0x7F000000);
            } else {
                Common2D()->SetAnnouncement(telop, 5, text, *font, 24, 0, 1.0f, 0xFFFFFFFF, 0x7F000000);
            }
            Common2D()->ShowAnnouncement(telop);
            fclose(file);
        } else if (telop >= 0 && Common2D() != NULL) {
            Common2D()->DropAnnouncement(telop);
            telop = -1;
        }
    } else if (telop >= 0 && Common2D() != NULL) {
        Common2D()->DropAnnouncement(telop);
        telop = -1;
    }
    if (LinkUp()->InTournament()) {
        CRecruitTask* task = TaskPlace(400, ID_RECRUIT, "CRecruitTask").Start(new CRecruitTask);
        if (task != NULL) {
            task->Join(script->task);
        }
        RunScript(script, recruitScript, 1);
        return;
    }
    // After a game the ranking comes first.
    if (!Options()->unknownCAE) {
        ShowNext(script, ATTRACT_SIGNATURE);
    } else if (!Options()->online || !CurrentSession()->HasRankings() || Exp()->noRanking) {
        ShowNext(script, ATTRACT_SIGNATURE);
    } else {
        ShowNext(script, ATTRACT_RANKING);
    }
    Options()->unknownCAE = false;
}

// FUNCTION: GC471 0x0061af30
void CDemoLoopTask::Update()
{
    switch (state) {
    case TASK_LOADED:
        {
            SeqSetup setup = { loopScript, 0.0f, 0.0f, 0.0f, 0, 1, 1, 0, "", "", 0 };
            CSeq_Base* script = new CSeq_Base;
            script->Setup(this, &setup);
            scripts.push_back(script);
        }
        state = TASK_RUNNING;
        break;
    case TASK_RUNNING: {
        bool newStart = false;
        int creditsNow = Coin()->Credits();
        int coinsNow = Coin()->Coins();
        if (creditsNow != credits || coinsNow != coins || AnyButtonPressed()) {
            if (Coin()->CanStart()) {
                newStart = true;
            }
        }
        credits = creditsNow;
        coins = coinsNow;
        if (newStart != true && Options()->online == true && Coin()->MinutesOpen() != 0) {
            CardReader* cards = Cards();
            if (cards != NULL) {
                if (cards->State() == CARD_READ) {
                    newStart = true;
                } else if (cards->CanStart(0) == true) {
                    cards->Start();
                }
            }
        }
        if (newStart == true) {
            GuideVoice()->Start(SOUND_SYSTEM, "SE_TITLE", false, 0, 0, NULL);
            Close();
        }
        break;
    }
    }
    CSeqTaskBase::Update();
}

// ---- The frame

/** The render states every frame begins with. The same class of the engine as gw::IGWRenderStateSet. */
class FrameStates {
public:
    /** Deletes the set. */
    virtual void Release();
    /** Its destructor, called through Release(). */
    virtual void Unknown04();
    /** gw::IGWRenderStateSet::Add(). Not used here. */
    virtual void Unknown08();
    /**
     * Adds a state with two values. Slot +0C.
     * @param state   `GWRS_ZENABLE` and so on, see common3d.h.
     * @param first   First value.
     * @param second  Second value.
     */
    virtual void SetPair(int state, int first, int second);
    /**
     * Adds a state with one value. Slot +10.
     * @param state  `GWRS_ZENABLE` and so on, see common3d.h.
     * @param value  The value.
     */
    virtual void Set(int state, int value);
};
/**
 * Makes an empty set. The same function as CreateRenderStateSet().
 * @param count  How many states will be added.
 * @return The set. End it with FrameStates::Release().
 * @callers CLoopLastTask::Init()
 */
// EXTERN: GC471 0x00454300
FrameStates* MakeFrameStates(int count);

/** Command of the draw list that sets render states. 12 bytes. */
struct StatesCall {
    /** Leaves everything unset. */
    // EXTERN: GC471 0x0063b7e0
    StatesCall();
    /** Does nothing. */
    // EXTERN: GC471 0x0063b7d0
    ~StatesCall();

    FrameStates* states;           ///< The states. Must last until the frame is drawn.
    bool apply;                    ///< +04 True sets them, false puts the old ones back. Always true.
    int unknown08;                 ///< Unknown. Nothing in the decompiled source uses it.
};
/**
 * Queues render states.
 * @param list   The draw list.
 * @param depth  Place in the frame. Smaller depths are drawn first.
 * @param call   The states. Copied.
 * @callers CLoopLastTask::Draw()
 */
// EXTERN: GC471 0x0040c9f0
void AddStates(DrawList* list, float depth, const StatesCall& call);

/** The draw lists with the functions that end a frame. The same object as Lists(). */
class FrameLists : public DrawLists {
public:
    /** Ends the frame's list: sorts everything queued by depth. Slot +14. */
    virtual void Finish();
    /** The list that Finish() has made, for DrawFrame(). Slot +18. */
    virtual void* Finished();
};
/**
 * Draws a finished frame, one command after the other. See `drawlist.cpp`.
 * @param lists  The list from FrameLists::Finished().
 * @callers CLoopLastTask::Draw()
 */
// EXTERN: GC471 0x0063b9f0
void DrawFrame(void* lists);

// FUNCTION: GC471 0x00631500
void CLoopLastTask::Term()
{
    if (states != NULL) {
        states->Release();
        states = NULL;
    }
}

// FUNCTION: GC471 0x00631530
void CLoopLastTask::Init()
{
    states = MakeFrameStates(8);
    states->Set(0, 0);
    states->Set(9, 0);
    states->Set(7, 0);
    states->Set(2, 1);
    states->SetPair(3, 4, 0);
    states->Set(4, 1);
    states->Set(5, 0);
    states->SetPair(6, 4, 5);
}

// FUNCTION: GC471 0x00631610
CLoopLastTask::~CLoopLastTask()
{
}

// FUNCTION: GC471 0x00631630
CLoopLastTask::CLoopLastTask()
{
}

// FUNCTION: GC471 0x00631650
void CLoopLastTask::Update()
{
    GuideVoice()->Update();
}

// FUNCTION: GC471 0x00631670
void CLoopLastTask::Draw()
{
    {
        DrawList* listNo;
        Lists()->Take(&listNo);
        StatesCall call;
        call.states = states;
        call.apply = true;
        AddStates(listNo, 100.0f, call);
        Lists()->Give(listNo);
    }
    ((FrameLists*)Lists())->Finish();
    DrawFrame(((FrameLists*)Lists())->Finished());
    Lists()->Unknown08();
    SystemText()->NewFrame();
    Voice()->Nothing();
}

// FUNCTION: GC471 0x00631780 ?Term@CLoopFirstTask@@UAEXXZ
void CLoopFirstTask::Term()
{
}

// FUNCTION: GC471 0x00631790 ?Draw@CLoopFirstTask@@UAEXXZ
void CLoopFirstTask::Draw()
{
}

// FUNCTION: GC471 0x006317a0 ?Init@CLoopFirstTask@@UAEXXZ
void CLoopFirstTask::Init()
{
}

// FUNCTION: GC471 0x006317b0
CLoopFirstTask::~CLoopFirstTask()
{
}

// FUNCTION: GC471 0x006317d0
CLoopFirstTask::CLoopFirstTask()
{
}

// FUNCTION: GC471 0x006317f0
void CLoopFirstTask::Update()
{
    AppTimer()->Tick();
}

// FUNCTION: GC471 0x0063b7e0
StatesCall::StatesCall()
{
}

// FUNCTION: GC471 0x0063b7d0
StatesCall::~StatesCall()
{
}

/** The kind of a StatesCall in the draw list, 3. */
// FUNCTION: GC471 0x0044c7c0
static unsigned StatesKind()
{
    return 3;
}

// FUNCTION: GC471 0x0040c9f0
void AddStates(DrawList* list, float depth, const StatesCall& call)
{
    list->Add(StatesKind(), depth, &call, sizeof(call));
}

// Written by the compiler for the virtual destructors.
// FUNCTION: GC471 0x0040c980 ??_GCLoopFirstTask@@UAEPAXI@Z
// FUNCTION: GC471 0x0040c9c0 ??_GCLoopLastTask@@UAEPAXI@Z
// FUNCTION: GC471 0x00424f10 ??_GCDemoLoopTask@@UAEPAXI@Z
// FUNCTION: GC471 0x00424f70 ??_ECDemoLoopTask@@WCI@AEPAXI@Z
// FUNCTION: GC471 0x00424f80 ??_ECDemoLoopTask@@WEI@AEPAXI@Z
