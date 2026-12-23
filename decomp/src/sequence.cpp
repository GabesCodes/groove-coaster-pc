/**
 * @file
 * The scripts behind every menu screen: CSeq_Base::Step() does the steps, CSequence keeps the running scripts.
 *
 * `task.h` explains how a script runs and lists the steps.
 */
#include <windows.h>
#include <string.h>
#include <mbstring.h>
#include "task.h"

/** The program's clock, seen with only one function. It is described in `timer.h`. */
class CAppTimerSystem {
public:
    /** Length of the last frame in seconds, the same function as CAppTimerSystem::Seconds() in `timer.h`. */
    // EXTERN: GC471 0x006350c0
    float Delta();
};
/** The program's clock. */
// EXTERN: GC471 0x00404580
CAppTimerSystem* AppTimer();

/** The script number, see `flow.h`. */
// EXTERN: GC471 0x0040cb50
int ScriptNumber();
/**
 * Sets the script number, see `flow.h`.
 * @param value  The number.
 */
// EXTERN: GC471 0x0040cb60
void SetScriptNumber(int value);
/** CSeq_Base::id of the next script. Counts up for as long as the program runs. */
// GLOBAL: GC471 0x007f245c
static int nextScriptId;

// FUNCTION: GC471 0x0062fe50
void CloseTask(CSeq_Base* script)
{
    if (script->task != NULL) {
        script->task->Close();
    }
}

/**
 * Hides or shows the script's movie as #SEQ_HIDDEN in CSeq_Base::flags says. Does nothing without a movie.
 *
 * CSeq_Base::Setup() sets it as CSeq_Base::onDraw of every script, so it runs once per frame.
 * @param script  The script.
 */
// FUNCTION: GC471 0x0062fe80
void ShowMovie(CSeq_Base* script)
{
    if (script->movie.Valid()) {
        if ((script->flags & SEQ_HIDDEN) != 0 ? true : false) {
            if (script->movie.Get()->IsVisible()) {
                script->movie.Get()->SetVisible(false);
            }
        } else if (!script->movie.Get()->IsVisible()) {
            script->movie.Get()->SetVisible(true);
        }
    }
}

// FUNCTION: GC471 0x0062ff50
void ResetThread(SeqThread* thread)
{
    thread->at = NULL;
    thread->top = &thread->calls[4];
    for (int i = 0; i < 5; i++) {
        thread->calls[i] = NULL;
        thread->loops[i] = 0;
    }
    thread->depth = 0;
    thread->kept = NULL;
    thread->wait = 0.0f;
    thread->count = 0;
}

// FUNCTION: GC471 0x0062ffd0
void CSeq_Base::DropMovie()
{
    movie.Clear(0);
}

// FUNCTION: GC471 0x0062fff0
Anim::Movie* CSeq_Base::Movie()
{
    return movie.Get();
}

// FUNCTION: GC471 0x00630010
void RunScript(CSeq_Base* script, SeqCommand* commands, int fresh)
{
    if (fresh != 0) {
        ResetThread(&script->threads[0]);
    } else {
        script->threads[0].wait = 0.0f;
        script->threads[0].count = 0;
    }
    script->threads[0].at = commands;
    script->waiting = 0;
}

/**
 * Finds a label in the same table: first from the step on down to #SEQ_FINISH, then up to #SEQ_BEGIN.
 *
 * Without these two rows, a search that finds nothing leaves the table.
 * @param from   The step that looks for the label.
 * @param label  Name of the label. Not used, the function takes SeqCommand::text of `from`, which is the same.
 * @return The row after the label, or NULL.
 * @callers CSeq_Base::Step()
 */
// FUNCTION: GC471 0x00630060
SeqCommand* FindLabel(SeqCommand* from, const std::string& label)
{
    for (SeqCommand* at = from; at->op != SEQ_FINISH; at++) {
        if (at->op == SEQ_LABEL && at->text == from->text) {
            return at + 1;
        }
    }
    for (SeqCommand* back = from; back->op != SEQ_BEGIN; back--) {
        if (back->op == SEQ_LABEL && back->text == from->text) {
            return back + 1;
        }
    }
    return NULL;
}

// FUNCTION: GC471 0x00630100
CSeq_Base::~CSeq_Base()
{
    DropMovie();
}

// FUNCTION: GC471 0x00630190
CSeq_Base::CSeq_Base()
{
}

// FUNCTION: GC471 0x006301e0
int CSeq_Base::Goto(const char* label, const char* clip)
{
    int done = 0;
    lastLabel = label;
    if (movie.Valid()) {
        int empty;
        if (CompareText(label, "") == 0) {
            empty = 0;
        }
        if (clip == NULL) {
            done = movie.Get()->Goto(lastLabel.c_str());
        } else {
            done = movie.Get()->GotoAt(clip, lastLabel.c_str());
        }
    }
    return done;
}

