/**
 * @file
 * Tells the test players of `autoplay.cpp` where the name entry is. A file of its own because of the script's types.
 */
#include "../../decomp/src/start.h"

namespace flow {
/**
 * Finds a task in the list. In `engine.cpp`.
 * @param name  The name it was started with.
 * @return The task, or NULL.
 */
gw::GWTask* findTask(const char* name);
/**
 * Where the start screen is with the name entry.
 * @return 0 when it is not there, 1 at the board of letters, 2 at a question that the name entry has called up.
 */
int naming();
int naming(){
    auto* start=static_cast<CSeqTaskBase*>(findTask("CStartTask"));
    if(!start)return 0;
    const SeqCommand* end=nameEntryScript;
    while(end->op!=SEQ_FINISH)++end;
    const auto inside=[&](const SeqCommand* at){return at>=nameEntryScript&&at<=end;};
    for(auto* script:start->scripts){
        auto& run=script->threads[0];
        if(inside(run.at))return 1;
        for(auto** back=run.top+1;back<=run.calls+4;++back)if(inside(*back))return 2;
    }
    return 0;
}
}
