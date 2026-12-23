/**
 * @file
 * Tasks, and the scripts that run a screen.
 *
 * Everything that happens in every frame is a **task** (gw::GWTask) in one list of the engine. A screen is a
 * CSeqTaskBase: a task that loads movies, runs scripts and can have child tasks. See @ref guide_game "the guide" for
 * how the screens follow each other.
 *
 * ### How a script runs
 *
 * A **script** is a table of SeqCommand rows, its **steps**. CSeq_Base::Step() goes on with it once per frame. Steps
 * are done one after the other **in the same frame** until one of them has to wait. So a script that jumps back without
 * ever waiting stops the whole program.
 *
 * - #SeqOp lists what the steps do and which fields of SeqCommand they use. The functions `Seq...()` in
 *   `selectmusic.h`, `result.h` and `flow.h` make the rows.
 * - **What the function of a step returns**: for a wait (#SEQ_WAIT), 0 means "not yet, call me again in the next
 *   frame", anything else "go on". For a question (#SEQ_IF_SKIP, #SEQ_IF_LABEL and so on), 0 goes on with the next row,
 *   anything else jumps. #SEQ_CALL ignores the result.
 * - A function may replace the script with RunScript(). Called from #SEQ_CALL or #SEQ_WAIT, the new one goes on in the
 *   same frame, from CSeq_Base::eachFrame in the next. From the function of a question it has no effect.
 * - Every script can have a second **thread**, started by #SEQ_BESIDE. Both use the same movie, label wait, flags and
 *   functions, but each has its own place in the tables.
 * - Times are in seconds and measured with the real length of the frames, see AppTimer().
 * - Steps that fail, such as #SEQ_PLAY with an unknown label, are tried again in every frame. The script then hangs,
 *   but the program goes on.
 * - No screen of the game lets its script end. They close the task with CloseTask() and then wait for ever.
 */
#pragma once
#include <list>
#include <string>
#include <vector>
#include "anim.h"
#include "config.h"

/** The engine, GameWare. Only the parts that the game's own classes touch are declared. */
namespace gw {
/** Base of most classes of the engine. */
class GWObject {
public:
    /**
     * The first function of the virtual table. Its original name is not known.
     *
     * Does nothing for a task. In files such as GWResource it is the release: the holder lets go of the object.
     * @return Nothing useful. The original of the tasks (`0040C9B0`) is empty.
     */
    virtual const char* Unknown();
    /** Does nothing by itself. */
    // EXTERN: GC471 0x00453b90 ??1GWObject@gw@@UAE@XZ
    virtual ~GWObject() {}
};
/**
 * A task: something the program does in every frame. 40 bytes. Class of the engine.
 *
 * TaskPlace::Start() puts it into the list and calls Init(). After that Update() and Draw() are called once per frame,
 * lowest priority number first. EndTask() calls Term() and has it deleted. Our program has its own list, in
 * `port/flow/engine.cpp`.
 */
class GWTask : public GWObject {
public:
    /** Makes a task that is not in the list yet. */
    // EXTERN: GC471 0x00453b30 ??0GWTask@gw@@QAE@XZ
    GWTask();
    /** Called by the engine for an ended task. The game itself never deletes a task. */
    // EXTERN: GC471 0x00453b90 ??1GWTask@gw@@UAE@XZ
    virtual ~GWTask();
    /** Called once by TaskPlace::Start(). Does nothing here. */
    virtual void Init();
    /** Called once per frame, before anything is drawn. Does nothing here. */
    virtual void Update();
    /** Called once per frame after all tasks were updated. Does nothing here. */
    virtual void Draw();
    /** Called once by EndTask(). Does nothing here. */
    virtual void Term();
    /**
     * Stops calling Update() and Draw() for some frames.
     *
     * The working name is wrong: the task stays in the list. The game only uses it right before EndTask(), so that the
     * task does not run again.
     * @param unused  Updates to leave out, -1 for ever. This name is wrong too, the engine does use it.
     * @callers CSeqTaskBase::Kill(), CSeqTaskBase::Update(), CGameTotalTask::Term(), CGameMainTask::Term(),
     *          CAppMother::End()
     */
    // EXTERN: GC471 0x00453990 ?Remove@GWTask@gw@@QAEXH@Z
    void Remove(int unused = -1);
    /** The number given to TaskPlace. Tells the children of a screen apart, see CSeqTaskBase::HasChild(). */
    // EXTERN: GC471 0x004539c0 ?Id@GWTask@gw@@QAEIXZ
    unsigned Id();

