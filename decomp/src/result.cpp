/**
 * @file
 * The result screen of one song: counts, score, rank, then what has become possible with it. See CResultTask.
 *
 * The order of everything is in the table `resultPart`.
 */
#include <windows.h>
#include <stdio.h>
#include "result.h"

#ifdef PC_EDITION
/** Seconds that a time limit loses in this frame. None at home, unless the player wants the limits. */
#define LIMIT_SECONDS() (pc::noTimeLimits() ? 0.0f : AppTimer()->Seconds())
/** Shows the clock of a time limit, if it counts. */
#define SHOW_LIMIT(common) if (!pc::noTimeLimits()) common->time->Show()
#else
/** Seconds that a time limit loses in this frame. */
#define LIMIT_SECONDS() AppTimer()->Seconds()
/** Shows the clock of a time limit. */
#define SHOW_LIMIT(common) common->time->Show()
#endif

/** DrawPictures() draws the song's pictures and the item. */
// GLOBAL: GC471 0x007da702
static bool showPictures;
/** When WaitSpeech() goes on at the latest, in ms of `GetTickCount()`. 0 for not waiting. */
// GLOBAL: GC471 0x007dac5c
static DWORD speechEnd;
/** The picture sheet of the song. Made by LoadPicture(), freed by CResultTask::Term(). NULL before and after. */
// GLOBAL: GC471 0x007dac60
static CSelectMusicInformation* picture;
/** Time left to look at the result, in seconds. SayResult() starts it at 20.9. */
// GLOBAL: GC471 0x007dac64
static float timeLeft;
/** 1 when the numbers have counted up or the player has skipped that. */
// GLOBAL: GC471 0x007dac68
static int countingDone;
/** The line of SayNextSong() is over. Set by the voice task through SpeechEnded(). */
// GLOBAL: GC471 0x007f24af
static bool speechDone;

/** Points needed for the ranks S, A, B, C, D and E. The seventh entry is never reached. Used by RankOf(). */
// GLOBAL: GC471 0x006e7764
static const int kRankPoints[7] = { 900000, 800000, 700000, 500000, 300000, 0, 0 };
/** Points needed for the goals 0, S+ and S++. Used by GoalOf(). */
// GLOBAL: GC471 0x006e77c4
static const int kGoalPoints[3] = { 0, 950000, 990000 };

// FUNCTION: GC471 0x005cd6f0
int GoalOf(float points)
{
    int goal = 0;
    for (int i = 0; i < 3; i++) {
        if ((float)kGoalPoints[i] <= points) {
            goal = i;
        }
    }
    return goal;
}

// FUNCTION: GC471 0x005cd740
int RankOf(float points)
{
    int rank = 5;
    for (int i = 0; i < 7; i++) {
        if ((float)kRankPoints[i] <= points) {
            rank = i;
            break;
        }
    }
    return rank;
}

// FUNCTION: GC471 0x005e87a0
int BadgeOf(int rank, int goal)
{
    int badge = 0;
    if (goal == 0) {
        switch (rank) {
        case 0: badge = 6; break;
        case 1: badge = 5; break;
        case 2: badge = 4; break;
        case 3: badge = 3; break;
        case 4: badge = 2; break;
        case 5: badge = 1; break;
        case 6: badge = 0; break;
        default: badge = 0; break;
        }
    } else {
        switch (goal) {
        case 0: badge = 0; break;
        case 1: badge = 7; break;
        case 2: badge = 8; break;
        default: badge = 0; break;
        }
    }
    return badge;
}

