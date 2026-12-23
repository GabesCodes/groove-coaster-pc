/**
 * @file
 * The song itself as a screen, see gametask.h.
 */
#include "tune.h"
#include "gametask.h"

/** True while a CGameMainTask exists. Read through TextCovered(). */
// GLOBAL: GC471 0x007f2467
bool inSong;
/**
 * Developers' switch: choose the song in the song task, with CGameMainTask::PickByHand().
 *
 * False in our program. In the original only `gw::CDebGameMenu`, an entry of the engine's debug menu, sets and
 * clears it.
 * @unsure Whether that debug menu can be opened on a cabinet. The original creates it when the program starts.
 */
// GLOBAL: GC471 0x007f2465
bool pickByHand;

// FUNCTION: GC471 0x0060e3b0
CGameMainTask::CGameMainTask()
{
    inSong = true;
}

// FUNCTION: GC471 0x0060e340
CGameMainTask::~CGameMainTask()
{
    inSong = false;
}

// FUNCTION: GC471 0x0060e380
void CGameMainTask::Init()
{
    CSeqTaskBase::Init();
    tutorial = NULL;
    unknownA8 = false;
}

// FUNCTION: GC471 0x0060e3f0
void CGameMainTask::Term()
{
    Tune()->Free();
    if (tutorial != NULL) {
        tutorial->Remove();
        EndTask(tutorial);
    }
    tutorial = NULL;
    CSeqTaskBase::Term();
}

// FUNCTION: GC471 0x0060e320
void CGameMainTask::Close()
{
    CSeqTaskBase::Close();
}

// FUNCTION: GC471 0x0060efd0
int CGameMainTask::NoChildren()
{
    if (!Tune()->Interruptible()) {
        Tune()->Run();
        return 0;
    }
    if (tutorial != NULL && !tutorial->Loaded())
        return 0;
    return CSeqTaskBase::NoChildren();
}

// EXTERN: GC471 0x0042a400 ??$Start@VCTutorial2DTask@@@TaskPlace@@QAEPAVCTutorial2DTask@@PAV1@@Z
// FUNCTION: GC471 0x0060f030
void CGameMainTask::Update()
{
    switch (state) {
    case TASK_LOADED:
        if (!pickByHand || PickByHand()) {
            if (Options()->controllers == MODE_TUTORIAL) {
                tutorial = TaskPlace(600, 616, "CTutorial2DTask").Start(new CTutorial2DTask);
                state = SONG_TUTORIAL;
            } else {
                state = SONG_BEGIN;
            }
        }
        break;
    case SONG_TUTORIAL:
        if (tutorial->State() == 2)
            state = SONG_BEGIN;
        break;
    case SONG_BEGIN:
        Tune()->Start();
        state = SONG_LOADING;
        break;
    case SONG_LOADING:
        Tune()->Run();
        if (Tune()->Step() == STEP_PLAY)
            state = TASK_RUNNING;
        break;
    case TASK_RUNNING:
        Tune()->Run();
        if (Tune()->Step() == STEP_DONE)
            Close();
        break;
    }
    CSeqTaskBase::Update();
}

// FUNCTION: GC471 0x0060f1f0
void CGameMainTask::Draw()
{
    Tune()->QueueDraw();
    CSeqTaskBase::Draw();
}

// Written by the compiler for the virtual destructors.
// FUNCTION: GC471 0x0042a190 ??_GCGameMainTask@@UAEPAXI@Z
// FUNCTION: GC471 0x0042a1c0 ??_ECGameMainTask@@WCI@AEPAXI@Z
// FUNCTION: GC471 0x0042a1d0 ??_ECGameMainTask@@WEI@AEPAXI@Z