    char unknown04[0x24];          ///< The engine's place in the list: task, next, previous, name, priority, id and the
                                   ///< updates left to leave out, 4 bytes each. The last 8 bytes are unknown.
};
}
/**
 * Ends a task: calls its Term() and takes it off the list.
 *
 * It is deleted before the next round of updates, so the caller may still finish. gw::GWTask::Remove() has to come
 * first.
 * @param task  The task. Not NULL.
 * @callers CSeqTaskBase::Kill(), CSeqTaskBase::Update(), CGameTotalTask::Term(), CGameMainTask::Term(),
 *          CAppMother::End()
 */
// EXTERN: GC471 0x00453a60
void EndTask(gw::GWTask* task);

/**
 * Where a new task goes in the list. 12 bytes.
 *
 * Always used as `TaskPlace(600, ID_RESULT, "CResultTask").Start(new CResultTask)`.
 */
struct TaskPlace {
    /**
     * Notes the place.
     * @param priority Lower numbers are updated and drawn first. Equal ones go in the order in which they were started.
     * @param id        Any number, for CSeqTaskBase::HasChild(). The engine does not look at it.
     * @param name      Name for the engine's log. Not copied.
     */
    // EXTERN: GC471 0x004539f0
    TaskPlace(int priority, unsigned id, const char* name);
    /**
     * Puts a task into the list and calls its Init() at once.
     * @param task  The new task. The list owns it from now on, until EndTask().
     * @return The same task.
     */
    // EXTERN: GC471 0x00453a10 ?Start@TaskPlace@@QAEPAVGWTask@gw@@PAV23@@Z
    gw::GWTask* Start(gw::GWTask* task);
    /**
     * The same for any class of tasks, without a cast at the caller.
     * @param task  The new task.
     * @return The same task.
     */
    template <class T> T* Start(T* task) { return (T*)Start((gw::GWTask*)task); }

    int priority;                  ///< Place in the list, low numbers first.
    unsigned id;                   ///< Number of the task.
    const char* name;              ///< Name for the engine's log.
};

class CSeq_Base;

/** Function of a wait or a question. 0 is "not yet" or "no", everything else "go on" or "yes". */
typedef int (*SeqTest)(CSeq_Base*);
/** The same with SeqCommand::count as a second parameter. */
typedef int (*SeqTestWith)(CSeq_Base*, int);
/** Function of a step that never waits. SeqRun() also passes a #SeqTest as one, its result is then ignored. */
typedef void (*SeqCall)(CSeq_Base*);
/** The same with SeqCommand::count as a second parameter. */
typedef void (*SeqCallWith)(CSeq_Base*, int);
/** Function that says how long #SEQ_TIME_CALL waits, in seconds. */
typedef float (*SeqTime)(CSeq_Base*);
/** Function that gives the text for #SEQ_TEXT_CALL. The second parameter is a buffer of 64 bytes, not cleared. The
 *  function returns a text of its own, or NULL when it has written one into the buffer. */
typedef const char* (*SeqText)(CSeq_Base*, char*);
/** Function that hears about every label a movie of the screen passes, see CSeqTaskBase::OnFrameLabel(). */
typedef void (*SeqLabel)(CSeq_Base*, Anim::Instance*, Anim::Frame*);

/** Values of CSeq_Base::flags. */
enum {
    SEQ_HIDDEN = 2                 ///< Hides the movie. A hidden movie also stands still.
};