// FUNCTION: GC471 0x0066c8b0
int RewardOf(int stages, bool clear, bool noMiss, bool fullChain, bool perfect, int rank, int goal, int item)
{
    float rateValue;
    unsigned coins = 0;
    if (perfect) {
        coins += 50;
    } else if (fullChain) {
        coins += 40;
    } else if (noMiss) {
        coins += 30;
    } else if (clear) {
        coins += 20;
    } else {
        coins += 10;
    }
    if (goal == 2) {
        coins += 80;
    } else if (goal == 1) {
        coins += 70;
    } else if (rank == 0) {
        coins += 60;
    } else if (rank == 1) {
        coins += 50;
    } else if (rank == 2) {
        coins += 40;
    } else if (rank == 3) {
        coins += 30;
    } else if (rank == 4) {
        coins += 20;
    } else {
        coins += 10;
    }
    if (clear) {                   // more for a clear with an item that makes the song harder
        if (item == 4) {
            coins += 10;
        } else if (item == 5) {
            coins += 10;
        } else if (item == 6) {
            coins += 10;
        } else if (item == 7) {
            coins += 20;
        } else if (item == 8) {
            coins += 20;
        } else if (item == 9) {
            coins += 30;
        } else if (item == 10) {
            coins += 30;
        } else if (item == 12) {
            coins += 40;
        } else if (item == 13) {
            coins += 40;
        } else if (item == 20) {
            coins += 50;
        }
    }
    if (item == 14) {
        coins *= 2;
    } else if (item == 15) {
        coins *= 5;
    }
    if (stages <= 1) {
        rateValue = 3.0f;
    } else if (stages == 2) {
        rateValue = 1.5f;
    } else {
        rateValue = 1.0f;
    }
    if (Options()->controllers == GAME_LINKED) {
        rateValue *= Offers()->linkRate;
    } else if (Options()->controllers == GAME_EVENT) {
        rateValue *= Offers()->eventRate;
    } else if (Options()->controllers == GAME_EVENT_SOLO) {
        rateValue *= Offers()->eventRate;
    } else {
        rateValue *= Offers()->soloRate;
    }
    coins = (unsigned)(coins * rateValue);
    coins *= Test()->cheatCoins;
    return coins;
}

// Script callbacks. Those that return int are asked every frame until they return true.

/** Waits until the navigator's line from SayNextSong() is over, or 10 seconds at most. */
// FUNCTION: GC471 0x00604690
static int WaitSpeech(CSeq_Base* script)
{
    if (!speechDone && speechEnd != 0 && GetTickCount() <= speechEnd) {
        return 0;
    }
    speechDone = false;
    speechEnd = 0;
    return 1;
}

/** Takes the song's pictures and the item off the screen. */
// FUNCTION: GC471 0x006046e0
static int HidePictures(CSeq_Base* script)
{
    showPictures = false;
    return 1;
}

/** Lets the song's pictures and the item appear. */
// FUNCTION: GC471 0x00604700
static int ShowPictures(CSeq_Base* script)
{
    showPictures = true;
    return 1;
}

/** Tells WaitSpeech() that the line is over. Called by the voice task, which gets it from SayNextSong(). */
// FUNCTION: GC471 0x00604720
static void SpeechEnded()
{
    speechDone = true;
}

// FUNCTION: GC471 0x00604730
int CResultTask::NoChildren()
{
    if (picture != NULL && !picture->Loaded()) {
        return 0;
    }
    return CSeqTaskBase::NoChildren();
}

/** Closes the pop-up of NoNewLevel() or NoNewExtra(). */
// FUNCTION: GC471 0x00604770
static int HidePresent(CSeq_Base* script)
{
    Common2D()->present->Hide();
    return 1;
}

/** Waits until the pop-up has opened. */
// FUNCTION: GC471 0x006047a0
static int WaitPresent(CSeq_Base* script)
{
    return Common2D()->present->Ready() ? 1 : 0;
}

// FUNCTION: GC471 0x006047e0
void CResultTask::Close()
{
    CSeqTaskBase::Close();
}

// FUNCTION: GC471 0x00604800
CResultTask::~CResultTask()
{
}

// FUNCTION: GC471 0x00604830
void CResultTask::Init()
{
    CSeqTaskBase::Init();
    ConfigRow* row = config->Table("MovieList")->At(0)->Row();
    ConvertText(row->Text(0), -1, movieFile, sizeof(movieFile));
    step = 0;
    countingDone = 0;
    showPictures = false;
    picture = NULL;
}

// FUNCTION: GC471 0x006048c0
CResultTask::CResultTask()
{
}

