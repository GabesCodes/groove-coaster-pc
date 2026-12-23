/**
 * @file
 * The parts of the GameWare engine that the tasks run on, rewritten: the task list (`0045C100` to `0045C590`) and the
 * draw queue.
 *
 * Also the threads that the game starts, because quitting has to wait for them.
 */
#include "flow.hpp"
#include <stdarg.h>
#include "../../decomp/src/common2d.h"

namespace flow {
/** Kinds of commands in the draw queue. The numbers are the original's. */
enum {
    DRAW_QUAD=0,                   ///< A `QuadCall`: a flat picture, see drawQuad().
    DRAW_TEXT=2,                   ///< A text of the engine. Not drawn: there is no CreateText() here.
    DRAW_STATES=3,                 ///< Render states. Not needed, runQueue() sets the usual ones before each command.
    DRAW_MOVIE=4,                  ///< A `MovieDraw`, see drawMovie().
    DRAW_CALL=5                    ///< A `DrawCall`: a function of the game that draws.
};
namespace {
/** A task's place in the list. Kept inside each `GWTask`, at +04 as in the original. */
struct Node {
    gw::GWTask* task;              ///< The task it belongs to.
    Node *next,                    ///< Next in the list, or in the list of ended ones. NULL at the end.
        *before;                   ///< Previous one. NULL for the first.
    const char* name;              ///< Name it was started with. Not copied.
    int priority;                  ///< Smaller ones run first.
    unsigned id;                   ///< The number that tells a screen's children apart.
    unsigned paused;               ///< Updates left to skip, ~0 for ever. A task that skips is not drawn either.
};
static_assert(sizeof(Node)<=sizeof(gw::GWTask)-sizeof(void*));
Node *first=nullptr,               ///< The first task, or NULL.
    *ended=nullptr;                ///< Ended tasks that the next updateTasks() deletes, or NULL.
/**
 * The place of a task in the list.
 * @param t  The task.
 * @return Its Node, inside the task.
 */
Node& node(gw::GWTask* t){return *reinterpret_cast<Node*>(t->unknown04);}
}
// 0045C250
void updateTasks(){
    for(Node* n=ended;n;){
        Node* next=n->next;
        delete n->task;
        n=next;
    }
    ended=nullptr;
    // Like the original, a task that ended the next one cuts this round short.
    // Remove(), always called before EndTask, keeps the ended one from running.
    for(Node *n=first,*next;n;n=next){
        next=n->next;
        if(!n->paused)n->task->Update();
        else if(n->paused!=~0u)--n->paused;
    }
}
// 0045C2C0
void drawTasks(){
    for(Node* n=first;n;n=n->next)if(!n->paused)n->task->Draw();
}
/**
 * Finds a task by name.
 * @param name  The name it was started with.
 * @return The first one of that name, or NULL.
 */
gw::GWTask* findTask(const char* name){
    for(Node* n=first;n;n=n->next)if(n->name&&!strcmp(n->name,name))return n->task;
    return nullptr;
}
bool hasTask(const char* name){return findTask(name)!=nullptr;}
namespace {
/**
 * Threads the game has started, one handle of our own for each.
 *
 * Song select builds its lists on a thread. The original ends its tasks without waiting for it, which frees the lists
 * under the thread's hands.
 */
std::vector<HANDLE> workers;}
void joinWorkers(){
    for(HANDLE h:workers){
        SetThreadPriority(h,THREAD_PRIORITY_NORMAL);
        WaitForSingleObject(h,INFINITE);
        CloseHandle(h);
    }
    workers.clear();
}
void endTasks(){
    joinWorkers();
    while(first)EndTask(first->task);
    updateTasks();
}
}
using flow::node;
uintptr_t startWorker(void* security,unsigned stack,unsigned (__stdcall* run)(void*),void* argument,unsigned flags,unsigned* id){
    const uintptr_t thread=_beginthreadex(security,stack,run,argument,flags,id);
    std::erase_if(flow::workers,[](HANDLE h){return WaitForSingleObject(h,0)==WAIT_OBJECT_0&&CloseHandle(h);});
    HANDLE copy=nullptr;           // the game closes its own
    if(thread&&DuplicateHandle(GetCurrentProcess(),HANDLE(thread),GetCurrentProcess(),&copy,0,FALSE,DUPLICATE_SAME_ACCESS))
        flow::workers.push_back(copy);
    return thread;
}
void keepDisplayOn(){SetThreadExecutionState(ES_DISPLAY_REQUIRED|ES_SYSTEM_REQUIRED);}