/**
 * What a step of a script does, SeqCommand::op.
 *
 * "Next" is the row below. A number of rows counts from the step itself: 1 is the next row, -1 the one above, and 0 the
 * same row again. "Not used" means that no script in the decompiled source has such a step.
 *
 * The "script number" is ScriptNumber(), which all scripts of the program share.
 */
enum SeqOp {
    // ---- 0: call a function, SeqCommand::call
    SEQ_CALL,                      ///< Calls a #SeqCall once and goes on.
    SEQ_WAIT,                      ///< Calls a #SeqTest in every frame until it does not return 0, then goes on in that
                                   ///< same frame.
    SEQ_CALL_WITH,                 ///< #SEQ_CALL for a #SeqCallWith, which also gets SeqCommand::count. Not used.
    SEQ_WAIT_WITH,                 ///< #SEQ_WAIT for a #SeqTestWith, which also gets SeqCommand::count. Not used.
    // ---- 4: ask a function, SeqCommand::call, and jump if it does not return 0. Otherwise go on. Never waits
    SEQ_IF_SKIP,                   ///< Yes moves by SeqCommand::skip rows.
    SEQ_IF_GO,                     ///< Yes goes to the row SeqCommand::target. Not used.
    SEQ_IF_SKIP_WITH,              ///< #SEQ_IF_SKIP for a #SeqTestWith, which gets SeqCommand::count. Not used.
    SEQ_IF_GO_WITH,                ///< #SEQ_IF_GO for a #SeqTestWith, which gets SeqCommand::count. Not used.
    // ---- 8: remember a place
    SEQ_KEEP,                      ///< Remembers the next row in SeqThread::kept. Not used.
    SEQ_IF_KEPT,                   ///< Asks a #SeqTest. Yes goes to the remembered row. Without one the program
                                   ///< crashes. Not used.
    // ---- 10: set functions, SeqCommand::call. NULL switches one off
    SEQ_EACH_FRAME,                ///< Sets CSeq_Base::eachFrame, a #SeqCall for every frame from this one on.
    SEQ_EACH_FRAME_2,              ///< Sets CSeq_Base::eachFrame2, a second one. Not used.
    SEQ_ON_DRAW,                   ///< Sets CSeq_Base::onDraw, a #SeqCall. It replaces the one that hides and shows the
                                   ///< movie, and it is not called while drawing, in spite of the name. Not used.
    SEQ_ON_LABEL,                  ///< Sets CSeq_Base::onLabel, a #SeqLabel. Not used.
    // ---- 14: jump and wait
    SEQ_GO,                        ///< Goes to the row SeqCommand::go, usually in another table.
    SEQ_SKIP,                      ///< Moves by SeqCommand::count rows.
    SEQ_TIME,                      ///< Waits SeqCommand::time seconds. What the last wait of this kind took too long is
                                   ///< taken off, and so is the time of a #SEQ_FRAMES right before it.
    SEQ_FRAMES,                    ///< Waits SeqCommand::flags frames. 0 does not wait.
    SEQ_TIME_CONFIG,               ///< #SEQ_TIME for a number in the file of #SEQ_CONFIG. SeqCommand::text is its name,
                                   ///< SeqCommand::more only appears in the log. Hangs without file or number. Not
                                   ///< used.
    SEQ_TIME_CALL,                 ///< Asks a #SeqTime in SeqCommand::call for the seconds to wait. Not used.
    // ---- 20: ends, sub-scripts and loops
    SEQ_END,                       ///< Ends the script, and CSequence::Step() deletes it. In the second thread it does
                                   ///< nothing. Not used.
    SEQ_SUB,                       ///< Goes to the table SeqCommand::go. #SEQ_RETURN there comes back to the row after
                                   ///< this one. Up to five deep.
    SEQ_RETURN,                    ///< Goes back to where #SEQ_SUB was. Without one the program crashes.
    SEQ_LOOP,                      ///< The rows up to #SEQ_LOOP_END are to run SeqCommand::count times, at least once.
                                   ///< Up to four deep. Not used.
    SEQ_LOOP_END,                  ///< If rounds are left, moves by SeqCommand::count rows. That has to be a negative
                                   ///< number that leads to the row after #SEQ_LOOP. Not used.
    SEQ_BESIDE,                    ///< Starts the table SeqCommand::go as the second thread, in the same frame, in
                                   ///< place of one that is running. That thread never ends by itself. Not used.
    // ---- 26: numbers
    SEQ_FLAG_SET,                  ///< Sets the bits SeqCommand::flags in CSeq_Base::flags. Not used.
    SEQ_FLAG_CLEAR,                ///< Clears the bits SeqCommand::flags in CSeq_Base::flags. Not used.
    SEQ_SET,                       ///< Sets the script number to SeqCommand::value.
    SEQ_ADD,                       ///< Adds SeqCommand::value to the script number. Not used.
    // ---- 30: compare the script number with SeqCommand::value
    SEQ_GO_EQUAL,                  ///< If equal, goes to the row SeqCommand::go. Not used.
    SEQ_SKIP_EQUAL,                ///< If equal, moves by SeqCommand::flags rows. Not used.
    SEQ_WAIT_EQUAL,                ///< Waits until they are equal. Not used.
    SEQ_END_EQUAL,                 ///< Waits until they are equal and then ends the script, see #SEQ_END. Does nothing
                                   ///< in the second thread. Not used.
    // ---- 34: the movie, and the settings file
    SEQ_PLAY,                      ///< Moves the movie to the label SeqCommand::text and plays it. SeqCommand::more is
                                   ///< the path of a clip whose label it is, empty for a label that the movie exports
                                   ///< itself. Does not wait for anything. Hangs if there is no such label.
    SEQ_WAIT_LABEL,                ///< Waits until a movie of the screen passes the label SeqCommand::text. It has to
                                   ///< begin with `tg_` or `se_`, and to be passed after the wait has begun.
    SEQ_TEXT,                      ///< Writes SeqCommand::more into the text field at the path SeqCommand::text. Hangs
                                   ///< if there is no such field. Not used.
    SEQ_TEXT_CONFIG,               ///< #SEQ_TEXT with a text from the file of #SEQ_CONFIG. SeqCommand::more is its
                                   ///< name. Hangs without file or text. Not used.
    SEQ_CONFIG,                    ///< Opens the settings file SeqCommand::text for this script, CSeq_Base::config.
                                   ///< Goes on if there is none. Not used.
    // ---- 39: labels of the script itself. The table has to start with SEQ_BEGIN and to end with SEQ_FINISH
    SEQ_IF_LABEL,                  ///< Asks a #SeqTest in SeqCommand::call. Yes goes to the row after the #SEQ_LABEL
                                   ///< called SeqCommand::text. If there is none, the program crashes.
    SEQ_GO_LABEL,                  ///< Goes to the row after the #SEQ_LABEL called SeqCommand::text. If there is none,
                                   ///< the program crashes.
    SEQ_LABEL,                     ///< A place called SeqCommand::text. Does nothing.
    SEQ_BEGIN,                     ///< First row of a table with labels, where the search ends. Does nothing.
    SEQ_FINISH,                    ///< Last row of a table with labels. Works like #SEQ_RETURN when a script gets
                                   ///< there.
    SEQ_TEXT_CALL                  ///< #SEQ_TEXT with the text from a #SeqText in SeqCommand::call.
};