// FUNCTION: GC471 0x00604900
void CResultTask::OnFrameLabel(Anim::Instance* clip, Anim::Frame* frame)
{
    if (countingDone == 0) {
        if (CompareText(frame->name, "tg_c_great") == 0) {
            clip->Root()->Goto("jf_c_chain_start");
        } else if (CompareText(frame->name, "tg_c_chain_start") == 0) {
            clip->Root()->Goto("jf_c_chain_full");
        } else if (CompareText(frame->name, "tg_c_chain_full") == 0) {
            clip->Root()->Goto("jf_c_plays");
        } else if (CompareText(frame->name, "tg_c_plays") == 0) {
            clip->Root()->Goto("jf_c_chains");
        } else if (CompareText(frame->name, "tg_c_chains") == 0) {
            clip->Root()->Goto("jf_c_bonus");
        } else if (CompareText(frame->name, "tg_c_bonus") == 0) {
            clip->Root()->Goto("jf_c_score_new");
        } else if (CompareText(frame->name, "tg_c_score_new") == 0) {
            clip->Root()->Goto("jf_t_start");
        } else if (CompareText(frame->name, "tg_t_start") == 0) {
            clip->Root()->Goto("jf_c_rate_start");
        } else if (CompareText(frame->name, "tg_c_rate_start") == 0) {
            countingDone = 1;
        }
    }
    CSeqTaskBase::OnFrameLabel(clip, frame);
}

/** Asks whether this was the last song of the game, and then skips the invitation to the next one. */
// FUNCTION: GC471 0x00604cc0
static int IsLastStage(CSeq_Base* script)
{
    return Options()->StagesLeft() <= 1;
}

// FUNCTION: GC471 0x00604ce0
void CResultTask::Term()
{
    VoiceTask()->Stop();
    if (picture != NULL) {
        delete picture;
        picture = NULL;
    }
    VoiceTask()->SetMovie(MoviePtr(0));
    CSeqTaskBase::Term();
}

/**
 * Draws the song's jacket, title, artist and source and the icon of the item used.
 *
 * Queued by CResultTask::Draw() on top of the movie. Does nothing while `showPictures` is off.
 */
// FUNCTION: GC471 0x00604d60
static void DrawPictures()
{
    PlayResult result;
    if (showPictures) {
        PlayerOf(Options()->localPlayer)->GetLast(&result);
        BeginSongPicture(GetDevice());
        picture->Draw(GetDevice(), 0, 154.0f, 216.0f, 0.5f, 0.5f, 1.0f, false);
        picture->Draw(GetDevice(), 3, 396.0f, 195.0f, 1.0f, 1.0f, 1.0f, false);
        picture->Draw(GetDevice(), 5, 407.0f, 226.0f, 1.0f, 1.0f, 1.0f, false);
        picture->Draw(GetDevice(), 6, 377.0f, 247.0f, 1.0f, 1.0f, 1.0f, false);
        EndSongPicture(GetDevice());
        Begin2D();
        DrawItem(result.item, 624.0f, 280.0f, 4, 1.0f, 1.0f);
        End2D();
    }
}

/** Lets the navigator invite to the next song. WaitSpeech() then waits for the end of the line. */
// FUNCTION: GC471 0x00604ee0
static int SayNextSong(CSeq_Base* script)
{
    speechEnd = 0;
    speechDone = false;
    if (SpeaksAbroad(Options()->navigatorId)) {
        VoiceTask()->Say(VOICE_NAVIGATOR, Options()->navigatorId, 12, 11, 1, true, -1, SpeechEnded);
    } else {
        VoiceTask()->Say(VOICE_SYSTEM, Options()->navigatorId, 12, 8, 0, true, -1, SpeechEnded);
    }
    speechEnd = GetTickCount() + 10000;
    return 1;
}

/**
 * Waits for a button or the end of the time limit, then clears the timer and the control hints.
 *
 * The time limit does not exist with the operator's setting ScoreRule::alternate.
 */
