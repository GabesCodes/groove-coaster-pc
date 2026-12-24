/**
 * @file
 * Shows each reward for the player's trophies and gives it, see trophy.h.
 */
#include <windows.h>
#include <stdio.h>
#include "trophy.h"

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

/** The rewards to show, in the order of `trophy_reword.cfg`. Filled by FindRewards(), freed with the task. */
// GLOBAL: GC471 0x00811750
static std::vector<TrophyReward> rewards;
/** True while the reward's picture is drawn: from the movie's label until WaitButton() goes on. */
// GLOBAL: GC471 0x007f2195
static bool pictureShown;
/** When to stop waiting for the navigator, in ms of `GetTickCount()`. 0 for no wait. */
// GLOBAL: GC471 0x007f21b4
static DWORD voiceEnd;
/** Index of the reward on the screen. A whole number, although it is a float. */
// GLOBAL: GC471 0x007f21b8
static float current;
/** How visible the reward's picture is, 0 to 1. Rises in a sixth of a second. */
// GLOBAL: GC471 0x007f21bc
static float fade;
/** Seconds until the next reward comes by itself. */
// GLOBAL: GC471 0x007f21c0
static float timeLeft;
/** The navigator has finished, or had nothing to say. */
// GLOBAL: GC471 0x007f24e1
static bool voiceOver;

/** Keeps the script waiting while the task closes. */
static SeqCommand waitForever[] = {
    SeqDelay(1000.0f),
    SeqSkip(-1),
};

// FUNCTION: GC471 0x00449600
const char* CTrophyRewardTask::ConfigPath()
{
    if (Region() == 0) {
        return "data/task_cfg/trophy.cfg";
    } else {
        return "data/task_cfg/trophy_eng.cfg";
    }
}

/** Closes the tunnel. Goes on at once. */
// FUNCTION: GC471 0x005a6590
static int CloseBackground(CSeq_Base* script)
{
    Common3D()->Close();
    return 1;
}

/** Waits until the navigator has finished, at most 10 seconds after the last Speak(). */
// FUNCTION: GC471 0x005a65b0
static int WaitVoice(CSeq_Base* script)
{
    if (!voiceOver && voiceEnd != 0 && GetTickCount() <= voiceEnd) {
        return 0;
    }
    voiceOver = false;
    voiceEnd = 0;
    return 1;
}

/** Notes that the navigator will speak at the first reward. Called by FindRewards(). */
// FUNCTION: GC471 0x005a6600
static void NeedsVoice(CSeq_Base* script)
{
    CTrophyRewardTask* task = (CTrophyRewardTask*)script->task;
    task->voice = 1;
}

/** Notes that there is nothing to say. */
// FUNCTION: GC471 0x005a6620
static void NeedsNoVoice(CSeq_Base* script)
{
    CTrophyRewardTask* task = (CTrophyRewardTask*)script->task;
    task->voice = 0;
}

/** Called by CVoiceTask when the navigator has finished or was interrupted. */
// FUNCTION: GC471 0x005a6640
static void VoiceEnded()
{
    voiceOver = true;
}

// FUNCTION: GC471 0x005a6650
int CTrophyRewardTask::NoChildren()
{
    return CSeqTaskBase::NoChildren();
}

/** Whether every reward was shown. */
// FUNCTION: GC471 0x005a6670
static int AllShown(CSeq_Base* script)
{
    return current < (float)rewards.size() ? 0 : 1;
}

// FUNCTION: GC471 0x005a66c0
void CTrophyRewardTask::Close()
{
    CSeqTaskBase::Close();
}

/** Shows the timer with 5.9 seconds, so it begins at 5, and the hint for the controls. Goes on at once. */
// FUNCTION: GC471 0x005a66e0
static int StartCountdown(CSeq_Base* script)
{
    timeLeft = 5.9f;
    Common2D()->time->Set((int)timeLeft, false, 5);
    SHOW_LIMIT(Common2D());
    Common2D()->ShowControls(4, 13, GUIDE_NONE, GUIDE_NONE, false);
    return 1;
}

// FUNCTION: GC471 0x005a6770
CTrophyRewardTask::~CTrophyRewardTask()
{
}