/** One row of a script. 88 bytes. What the fields mean depends on #op, see #SeqOp. Never changed while it runs. */
struct SeqCommand {
    int op;                        ///< What to do, a #SeqOp.
    /** What the step works with. */
    union {                        // +04
        void* call;                ///< Function of the step. Its type follows from #op.
        SeqCommand* go;            ///< Row to go to.
        int flags;                 ///< Bits, frames or rows, for #SEQ_FLAG_SET, #SEQ_FRAMES and #SEQ_SKIP_EQUAL.
    };                             ///< What the step works with.
    int count;                     ///< +08 Rows to move, rounds of a loop, or the number for a function `..._WITH`.
    /** A second place or number. */
    union {                        // +0C
        SeqCommand* target;        ///< Row to go to when a function says yes, only for #SEQ_IF_GO.
        int skip;                  ///< Rows to move when a function says yes.
        int value;                 ///< Number to set, add or compare.
    };                             ///< A second place or number.
    float time;                    ///< +10 Seconds, for #SEQ_TIME.
    char unknown14[0xC];           ///< Unknown. Nothing in the decompiled source uses it.
    std::string text;              ///< +20 Label, path, file or name of a setting.
    std::string more;              ///< +3C Clip, text or name of a setting that goes with #text.
};

/** How far a script has come. 64 bytes. Every CSeq_Base has two, see #SEQ_BESIDE. */
struct SeqThread {
    SeqCommand* at;                ///< Next step, or the one that is waiting. NULL when the thread does not run. During
                                   ///< a frame it still shows where that frame began.
    SeqCommand** top;              ///< Next free place in #calls, which fills from the end.
    SeqCommand* calls[5];          ///< +08 Where #SEQ_RETURN goes back to.
    int loops[5];                  ///< +1C Rounds left of each loop, by #depth. The first one is not used.
    int depth;                     ///< +30 Loops the script is in, 0 for none.
    SeqCommand* kept;              ///< +34 Row remembered by #SEQ_KEEP, NULL for none.
    float wait;                    ///< +38 Seconds until the next step. Runs on below 0 while something else is waited
                                   ///< for.
    int count;                     ///< +3C Frames until the next step. The step is done when this and #wait are 0 or
                                   ///< less.
};

