/**
 * @file
 * CSeqTaskBase, the common part of every screen: its states, movies and child tasks. The scripts are in `sequence.cpp`.
 */
#include <windows.h>
#include "task.h"
#include "voice.h"

// FUNCTION: GC471 0x0062f130
int CSeqTaskBase::ChildCount()
{
    return children.size();
}

// FUNCTION: GC471 0x0062f150
int CSeqTaskBase::NoChildren()
{
    return children.size() == 0;
}

// FUNCTION: GC471 0x0062f170
int CSeqTaskBase::HasChild(unsigned id)
{
    CSeqTaskBase* task = NULL;
    std::list<CSeqTaskBase*>::iterator itNo = children.begin();
    while (itNo != children.end()) {
        task = *itNo;
        if (task != NULL && task->Id() == id) {
            return 1;
        }
        itNo++;
    }
    return 0;
}

// FUNCTION: GC471 0x0062f1f0
CSeqTaskBase* CSeqTaskBase::Child(unsigned id)
{
    CSeqTaskBase* task = NULL;
    std::list<CSeqTaskBase*>::iterator itNo = children.begin();
    while (itNo != children.end()) {
        task = *itNo;
        if (task != NULL && task->Id() == id) {
            return task;
        }
        itNo++;
    }
    return NULL;
}

// FUNCTION: GC471 0x0062f270
void CSeqTaskBase::Close()
{
    state = TASK_ENDING;
    CSeqTaskBase* task = NULL;
    std::list<CSeqTaskBase*>::iterator itNo = children.begin();
    while (itNo != children.end()) {
        task = *itNo;
        if (task != NULL) {
            task->Close();
        }
        itNo++;
    }
}

// FUNCTION: GC471 0x0062f2f0
int CSeqTaskBase::Loaded()
{
    if (Movies()->cache.Get()->Loaded() == 0) {
        return 0;
    }
    CSeqTaskBase* task = NULL;
    std::list<CSeqTaskBase*>::iterator itNo = children.begin();
    while (itNo != children.end()) {
        task = *itNo;
        if (task != NULL && task->Loaded() == 0) {
            return 0;
        }
        itNo++;
    }
    return 1;
}

// FUNCTION: GC471 0x0062f390
void CSeqTaskBase::Draw()
{
    if (Loaded() != 0) {
        std::vector<MoviePtr>::iterator it;
        for (it = movies.begin(); it != movies.end(); it++) {
            Movies()->Draw(*it, 1300.0f, 0);
        }
    }
}

// FUNCTION: GC471 0x0062f430
void CSeqTaskBase::Leave()
{
    if (parent != NULL) {
        parent->children.remove(this);
        parent = NULL;
    }
}

// FUNCTION: GC471 0x0062f480
void CSeqTaskBase::Kill()
{
    Close();
    CSeqTaskBase* task = NULL;
    std::list<CSeqTaskBase*>::iterator itNo = children.begin();
    while (itNo != children.end()) {
        task = *itNo;
        itNo++;
        if (task != NULL) {
            task->Kill();
        }
    }
    Leave();
    Remove();
    EndTask(this);
}

// FUNCTION: GC471 0x0062f520
void CSeqTaskBase::Term()
{
    Clear();
    if (movieNames.size() > 0) {
        std::vector<std::string>::iterator it;
        for (it = movieNames.begin(); it != movieNames.end(); it++) {
            Movies()->cache.Get()->Drop(it->c_str());
        }
        Movies()->RemoveHandler(this);
    }
}

// FUNCTION: GC471 0x0062f5f0
CSeqTaskBase::~CSeqTaskBase()
{
}

// FUNCTION: GC471 0x0062f6a0
void CSeqTaskBase::Join(CSeqTaskBase* newParent)
{
    if (newParent != NULL) {
        newParent->children.push_back(this);
        parent = newParent;
    }
}

// FUNCTION: GC471 0x0062f6e0
void CSeqTaskBase::Init()
{
    state = TASK_LOADING;
    if (ConfigPath() != NULL) {
        config = Configs()->Load(ConfigPath());
        if (config != NULL) {
            CVarArray* list = config->Table("MovieList");
            if (list != NULL) {
                int count = list->Count();
                for (int i = 0; i < count; i++) {
                    const char* rvbId = list->At(i)->Row()->Text(0);
                    const char* mtxNo = list->At(i)->Row()->Text(1);
                    Log("rvb=%s mtx=%s\n", rvbId, mtxNo);
                    if (*rvbId != 0 && *mtxNo != 0) {
                        Movies()->cache.Get()->Request(rvbId, mtxNo);
                        Movies()->cache.Get()->StartLoading();
                        movieNames.push_back(rvbId);
                    }
                }
                if (movieNames.size() > 0) {
                    Movies()->AddHandler(this);
                }
            }
        }
    }
}

// FUNCTION: GC471 0x0062f8c0
CSeqTaskBase::CSeqTaskBase()
{
    parent = NULL;
}

// FUNCTION: GC471 0x0062f980
void CSeqTaskBase::OnFrameLabel(Anim::Instance* clip, Anim::Frame* frame)
{
    std::vector<MoviePtr>::iterator itNo;
    for (itNo = movies.begin(); itNo != movies.end(); itNo++) {
        MoviePtr movie = *itNo;
        if (clip->Root() == movie.Get()) {
            CSeq_Base* script = NULL;
            std::list<CSeq_Base*>::iterator atNo = scripts.begin();
            while (atNo != scripts.end()) {
                script = *atNo;
                if (script != NULL) {
                    if (script->onLabel != NULL) {
                        script->onLabel(script, clip, frame);
                    }
                    if (script->waiting != 0 && frame->HasLabel(script->waitLabel.c_str())) {
                        script->waiting = 0;
                    }
                }
                atNo++;
            }
        }
    }
    int count = frame->LabelCount();
    for (int i = 0; i < count; i++) {
        const char* label = frame->Label(i);
        if (label != NULL && strlen(label) > 3 && label[0] == 's' && label[1] == 'e' && label[2] == '_') {
            Log("flash se\n");
            char name[256];
            CopyText(label + 3, name, 256);
            GuideVoice()->Start(1, name, 0, 0, 0, 0);
        }
    }
}

// FUNCTION: GC471 0x0062fc60
void CSeqTaskBase::Update()
{
    switch (state) {
    case TASK_LOADING:
        if (Loaded() != 0) {
            std::vector<std::string>::iterator it;
            for (it = movieNames.begin(); it != movieNames.end(); it++) {
                MoviePtr movie = Movies()->cache.Get()->Make(it->c_str());
                movies.push_back(movie);
            }
            state = TASK_LOADED;
        }
        break;
    case TASK_LOADED:
        break;
    case TASK_RUNNING:
        Step();
        break;
    case TASK_ENDING:
        if (Loaded() != 0) {
            state = TASK_ENDED;
        }
        break;
    case TASK_ENDED:
        if (NoChildren()) {
            Leave();
            Remove();
            EndTask(this);
        }
        break;
    }
}

// FUNCTION: GC471 0x0040a120
const char* CSeqTaskBase::ConfigPath()
{
    return NULL;
}

// Written by the compiler for the virtual destructors.
// FUNCTION: GC471 0x0040d100 ??_GCSeqTaskBase@@UAEPAXI@Z
// FUNCTION: GC471 0x0040f1b0 ??_ECSeqTaskBase@@WCI@AEPAXI@Z
// FUNCTION: GC471 0x0040f1c0 ??_ECSeqTaskBase@@WEI@AEPAXI@Z