namespace gw {
const char* GWObject::Unknown(){return "";}
GWTask::GWTask(){auto& n=node(this);n={};n.task=this;}
GWTask::~GWTask(){}
void GWTask::Init(){}
void GWTask::Update(){}
void GWTask::Draw(){}
void GWTask::Term(){}
void GWTask::Remove(int updates){node(this).paused=unsigned(updates);}
unsigned GWTask::Id(){return node(this).id;}
}
TaskPlace::TaskPlace(int p,unsigned i,const char* n):priority(p),id(i),name(n){}
// 0045C4B0: behind the tasks of the same priority, then Init at once.
gw::GWTask* TaskPlace::Start(gw::GWTask* task){
    using namespace flow;
    auto& n=node(task);
    n.priority=priority;n.id=id;n.name=name;
    Node *at=first,*last=nullptr;
    while(at&&at->priority<=priority){last=at;at=at->next;}
    n.next=at;n.before=last;
    if(at)at->before=&n;
    if(last)last->next=&n;else first=&n;
    note("Start %s",name);
    task->Init();
    return task;
}
// 0045C3D0: the task is deleted at the start of the next update.
void EndTask(gw::GWTask* task){
    using namespace flow;
    if(!task)return;
    auto& n=node(task);
    note("End %s",n.name?n.name:"?");
    task->Term();
    if(n.before)n.before->next=n.next;else first=n.next;
    if(n.next)n.next->before=n.before;
    n.next=ended;n.before=nullptr;
    ended=&n;
}

namespace flow {
namespace {
/** A command that waits to be drawn. */
struct Command {
    unsigned kind;                 ///< #DRAW_QUAD and so on.
    float depth;                   ///< Smaller ones are drawn first. Equal ones in the order in which they came.
    std::vector<char> data;        ///< The command itself, copied byte by byte.
};
std::vector<Command> commands;     ///< What was queued since the last runQueue().
DrawList list;                     ///< The one draw list that the game sees. DrawList::Add() puts everything into
                                   ///< #commands.
/**
 * The engine's draw lists as the game sees them.
 *
 * The original keeps one list per thread and sorts them by depth at the end of the frame. Here there is only one.
 */
struct Queue final:DrawLists {
    /** Does nothing. The queue lasts as long as the program. */
    void Release()override{}
    /** Does nothing. */
    ~Queue()override{}
    /** Unused function of the engine's class. */
    void Unknown08()override{}
    /**
     * Gives the list to add commands to.
     * @param[out] out  The list.
     * @return Always 0.
     */
    int Take(DrawList** out)override{*out=&list;return 0;}
    /** Takes the list back. Nothing to do. Always 0. */
    int Give(DrawList*)override{return 0;}
    /**
     * Ends the frame's list. Nothing to do, runQueue() sorts. This and Finished() are in no header, see `FrameLists`
     * in `demoloop.cpp` of the game.
     */
    virtual void Finish(){}
    /** The finished list, for DrawFrame(). */
    virtual void* Finished(){return &list;}
} queue;                           ///< The one object, see Lists().
}
void runQueue(void (*screenStates)()){
    // A drawing function may queue more, for the next frame.
    std::vector<Command> now;
    now.swap(commands);
    std::stable_sort(now.begin(),now.end(),[](auto& a,auto& b){return a.depth<b.depth;});
    for(auto& c:now){
        screenStates();
        if(c.kind==DRAW_MOVIE)drawMovie(c.data.data());
        else if(c.kind==DRAW_CALL)reinterpret_cast<const DrawCall*>(c.data.data())->draw();
        else if(c.kind==DRAW_QUAD)drawQuad(c.data.data());
        else if(c.kind!=DRAW_STATES&&c.kind!=DRAW_TEXT)note("Unknown draw command %u",c.kind);
    }
}
}
bool DrawList::Add(unsigned kind,float depth,const void* command,unsigned size){
    auto* bytes=static_cast<const char*>(command);
    flow::commands.push_back({kind,depth,{bytes,bytes+size}});
    if(kind==flow::DRAW_MOVIE)flow::keepMovie(command);
    return true;
}
/** Draws the frame. Called by the game's `CLoopLastTask` when every task has queued its drawing. */
void DrawFrame(void*);
void DrawFrame(void*){flow::runQueue(flow::defaultStates);}
DrawLists::~DrawLists(){}
void DrawLists::Release(){}
void DrawLists::Unknown08(){}
int DrawLists::Take(DrawList**){return 0;}
int DrawLists::Give(DrawList*){return 0;}
DrawLists* Lists(){return &flow::queue;}