// FUNCTION: GC471 0x005a67a0
void CTrophyRewardTask::Term()
{
    std::vector<TrophyReward>().swap(rewards);
    CSeqTaskBase::Term();
}

// FUNCTION: GC471 0x005a6820
void CTrophyRewardTask::Init()
{
    CSeqTaskBase::Init();
    CVarArray* row = config->Table("MovieList")->At(0)->Row();
    ConvertText(row->Text(0), -1, movieFile, 128);
    pictureShown = false;
}

// FUNCTION: GC471 0x005a6890
CTrophyRewardTask::CTrophyRewardTask()
{
}

/**
 * Lists the rewards that are due, see TrophyRewards(), and opens the tunnel. Goes on at once.
 *
 * Due is what lies between the trophies of the last game over, CNesysCommTask::TrophiesSeen(), and those of
 * now. Avatars and titles from before are due too if the player does not have them.
 */
// FUNCTION: GC471 0x005a68d0
static int FindRewards(CSeq_Base* script)
{
    voiceEnd = 0;
    voiceOver = false;
    current = 0.0f;
    TrophyRewards(&rewards, CurrentSession()->TrophiesSeen(), CurrentSession()->TrophyCount(), CurrentSession());
    if (rewards.size() > 0) {
        NeedsVoice(script);
    }
    Common3D()->Open(1);
    return 1;
}

/**
 * Draws the picture of the current reward and fades it in. Called from the draw list.
 *
 * Coins have no picture, the movie shows them itself.
 */
// FUNCTION: GC471 0x005a6950
static void DrawReward()
{
    if (pictureShown) {
        fade += AppTimer()->Seconds() * 6.0f;
        fade = min(fade, 1.0f);
        TrophyReward reward = rewards.at((unsigned)current);
        if (reward.kind == 0) {
            Begin2D();
            DrawItem(reward.id, 360.0f, 516.0f, 0, 1.0f, fade);
            End2D();
        } else if (reward.kind == 1) {
            Begin2D();
            DrawItem(reward.id, 396.0f, 516.0f, 7, 1.0f, fade);
            End2D();
        } else if (reward.kind == 2) {
            Begin2D();
            DrawItem(reward.id, 360.0f, 516.0f, 3, 1.0f, fade);
            End2D();
        }
    }
}

// FUNCTION: GC471 0x005a6ad0
void CTrophyRewardTask::Draw()
{
    DrawList* listNo;
    Lists()->Take(&listNo);
    DrawCall call;
    call.draw = DrawReward;
    AddDrawCall(listNo, 1400.0f, call);
    Lists()->Give(listNo);
    CSeqTaskBase::Draw();
}

// FUNCTION: GC471 0x005a6b80
void CTrophyRewardTask::OnFrameLabel(Anim::Instance* clip, Anim::Frame* frame)
{
    if (CompareText(frame->name, "tg_trophy_dds") == 0) {
        pictureShown = true;
        fade = 0.0f;
    }
    CSeqTaskBase::OnFrameLabel(clip, frame);
}

static int GiveReward(CSeq_Base* script);
static int Speak(CSeq_Base* script);
static int WaitButton(CSeq_Base* script);

/**
 * Runs CTrophyRewardTask.
 *
 * For each reward: give it, show it, wait for the button or the timer. After the last one it waits for the navigator.
 */
// GLOBAL: GC471 0x00811768
static SeqCommand trophyScript[] = {
    SeqDo(NeedsNoVoice),
    SeqWait(FindRewards),
    SeqIfSkip(AllShown, 11),
    SeqWait(GiveReward),
    SeqPlay("jf_trophy_start"),
    SeqWaitLabel("tg_trophy_start"),
    SeqDelay(0.5f),
    SeqWait(StartCountdown),
    SeqRun(Speak),
    SeqWait(WaitButton),
    SeqPlay("jf_trophy_end"),
    SeqWaitLabel("tg_trophy_end"),
    SeqSkip(-10),
    SeqWait(WaitVoice),
    SeqWait(CloseBackground),
    SeqDelay(1.0f),
    SeqDo(CloseTask),
    SeqGo(waitForever),
};