/**
 * What CSeq_Base::Setup() needs to know about a new script. 92 bytes.
 *
 * Every screen fills it in the same way: its script and its movie, 1 for #flags and #work, 0 for the rest.
 */
struct SeqSetup {
    /** Frees the texts. */
    ~SeqSetup();

    SeqCommand* script;            ///< First row of the script.
    float unknown04,               ///< Unknown. 0 in every screen, and nothing reads it.
          unknown08,               ///< Unknown. 0 in every screen, and nothing reads it.
          unknown0C;               ///< Unknown. 0 in every screen, and nothing reads it.
    int unknown10;                 ///< Copied to CSeq_Base::unknown108. 0 in every screen.
    int flags;                     ///< +14 First value of CSeq_Base::flags. 1 in every screen.
    int work;                      ///< +18 First value of CSeq_Base::work. 1 in every screen.
    int unknown1C;                 ///< Copied to CSeq_Base::unknown08. 0 in every screen.
    std::string movie;             ///< +20 File name of the movie, as in the screen's `MovieList`. Empty for none.
    std::string unknown3C;         ///< Unknown. Empty in every screen, and nothing reads it.
    int unknown58;                 ///< Unknown. 0 in every screen, and nothing reads it.
};

class CSeqTaskBase;
class CSequence;

/**
 * A running script and the movie it moves. 276 bytes.
 *
 * A screen makes one when it is loaded, gives it a SeqSetup and puts it into CSequence::scripts. The functions of the
 * steps get it as their parameter.
 */
class CSeq_Base {
public:
    /** Leaves everything but the texts and the movie unset. Setup() must follow. */
    CSeq_Base();
    /** Lets go of the movie. */
    // EXTERN: GC471 0x0040cb90 ??_GCSeq_Base@@UAEPAXI@Z
    virtual ~CSeq_Base();
    /** Lets go of the movie. The screen still holds it. Called by the destructor. */
    void DropMovie();
    /** The script's movie, NULL for none. Most steps get their movie here. */
    Anim::Movie* Movie();
    /**
     * Moves the movie, or a clip in it, to a frame label and plays it from there.
     * @param label  Name of the label.
     * @param clip   Path of the clip that has the label, such as `/a/b`. NULL looks among the labels that the movie
     *               exports, which also know their clip.
     * @return 1 when it was found, 0 when it was not or there is no movie.
     * @callers CSeq_Base::Step()
     */
    int Goto(const char* label, const char* clip);
    /**
     * Gets a movie from the cache. It is the same one that the screen draws.
     *
     * The movie has to be loaded, which holds for a screen from #TASK_LOADED on. Otherwise there is none.
     * @param name  File name, up to 255 characters. An empty one leaves the movie as it is.
     * @callers CSeq_Base::Setup()
     */
    void SetMovie(const char* name);
    /**
     * Prepares the script. It starts with the next Step().
     * @param owner  The screen. It becomes #task if it is a CSeqTaskBase, as all are.
     * @param setup  What to run. Not kept.
     * @return Always 1.
     */
    int Setup(CSequence* owner, SeqSetup* setup);
    /**
     * Runs the script for one frame: both threads up to their next wait, then #eachFrame, #eachFrame2 and #onDraw.
     * @return 0 once the script has ended, otherwise 1.
     * @callers CSeq_Base::Running()
     * @quirk A step that does not find its label, a #SEQ_RETURN too many and #SEQ_IF_KEPT without #SEQ_KEEP all end up
     *        at row NULL, and the program crashes. Loops that are too deep are noticed, but the check does nothing.
     */
    int Step();
    /** Runs one frame, see Step(). Returns 0 once the script has ended, otherwise 1. */
    int Running();