// FUNCTION: GC471 0x00604f80
static int WaitDecide(CSeq_Base* script)
{
    bool decided = false;
#ifdef PC_EDITION
    if (pc::freePlay()) {              // no time limit
    } else
#endif
    if (Rule()->alternate == 0 && timeLeft > 0.0f) {
        timeLeft = max(timeLeft - LIMIT_SECONDS(), 0.0f);
        Common2D()->time->Set((int)timeLeft, true, 5);
        if (timeLeft <= 0.0f) {
            decided = true;
        }
    }
    if (Inputs()->IsAnyPressed(EITHER_BUTTON, -1)) {
        decided = true;
    }
    if (decided) {
        GuideVoice()->Start(SOUND_EFFECT, "SE_KETTEI", false, 0, 0, NULL);
        if (Rule()->alternate == 0) {
            Common2D()->time->Clear();
            Common2D()->time->Hide();
        }
        Common2D()->HideControls();
        VoiceTask()->Say(VOICE_SYSTEM, 1, 0, 10, 0, true, -1, NULL);
        return 1;
    }
    return 0;
}

/**
 * Raises the highest level the player may choose, and asks whether there is nothing to show about it.
 *
 * Rank S on a chart at the limit or above it makes the limit one more than that chart's level, 15 at most. Then the
 * pop-up opens and the script does not skip it. Only with a card.
 */
// FUNCTION: GC471 0x00605100
static int NoNewLevel(CSeq_Base* script)
{
    CNesysCommTask* theSession = CurrentSession();
    PlayResult value;
    PlayerOf(Options()->localPlayer)->GetLast(&value);
#ifdef PC_EDITION
    if (pc::isOwn(value.stage)) {      // custom songs unlock nothing
        return 1;
    }
#endif
    SongData* song = Avatars()->Song(value.stage);
    if (theSession->SignedIn() && theSession->LevelLimit() <= song->level[value.difficulty] && theSession->LevelLimit() < 15 && value.rank == 0) {
        theSession->SetLevelLimit(min(song->level[value.difficulty] + 1, 15));
        Common2D()->present->SetDifficulty(theSession->LevelLimit());
        Common2D()->present->Show();
        return 0;
    }
    return 1;
}

/**
 * Waits until everything has counted up. A button jumps to the finished picture.
 *
 * CResultTask::OnFrameLabel() moves the count on and sets `countingDone` at its end.
 */
// FUNCTION: GC471 0x00605240
static int WaitCounting(CSeq_Base* script)
{
    if (Inputs()->IsAnyPressed(EITHER_BUTTON, -1)) {
        script->Movie()->Goto("jf_play_skip2");
        GuideVoice()->Start(SOUND_EFFECT, "SE_KETTEI", false, 0, 0, NULL);
        countingDone = 1;
    }
    return countingDone > 0;
}

/** Shows the control hint. A navigator without the full set of lines also says a common one. */
// FUNCTION: GC471 0x006052b0
static int Greet(CSeq_Base* script)
{
    Common2D()->ShowControls(1, 13, 0, 0, false);
    if (!SpeaksAbroad(Options()->navigatorId)) {
        VoiceTask()->Say(VOICE_SYSTEM, Options()->navigatorId, 12, 4, 0, true, -1, NULL);
    }
    return 1;
}

/** Asks whether the song was not PERFECT, and then skips that part of the movie. */
// FUNCTION: GC471 0x00605320
static int IsNotPerfect(CSeq_Base* script)
{
    PlayResult result;
    PlayerOf(Options()->localPlayer)->GetLast(&result);
    return result.perfect ? 0 : 1;
}

/** Asks whether the song was not cleared, and then goes to the part for a failed one. */
// FUNCTION: GC471 0x00605360
static int IsNotClear(CSeq_Base* script)
{
    PlayResult result;
    PlayerOf(Options()->localPlayer)->GetLast(&result);
    return result.clear ? 0 : 1;
}

/**
 * Waits for the song's pictures, then fills in difficulty, level and song number and opens the navigator's window.
 *
 * Levels above 15 are shown as 15.
 */
