/**
 * @file
 * The task above all screens, see gametotal.h.
 */
#include <windows.h>
#include "gametotal.h"
#include "credit.h"
#include "demoloop.h"

// Play time, kept for the operator. Our program leaves the statistics out: both functions do nothing.

/**
 * Notes when a play begins, for the operator's statistics.
 *
 * The original also fetches the texts the network has changed.
 * @param machine  Which of two separate statistics, 0 or 1. The only call passes 0.
 * @return Not used by the caller.
 * @callers CGameTotalTask::Update()
 */
// EXTERN: GC471 0x00576a50
int StartPlayTime(int machine);

/**
 * Adds the length of the play to the operator's statistics.
 *
 * The original also fetches the texts the network has changed.
 * @param discard  Not 0 forgets the play without counting it. The only call passes 0.
 * @param machine  0 or 1 as in StartPlayTime(). The only call passes 0.
 * @param free     Whether the machine is set to free play.
 * @return Not used by the caller.
 * @callers CGameTotalTask::Update()
 */
// EXTERN: GC471 0x005771a0
int StopPlayTime(int discard, int machine, int free);

// Starting a task is a template in the original; all of them share one body.
// EXTERN: GC471 0x0042a400 ??$Start@VCStageBgmTask@@@TaskPlace@@QAEPAVCStageBgmTask@@PAV1@@Z
class CStageBgmTask;
// EXTERN: GC471 0x0042a400 ??$Start@VCVoiceTask@@@TaskPlace@@QAEPAVCVoiceTask@@PAV1@@Z
class CVoiceTask;
// EXTERN: GC471 0x0042a400 ??$Start@VCNoticeTask@@@TaskPlace@@QAEPAVCNoticeTask@@PAV1@@Z
class CNoticeTask;
// EXTERN: GC471 0x0042a400 ??$Start@VCDemoLoopTask@@@TaskPlace@@QAEPAVCDemoLoopTask@@PAV1@@Z
class CDemoLoopTask;
// EXTERN: GC471 0x0042a400 ??$Start@VCStartTask@@@TaskPlace@@QAEPAVCStartTask@@PAV1@@Z
class CStartTask;
// EXTERN: GC471 0x0042a400 ??$Start@VCGameTask@@@TaskPlace@@QAEPAVCGameTask@@PAV1@@Z
class CGameTask;

/** One more value of CGameTotalTask::step. */
enum {
    STEP_NEXT = 99                 ///< The screen is gone. Chooses the next phase.
};

/** Answer of GameTotalExists(). Set and cleared by CGameTotalTask's constructor and destructor. */
// GLOBAL: GC471 0x007f24ac
static bool exists;

// FUNCTION: GC471 0x0060cd40
bool GameTotalExists()
{
    return exists;
}

// FUNCTION: GC471 0x0060cd50
int CGameTotalTask::NoChildren()
{
    if (music != NULL && !music->Settled()) {
        return 0;
    }
    if (voice != NULL && !voice->Idle()) {
        return 0;
    }
    return CSeqTaskBase::NoChildren();
}

// FUNCTION: GC471 0x0060cdb0
void CGameTotalTask::Close()
{
    phase = 0;
    step = STEP_BEGIN;
    CSeqTaskBase::Close();
}

// FUNCTION: GC471 0x0060cde0
void CGameTotalTask::Draw()
{
    CSeqTaskBase::Draw();
}

// FUNCTION: GC471 0x0060ce00
void CGameTotalTask::Term()
{
    if (music != NULL) {
        music->Remove();
        EndTask(music);
    }
    music = NULL;
    if (voice != NULL) {
        voice->Remove();
        EndTask(voice);
    }
    voice = NULL;
    CSeqTaskBase::Term();
}

// FUNCTION: GC471 0x0060ce90
CGameTotalTask::~CGameTotalTask()
{
    exists = false;
}

// FUNCTION: GC471 0x0060ced0
void CGameTotalTask::Init()
{
    CSeqTaskBase::Init();
    phase = PHASE_NOTICE;
    step = STEP_BEGIN;
    music = TaskPlace(600, 614, "CStageBgmTask").Start(new CStageBgmTask);
    voice = TaskPlace(600, 615, "CVoiceTask").Start(new CVoiceTask);
}