    CSeqTaskBase* task;            ///< +04 The screen that owns the script.
    int unknown08;                 ///< SeqSetup::unknown1C. Nothing in the decompiled source reads it.
    MoviePtr movie;                ///< +0C The movie, or empty.
    std::string movieName;         ///< +10 File name of the movie.
    std::string lastLabel;         ///< +2C Label of the last Goto(). Nothing else reads it.
    std::string waitLabel;         ///< +48 Label that #SEQ_WAIT_LABEL waits for, empty for none.
    int waiting;                   ///< +64 1 until #waitLabel is passed. CSeqTaskBase::OnFrameLabel() sets it to 0.
    float elapsed;                 ///< +68 Length of the last frame, in seconds.
    int id;                        ///< +6C Running number of the script since the program started. Nothing reads it.
    int running;                   ///< +70 0 once the script has ended.
    int work;                      ///< +74 A number for the script itself. Nothing reads it, SetScriptNumber() is used
                                   ///< instead.
    SeqCall eachFrame;             ///< +78 Called at the end of every Step(), NULL for none. RunScript() does not
                                   ///< change it.
    SeqCall eachFrame2;            ///< +7C Called after #eachFrame. Always NULL in the game.
    SeqCall onDraw;                ///< +80 Called last in every Step(). Starts as ShowMovie(), which applies
                                   ///< #SEQ_HIDDEN.
    SeqLabel onLabel;              ///< +84 Called for every label of the screen's movies. Always NULL in the game.
    SeqThread threads[2];          ///< +88 The script itself, and the one started by #SEQ_BESIDE.
    int unknown108;                ///< SeqSetup::unknown10. Nothing in the decompiled source reads it.
    int flags;                     ///< +10C #SEQ_HIDDEN hides the movie. Bit 1 is always set and nothing asks for it.
    CVarContainer* config;         ///< +110 File opened by #SEQ_CONFIG, NULL for none. Not the screen's own file.
};
/**
 * Sets a thread back to nothing: no place, no calls, no loops, no wait.
 * @param thread  The thread.
 * @callers RunScript(), CSeq_Base::Setup(), CSeq_Base::Step()
 */
void ResetThread(SeqThread* thread);
/**
 * Makes a script go on in another table. Called from the functions of steps.
 *
 * Only the first thread changes. The movie, CSeq_Base::eachFrame and the flags stay.
 * @param script    The script.
 * @param commands  First row of the table.
 * @param fresh 1 forgets the calls, loops and remembered place of the old table. 0 keeps them. Always 1 in the game.
 * @callers WaitRecruit(), ShowNext(), BeginLoop()
 * @quirk From a step it does nothing if `commands` is the very row at which this frame began.
 * @quirk If the old table waited for a label and the new one first waits for the same label, that wait is over at once.
 */
void RunScript(CSeq_Base* script, SeqCommand* commands, int fresh);
/** Closes the script's screen, see CSeqTaskBase::Close(). One of the last steps in the script of most screens. */
void CloseTask(CSeq_Base* script);