// FUNCTION: GC471 0x006053a0
static int SetupSong(CSeq_Base* script)
{
    if (!picture->Loaded()) {
        return 0;
    }
    speechEnd = 0;
    speechDone = false;
    PlayResult value;
    PlayerOf(Options()->localPlayer)->GetLast(&value);
    SongData* song = Avatars()->Song(value.stage);
    if (value.difficulty == 0) {
        script->Movie()->Goto("jf_info_simple");
    } else if (value.difficulty == 1) {
        script->Movie()->Goto("jf_info_normal");
    } else if (value.difficulty == 2) {
        script->Movie()->Goto("jf_info_hard");
    } else if (value.difficulty == 3) {
        script->Movie()->Goto("jf_info_extra");
    }
    char text[128];
    sprintf(text, "%d", min(song->level[value.difficulty], 15));
    script->Movie()->SetText("/imc_music_info/imc_info_level_text/txt_info_level", text);
    char stage[32] = "";
    sprintf_s(stage, 32, "%d", Options()->StageCount() - Options()->StagesLeft() + 1);
    script->Movie()->SetText("imc_tune/imc_tune_n_text/txt_tune_n", stage);
    sprintf_s(stage, 32, "%d", Options()->StageCount());
#ifdef PC_EDITION
    if (pc::freePlay()) {
        sprintf_s(stage, 32, "-");
    }
    int songNo, songs;
    if (pc::courseCount(&songNo, &songs)) {
        sprintf_s(stage, 32, "%d", songNo);
        script->Movie()->SetText("imc_tune/imc_tune_n_text/txt_tune_n", stage);
        sprintf_s(stage, 32, "%d", songs);
    }
#endif
    script->Movie()->SetText("imc_tune/imc_tune_a_text/txt_tune_a", stage);
    Talker()->Open(false);
    Common3D()->Open(2);
    return 1;
}

/** Starts to load the picture sheet of the song that was just played. */
// FUNCTION: GC471 0x00605610
static int LoadPicture(CSeq_Base* script)
{
    PlayResult value;
    PlayerOf(Options()->localPlayer)->GetLast(&value);
    SongData* song = Avatars()->Song(value.stage);
    picture = new CSelectMusicInformation;
    picture->Load(song);
    return 1;
}

/**
 * By how much the score beats the player's best one on this chart. SaveResult() updates the records only later.
 * @return Points, 0 or less without a new record. Always 0 with the operator's setting ScoreRule::alternate.
 * @callers SetupResult(), SayResult()
 */
// FUNCTION: GC471 0x00605700
static int ScoreGain()
{
    if (Rule()->alternate == 0) {
        CNesysCommTask* sessionNo = CurrentSession();
        PlayResult value;
        PlayerOf(Options()->localPlayer)->GetLast(&value);
        int best = sessionNo->BestScore(value.stage, value.difficulty);
        int scoreNo = value.base + value.chainBonus + value.clearBonus;
        return scoreNo - best;
    }
    return 0;
}

/**
 * By how much the longest chain beats the player's longest one on this chart.
 * @return Notes, 0 or less without a new record. Always 0 with the operator's setting ScoreRule::alternate.
 * @callers SetupResult()
 */
// FUNCTION: GC471 0x00605780
static int ChainGain()
{
    if (Rule()->alternate == 0) {
        CNesysCommTask* theSession = CurrentSession();
        PlayResult result;
        PlayerOf(Options()->localPlayer)->GetLast(&result);
        int best = theSession->BestChain(result.stage, result.difficulty);
        int chainNo = result.maxChain;
        return chainNo - best;
    }
    return 0;
}

// FUNCTION: GC471 0x00605800
void CResultTask::Draw()
{
    DrawList* list;
    Lists()->Take(&list);
    DrawCall callNo;
    callNo.draw = DrawPictures;
    AddDrawCall(list, 1400.0f, callNo);
    Lists()->Give(list);
    if (state == TASK_RUNNING) {
        Talker()->QueueDraw();
    }
    CSeqTaskBase::Draw();
}

/**
 * Starts the time limit of 20 seconds and lets the navigator comment on the result.
 *
 * With the full set of lines there is one for PERFECT, FULL CHAIN, NO MISS, clear or failed, and then one for a new
 * record, or for a song without a single AD-LIB hit. Other navigators have one line only: new record, clear or
 * failed. Records are praised only with a card.
 */