// FUNCTION: GC471 0x0060d000
CGameTotalTask::CGameTotalTask()
{
    exists = true;
}

// FUNCTION: GC471 0x0060d040
void CGameTotalTask::Update()
{
    switch (phase) {
    case PHASE_NOTICE:
        Options()->CheckNetwork(true);
        switch (step) {
        case STEP_BEGIN:
            {
                CNoticeTask* task = TaskPlace(300, 300, "CNoticeTask").Start(new CNoticeTask);
                if (task != NULL) {
                    task->Join(this);
                }
            }
            step = STEP_WAIT;
            break;
        case STEP_WAIT:
            if (!HasChild(300)) {
                step = STEP_NEXT;
            }
            break;
        case STEP_NEXT:
            Options()->unknownCAE = false;
            phase = PHASE_DEMO;
            step = STEP_BEGIN;
            break;
        }
        break;
    case PHASE_DEMO:
        Options()->CheckNetwork(true);
        switch (step) {
        case STEP_BEGIN:
            Inputs()->GuardOn();
            {
                CDemoLoopTask* task = TaskPlace(400, 401, "CDemoLoopTask").Start(new CDemoLoopTask);
                if (task != NULL) {
                    task->Join(this);
                }
            }
            step = STEP_WAIT;
            break;
        case STEP_WAIT:
            if (!HasChild(401)) {
                step = STEP_NEXT;
            }
            break;
        case STEP_NEXT:
            phase = PHASE_START;
            step = STEP_BEGIN;
            break;
        }
        break;
    case PHASE_START:
        Options()->CheckNetwork(false);
        switch (step) {
        case STEP_BEGIN:
            Inputs()->GuardOn();
            {
                CStartTask* task = TaskPlace(500, 500, "CStartTask").Start(new CStartTask);
                if (task != NULL) {
                    task->Join(this);
                }
            }
            step = STEP_WAIT;
            GuideVoice()->SetVolume(SOUND_MUSIC, (float)Rule()->unknown30[1] / 100.0f);        // percent
            GuideVoice()->SetVolume(SOUND_EFFECT, (float)Rule()->unknown30[2] / 100.0f);
            GuideVoice()->SetVolume(SOUND_VOICE, (float)Rule()->unknown30[2] / 100.0f);
            break;
        case STEP_WAIT:
            {
                CStartTask* task = dynamic_cast<CStartTask*>(Child(500));
                if (task != NULL && task->State() == TASK_ENDING) {
                    startResult = task->Result();
                }
            }
            if (!HasChild(500)) {
                step = STEP_NEXT;
            }
            break;
        case STEP_NEXT:
            switch (startResult) {
            case START_GAME:
            case START_GAME_WITHOUT_CARD:
                phase = PHASE_GAME;
                break;
            default:
                phase = PHASE_DEMO;
                break;
            }
            step = STEP_BEGIN;
            break;
        }
        break;
    case PHASE_GAME:
        Options()->CheckNetwork(false);
        switch (step) {
        case STEP_BEGIN:
            Inputs()->GuardOn();
            {
                CGameTask* task = TaskPlace(600, 600, "CGameTask").Start(new CGameTask);
                if (task != NULL) {
                    task->Join(this);
                }
            }
            step = STEP_WAIT;
            StartPlayTime(0);
            Common2D()->credit->ShowFor(0.0f);
            break;
        case STEP_WAIT:
            if (!HasChild(600)) {
                step = STEP_NEXT;
            }
            break;
        case STEP_NEXT:
            StopPlayTime(0, 0, Coin()->IsFreePlay());
            Common2D()->credit->HideFor(0.0f);
            CardReader* reader = Cards();
            if (reader != NULL) {
                reader->Stop();
            }
            Options()->unknownCAE = true;
            phase = PHASE_DEMO;
            step = STEP_BEGIN;
            break;
        }
        break;
    }
    CSeqTaskBase::Update();
}

// Written by the compiler for the virtual destructors.
// FUNCTION: GC471 0x0042a460 ??_GCGameTotalTask@@UAEPAXI@Z
// FUNCTION: GC471 0x0042a490 ??_ECGameTotalTask@@WCI@AEPAXI@Z
// FUNCTION: GC471 0x0042a4a0 ??_ECGameTotalTask@@WEI@AEPAXI@Z