// FUNCTION: GC471 0x005a6bd0
void CTrophyRewardTask::Update()
{
    switch (state) {
    case TASK_LOADED:
        {
            SeqSetup setup = { trophyScript, 0.0f, 0.0f, 0.0f, 0, 1, 1, 0, movieFile, "", 0 };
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
 * Fills in the movie's texts for the current reward and gives it to the player. Goes on at once.
 *
 * By TrophyReward::kind: 0 is an avatar and 1 a title, both only if the player has none yet. 2 is items, given one by
 * one. 3 is coins, added to CGameData::unknownD1C and paid out by the reward screen after the game.
 */
// FUNCTION: GC471 0x005a6d40
static int GiveReward(CSeq_Base* script)
{
    char text[64];
    TrophyReward reward = rewards.at((unsigned)current);
    if (reward.kind == 3) {
        script->Movie()->Goto("jf_coin_on");
    } else {
        script->Movie()->Goto("jf_coin_off");
    }
    if (reward.count > 0) {
        sprintf_s(text, 64, "+%d", reward.count);
        script->Movie()->SetText("imc_box_text/txt_box", text);
    } else {
        script->Movie()->SetText("imc_box_text/txt_box", "");
    }
    sprintf_s(text, 64, "%d", reward.trophies);
    script->Movie()->SetText("imc_trophy_text/txt_trophy", text);
    if (reward.next > 0) {
        script->Movie()->Goto("jf_next_on");
        sprintf_s(text, 64, "%d", reward.next);
        script->Movie()->SetText("imc_trophy_next/imc_trophy_text/txt_trophy", text);
    } else {
        script->Movie()->Goto("jf_next_off");
        script->Movie()->SetText("imc_trophy_next/imc_trophy_text/txt_trophy", "");
    }
    if (reward.kind == 0) {
        if (!CurrentSession()->HasAvatar(reward.id)) {
            CurrentSession()->GiveAvatar(reward.id);
        }
    } else if (reward.kind == 1) {
        if (!CurrentSession()->HasTitle(reward.id)) {
            CurrentSession()->GiveTitle(reward.id);
        }
    } else if (reward.kind == 2) {
        for (int i = 0; i < reward.count; i++) {
            CurrentSession()->GiveGoods(reward.id, 1);
        }
    } else if (reward.kind == 3) {
        Options()->unknownD1C += reward.count;
    }
    return 1;
}

/** Waits for a button or the end of the time, then takes the picture away and goes to the next reward. */
// FUNCTION: GC471 0x005a6f90
static int WaitButton(CSeq_Base* script)
{
    bool done = false;
    if (timeLeft > 0.0f) {
        timeLeft = max(timeLeft - LIMIT_SECONDS(), 0.0f);
        Common2D()->time->Set((int)timeLeft, false, 5);
        if (timeLeft <= 0.0f) {
            done = true;
        }
    }
    if (Inputs()->IsAnyPressed(EITHER_BUTTON, -1)) {
        done = true;
    }
    if (done) {
        GuideVoice()->Start(SOUND_EFFECT, "SE_KETTEI", false, 0, 0, NULL);
        Common2D()->time->Clear();
        Common2D()->time->Hide();
        Common2D()->HideControls();
        pictureShown = false;
        current += 1.0f;
        return 1;
    }
    return 0;
}

/** Lets GuestNavigator() say one line, but only at the first reward. Goes on at once, WaitVoice() waits. */
// FUNCTION: GC471 0x005a70f0
static int Speak(CSeq_Base* script)
{
    voiceEnd = 0;
    voiceOver = false;
    CTrophyRewardTask* task = (CTrophyRewardTask*)script->task;
    if (task->voice == 1) {
        VoiceTask()->Say(VOICE_NAVIGATOR, GuestNavigator(), 6, 1, 0, true, -1, VoiceEnded);
        task->voice = 2;
    } else {
        voiceOver = true;
    }
    voiceEnd = GetTickCount() + 10000;
    return 1;
}

// Written by the compiler for the virtual destructors.
// FUNCTION: GC471 0x00449630 ??_GCTrophyRewardTask@@UAEPAXI@Z
// FUNCTION: GC471 0x00449760 ??_ECTrophyRewardTask@@WCI@AEPAXI@Z
// FUNCTION: GC471 0x00449770 ??_ECTrophyRewardTask@@WEI@AEPAXI@Z