// FUNCTION: GC471 0x006058d0
static int SayResult(CSeq_Base* script)
{
    if (Rule()->alternate == 0) {
        timeLeft = 20.9f;
        Common2D()->time->Set((int)timeLeft, true, 5);
        SHOW_LIMIT(Common2D());
    }
    CNesysCommTask* sessionNo = CurrentSession();
    bool signedIn = sessionNo->SignedIn();
    PlayResult value;
    PlayerOf(Options()->localPlayer)->GetLast(&value);
    int line = -1;
    int curFace;
    if (value.perfect) {
        line = 6;
        curFace = 3;
        if (Options()->navigatorId == 22 || Options()->navigatorId == 26) {
            curFace = 5;
        }
    } else if (value.fullChain) {
        line = 5;
        curFace = 2;
    } else if (value.noMiss) {
        line = 4;
        curFace = 2;
    } else if (value.clear) {
        line = 1;
        curFace = 1;
    } else {
        line = 8;
        curFace = 0;
    }
    int secondNo = -1;
    int theSecondFace;
    if (signedIn && ScoreGain() > 0) {
        secondNo = 7;
        theSecondFace = 2;
    } else if (value.adlibPercent == 0) {
        secondNo = 10;
        theSecondFace = 1;
    }
    int plainId = -1;
    if (signedIn && ScoreGain() > 0) {
        plainId = 5;
    } else if (value.clear) {
        plainId = 2;
    } else {
        plainId = 3;
    }
    if (SpeaksAbroad(Options()->navigatorId)) {
        if (line != -1) {
            VoiceTask()->Say(VOICE_NAVIGATOR, Options()->navigatorId, 12, line, curFace, true, -1, NULL);
            if (secondNo != -1) {
                VoiceTask()->Say(VOICE_NAVIGATOR, Options()->navigatorId, 12, secondNo, theSecondFace, false, -1, NULL);
            }
        }
    } else {
        VoiceTask()->Say(VOICE_SYSTEM, Options()->navigatorId, 12, plainId, 0, true, -1, NULL);
    }
    return 1;
}

/**
 * Opens the Extra chart if the player has earned it, and asks whether there is nothing to show about it.
 *
 * Rank S on Simple, Normal and Hard opens it. This song must have given the last of the three. The pop-up only comes if
 * the player may choose a level that high, but the chart is open in any case. Only with a card.
 */
// FUNCTION: GC471 0x00605b90
static int NoNewExtra(CSeq_Base* script)
{
    CNesysCommTask* theSession = CurrentSession();
    PlayResult value;
    PlayerOf(Options()->localPlayer)->GetLast(&value);
    SongData* song = Avatars()->Song(value.stage);
#ifdef PC_EDITION
    if (pc::isOwn(value.stage)) {      // custom songs unlock nothing
        return 1;
    }
#endif
    if (theSession->SignedIn() && *song->chart[3] != 0 && theSession->HasExtra(value.stage) && value.difficulty != 3) {
        bool open = true;
        for (int i = 0; i < 3; i++) {
            if (i == value.difficulty) {
                if (theSession->BestRank(value.stage, i) == 0) {         // had it before
                    open = false;
                    break;
                } else if (value.rank != 0) {
                    open = false;
                    break;
                }
            } else if (theSession->BestRank(value.stage, i) != 0) {
                open = false;
                break;
            }
        }
        if (open) {
            theSession->SetExtraState(value.stage, EXTRA_OPEN);
        }
        if (theSession->LevelLimit() < song->level[3]) {
            open = false;
        }
        if (open) {
            Common2D()->present->SetExtra((int)picture);               // really the picture, see common2d.h
            Common2D()->present->Show();
            if (SpeaksAbroad(Options()->navigatorId)) {
                VoiceTask()->Say(VOICE_NAVIGATOR, Options()->navigatorId, 12, 0, 2, true, -1, NULL);
            } else {
                VoiceTask()->Say(VOICE_SYSTEM, Options()->navigatorId, 12, 6, 0, true, -1, NULL);
            }
            return 0;
        }
    }
    return 1;
}

/**
 * Writes all numbers of the result into the movie and switches the signs for rank and records.
 * @quirk A guest gets the signs for new records too. There are no records of a guest to compare with at first, and
 *        this step does not ask for a card as SayResult() does.
 */