/** The list of scripts that a screen runs. 32 bytes. Only used as a base of CSeqTaskBase. */
class CSequence {
public:
    /** Starts with an empty list. */
    CSequence();
    /** Deletes the scripts. */
    // EXTERN: GC471 0x0040d0d0 ??_GCSequence@@UAEPAXI@Z
    virtual ~CSequence();
    /**
     * Runs every script for one frame and deletes those that have ended.
     * @callers CSeqTaskBase::Update()
     */
    void Step();
    /** Deletes all scripts. Called when the screen ends. */
    void Clear();
    // EXTERN: GC471 0x0040d390 ?push_back@?$list@PAVCSeq_Base@@V?$allocator@PAVCSeq_Base@@@std@@@std@@QAEXABQAVCSeq_Base@@@Z

    std::list<CSeq_Base*> scripts; ///< +04 The scripts. Owned. Every screen of the game has just one.
};

/** States of a screen, CSeqTaskBase::state. */
enum {
    TASK_ENDED = 0,                ///< Waits until its children are gone, then ends itself.
    TASK_LOADING = 1,              ///< Its movies are being loaded. Set by CSeqTaskBase::Init().
    TASK_LOADED = 2,               ///< Everything is there. The screen itself has to start its script and go on.
    TASK_RUNNING = 3,              ///< The script runs.
    TASK_ENDING = 99               ///< Closed. Waits until nothing is being loaded any more. The script stands still.
};

/**
 * A screen, or a task that starts screens. 164 bytes.
 *
 * Loads the movies named in its settings file, runs scripts, draws the movies, and keeps a list of child tasks. The
 * classes of the screens add their own work to Update() in the state #TASK_LOADED and call the function here for the
 * rest.
 */
class CSeqTaskBase : public gw::GWTask, public CSequence, public Anim::IFrameLabelHandler {
public:
    /** Makes a screen without a parent. #state and #config stay unset until Init(). */
    CSeqTaskBase();
    /** Lets go of the movies. Term() has done the rest before. */
    virtual ~CSeqTaskBase();
    /**
     * Reads the settings file and begins to load the movies in its table `MovieList`.
     *
     * Each row of the table has the names of the movie (`.rvb`) and of its pictures (`.mtx`). With movies, the screen
     * also begins to listen to labels, see OnFrameLabel().
     * @quirk #config stays unset if ConfigPath() gives no file.
     */
    virtual void Init();
    /**
     * Goes from state to state, and runs the scripts in #TASK_RUNNING.
     *
     * The step from #TASK_LOADED to #TASK_RUNNING is left to the class of the screen.
     */
    virtual void Update();
    /**
     * Draws all its movies at depth 1300, in every state, once everything is loaded.
     *
     * Movies move on by a frame when they are drawn, so this also plays them.
     */
    virtual void Draw();
    /** Deletes the scripts, takes the movies out of the cache and stops listening to labels. Called by EndTask(). */
    virtual void Term();
    /**
     * Whether nothing holds up the end of the screen any more. Asked in every frame of #TASK_ENDED.
     * @return 1 without children, otherwise 0. Screens with pictures of their own also wait for those.
     */
    virtual int NoChildren();
    /**
     * Asks the screen and all its children to end.
     *
     * Sets #TASK_ENDING. Update() then ends the task when nothing is being loaded and all children are gone.
     */
    virtual void Close();
    /**
     * Ends the screen and all its children at once, without waiting for anything.
     *
     * Only for the end of the program, see CAppMother::End().
     */
    virtual void Kill();
    /** Path of the settings file, NULL for none. Here NULL. The screens override it. */
    // EXTERN: GC471 0x0040a120
    virtual const char* ConfigPath();
    /**
     * Hears about the labels that begin with `tg_` or `se_`, from all movies on the screen.
     *
     * If the movie is one of its own, it passes the label to CSeq_Base::onLabel and ends the wait of #SEQ_WAIT_LABEL.
     * A label `se_NAME` also plays the sound `NAME`.
     * @param clip   The clip that has the label.
     * @param frame  The label. Our movie player passes one label at a time.
     * @quirk The sound is played for every movie, also of other tasks. Two screens that listen at the same time would
     *        play it twice, and without one the sounds of the common movie are not heard.
     */
    virtual void OnFrameLabel(Anim::Instance* clip, Anim::Frame* frame);