// FUNCTION: GC471 0x00630290
void CSeq_Base::SetMovie(const char* name)
{
    movieName = name;
    if (!movieName.empty()) {
        char path[256];
        CopyText(name, path, 256);
        movie = Movies()->cache.Get()->Make(path);
    }
}

// FUNCTION: GC471 0x00630380
int CSeq_Base::Setup(CSequence* owner, SeqSetup* setup)
{
    task = dynamic_cast<CSeqTaskBase*>(owner);
    unknown08 = setup->unknown1C;
    movie.Clear(0);
    elapsed = 0.0f;
    id = nextScriptId;
    nextScriptId++;
    running = 1;
    work = setup->work;
    eachFrame = NULL;
    eachFrame2 = NULL;
    onDraw = ShowMovie;
    onLabel = NULL;
    ResetThread(&threads[0]);
    ResetThread(&threads[1]);
    unknown108 = setup->unknown10;
    threads[0].at = setup->script;
    flags = setup->flags;
    waiting = 0;
    config = NULL;
    SetMovie(setup->movie.c_str());
    return 1;
}

// FUNCTION: GC471 0x006304b0
int CSeq_Base::Step()
{
    elapsed = AppTimer()->Delta();
    for (int i = 0; i < 2; i++) {
        SeqThread* runner = &threads[i];
        SeqCommand* command = runner->at;
        if (command != NULL) {
            runner->wait -= elapsed;
            runner->count--;
            while (runner->wait <= 0.0f && runner->count <= 0) {
                switch (command->op) {
                case SEQ_CALL:
                case SEQ_WAIT:
                case SEQ_CALL_WITH:
                case SEQ_WAIT_WITH: {
                    SeqCommand* before = runner->at;
                    int done = 1;
                    switch (command->op) {
                    case SEQ_CALL: {
                        SeqCall call = (SeqCall)command->call;
                        call(this);
                        break;
                    }
                    case SEQ_CALL_WITH: {
                        SeqCallWith call = (SeqCallWith)command->call;
                        call(this, command->count);
                        break;
                    }
                    case SEQ_WAIT: {
                        SeqTest call = (SeqTest)command->call;
                        done = call(this);
                        break;
                    }
                    case SEQ_WAIT_WITH: {
                        SeqTestWith call = (SeqTestWith)command->call;
                        done = call(this, command->count);
                        break;
                    }
                    }
                    if (runner->at != before) {        // the call started another script
                        command = runner->at;
                    } else if (done != 0) {
                        command++;
                        runner->count = 0;
                        runner->wait = 0.0f;
                    } else {
                        runner->count = 1;
                        runner->wait = 0.0f;
                    }
                    if (running == 0) {
                        runner->wait = 0.001f;
                        eachFrame = NULL;
                        eachFrame2 = NULL;
                        onDraw = NULL;
                        onLabel = NULL;
                    }
                    break;
                }
                case SEQ_IF_SKIP:
                case SEQ_IF_GO:
                case SEQ_IF_SKIP_WITH:
                case SEQ_IF_GO_WITH:
                case SEQ_IF_KEPT:
                case SEQ_IF_LABEL: {
                    int result = 0;
                    switch (command->op) {
                    case SEQ_IF_SKIP:
                    case SEQ_IF_GO:
                    case SEQ_IF_KEPT:
                    case SEQ_IF_LABEL: {
                        SeqTest call = (SeqTest)command->call;
                        result = call(this);
                        break;
                    }
                    case SEQ_IF_SKIP_WITH:
                    case SEQ_IF_GO_WITH: {
                        SeqTestWith call = (SeqTestWith)command->call;
                        result = call(this, command->count);
                        break;
                    }
                    }
                    if (result != 0) {
                        switch (command->op) {
                        case SEQ_IF_SKIP:
                        case SEQ_IF_SKIP_WITH:
                            command += command->skip;
                            break;
                        case SEQ_IF_GO:
                        case SEQ_IF_GO_WITH:
                            command = command->target;
                            break;
                        case SEQ_IF_KEPT:
                            command = runner->kept;
                            break;
                        case SEQ_IF_LABEL:
                            command = FindLabel(command, command->text);
                            if (command == NULL) {
                                Log("IFBLcode:invalid label\n");
                            }
                            break;
                        }
                    } else {
                        command++;
                    }
                    break;
                }
                case SEQ_KEEP:
                    command++;
                    runner->kept = command;
                    break;
                case SEQ_EACH_FRAME:
                    eachFrame = (SeqCall)command->call;
                    command++;
                    break;
                case SEQ_EACH_FRAME_2:
                    eachFrame2 = (SeqCall)command->call;
                    command++;
                    break;
                case SEQ_ON_DRAW:
                    onDraw = (SeqCall)command->call;
                    command++;
                    break;
                case SEQ_ON_LABEL:
                    onLabel = (SeqLabel)command->call;
                    command++;
                    break;
                case SEQ_GO:
                    command = command->go;
                    break;
                case SEQ_SKIP:
                    command += command->count;
                    break;
                case SEQ_TIME:
                    runner->wait += command->time;
                    command++;
                    break;
                case SEQ_TIME_CONFIG:
                    if (config != NULL) {
                        char name[256];
                        CopyText(command->text.c_str(), name, 256);
                        ConfigValue* value = config->Find(name, 2);
                        if (value != NULL) {
                            runner->wait += value->Number();
                            command++;
                        } else {
                            runner->wait = 0.01f;
                            Log("[DLYC]not find var %s %s\n", command->text.c_str(), command->more.c_str());
                        }
                    } else {
                        runner->wait = 0.01f;
                        Log("[DLYC]not define cfg %s %s\n", command->text.c_str(), command->more.c_str());
                    }
                    break;
                case SEQ_TIME_CALL: {
                    SeqTime call = (SeqTime)command->call;
                    runner->wait = call(this);
                    command++;
                    break;
                }
                case SEQ_FRAMES:
                    runner->count = command->flags;
                    command++;
                    break;
                case SEQ_END:
                    if (i == 0) {
                        running = 0;
                        runner->wait = 0.001f;
                        eachFrame = NULL;
                        eachFrame2 = NULL;
                        onDraw = NULL;
                        onLabel = NULL;
                    } else {
                        command++;
                    }
                    break;
                case SEQ_SUB:
                    *runner->top = command + 1;
                    runner->top--;
                    command = command->go;
                    break;
                case SEQ_RETURN:
                case SEQ_FINISH:
                    runner->top++;
                    command = *runner->top;
                    break;
                case SEQ_LOOP:
                    runner->depth++;
                    if (runner->depth >= 5) {      // a debug message once
                    }
                    runner->loops[runner->depth] = command->count;
                    command++;
                    break;
                case SEQ_LOOP_END:
                    if (runner->loops[runner->depth] > 1) {
                        runner->loops[runner->depth]--;
                        command += command->count;
                    } else {
                        runner->loops[runner->depth] = 0;
                        runner->depth--;
                        if (runner->depth < 0) {   // here too
                        }
                        command++;
                    }
                    break;
                case SEQ_BESIDE:
                    ResetThread(&threads[1]);
                    threads[1].at = command->go;
                    command++;
                    break;
                case SEQ_GO_LABEL:
                    command = FindLabel(command, command->text);
                    break;
                case SEQ_LABEL:
                case SEQ_BEGIN:
                    command++;
                    break;
                case SEQ_FLAG_SET:
                    flags |= command->flags;
                    command++;
                    break;
                case SEQ_FLAG_CLEAR:
                    flags &= ~command->flags;
                    command++;
                    break;
                case SEQ_SET:
                    SetScriptNumber(command->value);
                    command++;
                    break;
                case SEQ_ADD:
                    SetScriptNumber(ScriptNumber() + command->value);
                    command++;
                    break;
                case SEQ_GO_EQUAL:
                    if (ScriptNumber() == command->value) {
                        command = command->go;
                    } else {
                        command++;
                    }
                    break;
                case SEQ_SKIP_EQUAL:
                    if (ScriptNumber() == command->value) {
                        command += command->flags;
                    } else {
                        command++;
                    }
                    break;
                case SEQ_WAIT_EQUAL:
                    if (ScriptNumber() != command->value) {
                        runner->wait = 0.001f;
                    } else {
                        command++;
                    }
                    break;
                case SEQ_END_EQUAL:
                    if (i == 0) {
                        if (ScriptNumber() != command->value) {
                            runner->wait = 0.001f;
                        } else {
                            running = 0;
                            runner->wait = 0.001f;
                            eachFrame = NULL;
                            eachFrame2 = NULL;
                            onDraw = NULL;
                            onLabel = NULL;
                        }
                    } else {
                        command++;
                    }
                    break;
                case SEQ_PLAY:
                    if (Goto(command->text.c_str(), command->more.size() != 0 ? command->more.c_str() : NULL) != 0) {
                        command++;
                    } else {
                        runner->wait = 0.01f;
                        Log("goto frame error; %s\n", command->text.c_str());
                    }
                    break;
                case SEQ_WAIT_LABEL:
                    if (!command->text.empty() && command->text.c_str() != waitLabel) {
                        waitLabel = command->text.c_str();
                        waiting = 1;
                    }
                    if (waiting != 0) {
                        runner->count = 1;
                        runner->wait = 0.0f;
                    } else {
                        runner->count = 0;
                        runner->wait = 0.0f;
                        waitLabel = "";
                        command++;
                    }
                    break;
                case SEQ_TEXT:
                    if (movie.Get()->SetText(command->text.c_str(), command->more.c_str())) {
                        command++;
                    } else {
                        runner->wait = 0.01f;
                        Log("[FTXT]set edit field error; %s %s\n", command->text.c_str(), command->more.c_str());
                    }
                    break;
                case SEQ_TEXT_CALL: {
                    char buffer[64];
                    SeqText callNo = (SeqText)command->call;
                    const char* text = callNo(this, buffer);
                    if (movie.Get()->SetText(command->text.c_str(), text != NULL ? text : buffer)) {
                        command++;
                    } else {
                        runner->wait = 0.01f;
                        Log("[FTXT]set edit field error; %s %s\n", command->text.c_str(), command->more.c_str());
                    }
                    break;
                }
                case SEQ_TEXT_CONFIG:
                    if (config != NULL) {
                        char name[256];
                        CopyText(command->more.c_str(), name, 256);
                        ConfigValue* value = config->Find(name, 1);
                        if (value != NULL) {
                            char text[256];
                            ConvertText(value->Text(), -1, text, 256);
                            if (movie.Get()->SetText(command->text.c_str(), text)) {
                                command++;
                            } else {
                                runner->wait = 0.01f;
                                Log("[FTXC]set edit field error; %s %s\n", command->text.c_str(), command->more.c_str());
                            }
                        } else {
                            runner->wait = 0.01f;
                            Log("[FTXC]not find var %s %s\n", command->text.c_str(), command->more.c_str());
                        }
                    } else {
                        runner->wait = 0.01f;
                        Log("[FTXC]not define cfg %s %s\n", command->text.c_str(), command->more.c_str());
                    }
                    break;
                case SEQ_CONFIG:
                    config = Configs()->Load(command->text.c_str());
                    command++;
                    if (config == NULL) {          // and here
                    }
                    break;
                }
            }
            runner->at = command;
        }
    }
    if (eachFrame != NULL) {
        eachFrame(this);
    }
    if (eachFrame2 != NULL) {
        eachFrame2(this);
    }
    if (onDraw != NULL) {
        onDraw(this);
    }
    return running;
}