// FUNCTION: GC471 0x00605dc0
static int SetupResult(CSeq_Base* script)
{
    PlayResult result;
    PlayerOf(Options()->localPlayer)->GetLast(&result);
    char ranksValue[9][32] = { "jf_rs_x", "jf_rs_e", "jf_rs_d", "jf_rs_c", "jf_rs_b", "jf_rs_a", "jf_rs_s", "jf_rs_ss", "jf_rs_sss" };
    if (result.noMiss) {
        script->Movie()->Goto("jf_nomiss_on");
    } else {
        script->Movie()->Goto("jf_nomiss_off");
    }
    if (result.fullChain) {
        script->Movie()->Goto("jf_fullchain_on");
    } else {
        script->Movie()->Goto("jf_fullchain_off");
    }
    if (ChainGain() > 0) {
        script->Movie()->GotoAt("imc_playresult/imc_pr_plus_chain", "jf_pr_plus_on");
    } else {
        script->Movie()->GotoAt("imc_playresult/imc_pr_plus_chain", "jf_pr_plus_off");
    }
    if (ScoreGain() > 0) {
        script->Movie()->Goto("jf_newrec_on");
        script->Movie()->GotoAt("imc_playresult/imc_pr_plus_score", "jf_pr_plus_on");
    } else {
        script->Movie()->Goto("jf_newrec_off");
        script->Movie()->GotoAt("imc_playresult/imc_pr_plus_score", "jf_pr_plus_off");
    }
    script->Movie()->Goto(ranksValue[BadgeOf(result.rank, result.medal)]);
    char text[128];
    FormatNumber(text, result.counts[3], true, 0);
    script->Movie()->SetText("/imc_playresult/imc_pr_great_text/txt_pr_chain", text);
    FormatNumber(text, result.counts[2], true, 0);
    script->Movie()->SetText("/imc_playresult/imc_pr_cool_text/txt_pr_chain", text);
    FormatNumber(text, result.counts[1], true, 0);
    script->Movie()->SetText("/imc_playresult/imc_pr_good_text/txt_pr_chain", text);
    FormatNumber(text, result.counts[0], true, 0);
    script->Movie()->SetText("/imc_playresult/imc_pr_miss_text/txt_pr_chain", text);
    sprintf(text, "%d%%", result.adlibPercent);
    script->Movie()->SetText("/imc_playresult/imc_pr_adlib_text/txt_pr_chain", text);
    FormatNumber(text, result.maxChain, true, 0);
    script->Movie()->SetText("/imc_playresult/imc_pr_chain_text/txt_pr_chain", text);
    if (ChainGain() > 0) {
        char gain[128];
        FormatNumber(text, ChainGain(), true, 0);
        sprintf(gain, "$%s", text);                    // the font has a plus sign for $
        script->Movie()->SetText("/imc_playresult/imc_pr_plus_chain/imc_pr_plus_text/txt_pr_plus", gain);
    }
    FormatNumber(text, result.base, true, 0);
    script->Movie()->SetText("/imc_playresult/imc_pr_plays_text/txt_pr_chain", text);
    FormatNumber(text, result.chainBonus, true, 0);
    script->Movie()->SetText("/imc_playresult/imc_pr_chains_text/txt_pr_chain", text);
    FormatNumber(text, result.clearBonus, true, 0);
    script->Movie()->SetText("/imc_playresult/imc_pr_bonus_text/txt_pr_chain", text);
    FormatNumber(text, result.base + result.chainBonus + result.clearBonus, true, 0);
    script->Movie()->SetText("/imc_playresult/imc_pr_score_text/txt_pr_score", text);
    if (ScoreGain() > 0) {
        char gain[128];
        FormatNumber(text, ScoreGain(), true, 0);
        sprintf(gain, "$%s", text);
        script->Movie()->SetText("/imc_playresult/imc_pr_plus_score/imc_pr_plus_text/txt_pr_plus", gain);
    }
    return 1;
}