    /** How many children it has. Asked by CGameTask::Update(). */
    int ChildCount();
    /**
     * Whether a child is still there. This is how a screen's end is noticed.
     * @param id  Number given to TaskPlace.
     * @return 1 if it is there, in any state, otherwise 0.
     * @callers CGameTask::Update(), CGameTotalTask::Update(), WaitTitle() and the other waits of the attract loop
     */
    int HasChild(unsigned id);
    /**
     * Finds a child.
     * @param id  Number given to TaskPlace.
     * @return The child, or NULL.
     * @callers CGameTask::Update(), CGameTotalTask::Update(), WaitTitle() and the other waits of the attract loop
     */
    CSeqTaskBase* Child(unsigned id);
    /**
     * Whether no movie is being loaded, neither for this screen nor for any other.
     * @return 1 if everything is loaded, for the children too, otherwise 0.
     * @callers CSeqTaskBase::Update(), CSeqTaskBase::Draw()
     */
    int Loaded();
    /** Takes itself off its parent's list. The task goes on. Called when it ends. */
    void Leave();
    /**
     * Becomes the child of another task. Must be called once, right after TaskPlace::Start().
     * @param parent  The new parent. NULL does nothing.
     * @callers CGameTask::Update(), CGameTotalTask::Update(), ShowNext(), BeginLoop(), WaitRecruit()
     */
    void Join(CSeqTaskBase* parent);

    std::vector<std::string> movieNames;               ///< +4C File names of the movies asked for by Init().
    std::vector<MoviePtr> movies;  ///< +64 The movies, once they are loaded, in the order of `MovieList`.
    std::list<CSeqTaskBase*> children;                 ///< +7C Child tasks. The engine owns them.
    CSeqTaskBase* parent;          ///< +98 The parent, NULL for none.
    int state;                     ///< +9C #TASK_LOADING and so on.
    CVarContainer* config;         ///< +A0 The settings file. Belongs to Configs().
};

/**
 * Compares two texts, for labels of movies above all. Upper and lower case count.
 * @param a  First text.
 * @param b  Second text.
 * @return 0 when they are the same, below 0 when `a` comes first, above 0 when `b` does.
 * @callers The label functions of the screens, in many places
 */
// EXTERN: GC471 0x0040ce30
int CompareText(const char* a, const char* b);
/**
 * Writes a line for the developers. Empty in the original, our program writes it into `arcade.log`.
 * @param format  Text and places for numbers, as for `printf`. The numbers follow.
 */
// EXTERN: GC471 0x00441fc0
void Log(const char* format, ...);
/**
 * Copies a text. NULL for either pointer does nothing.
 * @param text      The text.
 * @param[out] out  Where to.
 * @param size      Room there in bytes, with the 0 at the end. A longer text ends the program (`strcpy_s`).
 * @callers CSeqTaskBase::OnFrameLabel(), CSeq_Base::SetMovie(), CSeq_Base::Step(), SendReissue(), SendInsert()
 */
// EXTERN: GC471 0x00633a50
void CopyText(const char* text, char* out, int size);
/**
 * Copies a text, exactly like CopyText(). In spite of its name it converts nothing.
 * @param text      The text.
 * @param codePage  Never used. -1 in all calls but one. The working name is probably wrong.
 * @param[out] out  Where to.
 * @param size      Room there in bytes, with the 0 at the end. A longer text ends the program (`strcpy_s`).
 * @callers The screens, for names, notes and file names, in many places
 * @unsure What the second parameter was meant for. It may be the length of the text, with -1 for all of it: KeepName()
 *         passes 9, the size of its buffer.
 */
// EXTERN: GC471 0x00633a80
void ConvertText(const char* text, int codePage, char* out, int size);
