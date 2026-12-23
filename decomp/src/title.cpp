/**
 * @file
 * The title movie of the attract loop, see title.h.
 */
#include "title.h"

// FUNCTION: GC471 0x00427780
const char* CTitleTask::ConfigPath()
{
    if (Region() == 0) {
        return "data/task_cfg/title.cfg";
    } else if (Region() == 1) {
        return "data/task_cfg/title_eng_rtm.cfg";
    } else {
        return "data/task_cfg/title_eng.cfg";
    }
}

// FUNCTION: GC471 0x00653b10
void CTitleTask::Close()
{
    CSeqTaskBase::Close();
}

// FUNCTION: GC471 0x00653b30
void CTitleTask::Draw()
{
    CSeqTaskBase::Draw();
}

// FUNCTION: GC471 0x00653b50
CTitleTask::~CTitleTask()
{
}

// FUNCTION: GC471 0x00653b80
CTitleTask::CTitleTask()
{
}

// FUNCTION: GC471 0x00653bc0
void CTitleTask::OnFrameLabel(Anim::Instance* clip, Anim::Frame* frame)
{
    if (CompareText(frame->name, "tg_VC2_001") == 0) {
        if (Options()->online && Region() == 0) {
            int line = 27;
            VoiceTask()->Say(VOICE_SYSTEM, 33, 1, line, 0, true, -1, NULL);
        }
    } else if (CompareText(frame->name, "tg_VC2_004") == 0) {
        int line = 20;
        if (Region() == 1) {
            line = 21;
        }
        if (Region() == 0) {
            VoiceTask()->Say(VOICE_SYSTEM, 33, 1, line, 0, true, -1, NULL);
        } else {
            VoiceTask()->Say(VOICE_SYSTEM, 1, 1, line, 0, true, -1, NULL);
        }
    }
    CSeqTaskBase::OnFrameLabel(clip, frame);
}

// FUNCTION: GC471 0x00653cb0
void CTitleTask::Term()
{
    VoiceTask()->Stop();
    GuideVoice()->Stop(SOUND_MUSIC, 200);
    Common3D()->Hide();
    Common2D()->HideInsert();
    CSeqTaskBase::Term();
}

/** Opens the tunnel with its slow pulse and shows the coin prompt. Goes on at once. */
// FUNCTION: GC471 0x00653f00
static int ShowBackground(CSeq_Base* script)
{
    Common3D()->Open(0);
    Common2D()->ShowInsert(0);
    return 1;
}

/** Closes the tunnel and hides the coin prompt. Goes on at once. */
// FUNCTION: GC471 0x00653ae0
static int HideBackground(CSeq_Base* script)
{
    Common3D()->Close();
    Common2D()->HideInsert();
    return 1;
}

/** Keeps the script waiting while the task closes. */
static SeqCommand waitForever[] = {
    SeqDelay(1000.0f),
    SeqSkip(-1),
};

/** Runs CTitleTask: the title appears, stays 10 seconds and leaves. */
// GLOBAL: GC471 0x007f6308
static SeqCommand titleScript[] = {
    SeqWait(ShowBackground),
    SeqPlay("jf_title_start"),
    SeqWaitLabel("tg_title_start"),
    SeqDelay(10.0f),
    SeqPlay("jf_title_end"),
    SeqWaitLabel("tg_title_end"),
    SeqWait(HideBackground),
    SeqDelay(1.0f),
    SeqDo(CloseTask),
    SeqGo(waitForever),
};

// FUNCTION: GC471 0x00653d00
void CTitleTask::Update()
{
    switch (state) {
    case TASK_LOADED:
        {
            SeqSetup setup = { titleScript, 0.0f, 0.0f, 0.0f, 0, 1, 1, 0, movieFile, "", 0 };
            CSeq_Base* script = new CSeq_Base;
            script->Setup(this, &setup);
            scripts.push_back(script);
        }
        state = TASK_RUNNING;
        break;
    }
    CSeqTaskBase::Update();
}

// FUNCTION: GC471 0x00653e70
void CTitleTask::Init()
{
    CSeqTaskBase::Init();
    CVarArray* row = config->Table("MovieList")->At(0)->Row();
    ConvertText(row->Text(0), -1, movieFile, 128);
    GuideVoice()->Start(SOUND_MUSIC, "REBOOST_TITLE", true, 0, 0, NULL);
    Voice()->Idle(0);
}

// Written by the compiler for the virtual destructors.
// FUNCTION: GC471 0x004277c0 ??_GCTitleTask@@UAEPAXI@Z
// FUNCTION: GC471 0x004277f0 ??_ECTitleTask@@WCI@AEPAXI@Z
// FUNCTION: GC471 0x00427800 ??_ECTitleTask@@WEI@AEPAXI@Z