/** Adds the result to the player's records and coins, and closes the navigator's window and the tunnel. */
// FUNCTION: GC471 0x00606460
static int SaveResult(CSeq_Base* script)
{
    CNesysCommTask* session = CurrentSession();
    PlayResult value;
    PlayerOf(Options()->localPlayer)->GetLast(&value);
#ifdef PC_EDITION
    pc::missionResult(value);
    pc::courseResult(value);
#endif
    session->AddResult(&value);
    Talker()->Close();
    Common3D()->Close();
    return 1;
}

/** The end of every screen's script: does nothing until the task goes away. One table for all in the original. */
// GLOBAL: GC471 0x007f2a80
static SeqCommand waitForever[] = {
    SeqDelay(1000.0f),
    SeqSkip(-1),
};

/**
 * The main part of the result screen, called by `resultScript`.
 *
 * Clear, PERFECT or failed, then the count, the navigator's comment and the wait for a button. After that the pop-ups
 * for a new level limit and an Extra chart, 5 seconds each. Last the invitation to the next song, if there is one.
 */
// GLOBAL: GC471 0x007fa3c8
static SeqCommand resultPart[] = {
    SeqWait(SetupResult),
    SeqPlay("jf_playresult_start"),
    SeqPlay("jf_title_play"),
    SeqWait(Greet),
    SeqWaitLabel("tg_c_start"),
    SeqWait(ShowPictures),
    SeqIfSkip(IsNotClear, 7),
    SeqPlay("jf_play_clear"),
    SeqWaitLabel("tg_play_clear"),
    SeqIfSkip(IsNotPerfect, 6),
    SeqPlay("jf_play_perfect"),
    SeqWaitLabel("tg_play_perfect"),
    SeqSkip(3),
    SeqPlay("jf_play_failed"),
    SeqWaitLabel("tg_play_failed"),
    SeqPlay("jf_c_great"),
    SeqWait(WaitCounting),
    SeqDelay(0.25f),
    SeqWait(SayResult),
    SeqWait(WaitDecide),
    SeqIfSkip(NoNewLevel, 5),
    SeqWait(WaitPresent),
    SeqDelay(5.0f),
    SeqWait(HidePresent),
    SeqDelay(0.75f),
    SeqIfSkip(NoNewExtra, 5),
    SeqWait(WaitPresent),
    SeqDelay(5.0f),
    SeqWait(HidePresent),
    SeqDelay(0.75f),
    SeqIfSkip(IsLastStage, 5),
    SeqWait(SayNextSong),
    SeqPlay("jf_nexttune_start"),
    SeqWaitLabel("tg_nexttune_start"),
    SeqWait(WaitSpeech),
    SeqWait(HidePictures),
    SeqPlay("jf_title_play_fo"),
    SeqPlay("jf_playresult_end"),
    SeqWaitLabel("tg_playresult_end"),
    SeqReturn(),
};

/** The script of CResultTask: load, set up, show `resultPart`, save the result, wait a second and close. */
// GLOBAL: GC471 0x007fb188
static SeqCommand resultScript[] = {
    SeqWait(LoadPicture),
    SeqWait(SetupSong),
    SeqSub(resultPart),
    SeqWait(SaveResult),
    SeqDelay(1.0f),
    SeqDo(CloseTask),
    SeqGo(waitForever),
};

// FUNCTION: GC471 0x00604b10
void CResultTask::Update()
{
    switch (state) {
    case TASK_LOADED:
        switch (step) {
        case 0:
            step = 2;
            break;
        case 1:
            break;
        case 2:
            {
                SeqSetup setup = { resultScript, 0.0f, 0.0f, 0.0f, 0, 1, 1, 0, movieFile, "", 0 };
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

// FUNCTION: GC471 0x0042b0c0
const char* CResultTask::ConfigPath()
{
    if (Region() == 0) {
        return "data/task_cfg/result.cfg";
    } else {
        return "data/task_cfg/result_eng.cfg";
    }
}

// Written by the compiler for the virtual destructors.
// FUNCTION: GC471 0x0042b0f0 ??_GCResultTask@@UAEPAXI@Z
// FUNCTION: GC471 0x0042b120 ??_ECResultTask@@WCI@AEPAXI@Z
// FUNCTION: GC471 0x0042b130 ??_ECResultTask@@WEI@AEPAXI@Z