// ---- The scripts of a screen ----

// FUNCTION: GC471 0x0040ce50
int CSeq_Base::Running()
{
    if (Step() == 0) {
        return 0;
    }
    return 1;
}

// FUNCTION: GC471 0x0040ce70 ??0CSequence@@QAE@XZ
CSequence::CSequence()
{
    Clear();
}

// FUNCTION: GC471 0x0040cee0 ??1CSequence@@UAE@XZ
CSequence::~CSequence()
{
    Clear();
}

// FUNCTION: GC471 0x0040cf40
void CSequence::Step()
{
    CSeq_Base* script = NULL;
    std::list<CSeq_Base*>::iterator it = scripts.begin();
    while (it != scripts.end()) {
        script = *it;
        if (!script->Running()) {
            it = scripts.erase(it);
            if (script != NULL) {
                delete script;
                script = NULL;
            }
            continue;
        }
        it++;
    }
}

// FUNCTION: GC471 0x0040d020
void CSequence::Clear()
{
    std::list<CSeq_Base*>::iterator it = scripts.begin();
    while (it != scripts.end()) {
        if (*it != NULL) {
            delete *it;
            *it = NULL;
        }
        it++;
    }
    scripts.clear();
}

/** The one number that all scripts share. See ScriptNumber(). */
// GLOBAL: GC471 0x007f2458
static int scriptNumber;

// FUNCTION: GC471 0x0040cb50
int ScriptNumber()
{
    return scriptNumber;
}

// FUNCTION: GC471 0x0040cb60
void SetScriptNumber(int value)
{
    scriptNumber = value;
}

// FUNCTION: GC471 0x0040ce30
int CompareText(const char* a, const char* b)
{
    // EXTERN: GC471 0x00507061 __mbscmp
    return _mbscmp((const unsigned char*)a, (const unsigned char*)b);
}

// FUNCTION: GC471 0x00424f40
SeqSetup::~SeqSetup()
{
}

// Written by the compiler for the virtual destructors.
// FUNCTION: GC471 0x0040cb90 ??_GCSeq_Base@@UAEPAXI@Z
// FUNCTION: GC471 0x0040d0d0 ??_GCSequence@@UAEPAXI@Z
