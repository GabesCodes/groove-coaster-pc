/**
 * @file
 * Small functions that no other file has: how the main loop reaches the song, the player's session, and the region.
 */
#include "flow.hpp"
#include "../../decomp/src/tune.h"
#include "../../decomp/src/params.h"
#include "../../decomp/src/resource.h"
#include "../../decomp/src/loaders.h"
#include "../../decomp/src/stage.h"
#include <stdarg.h>

namespace flow {
void createTune(){::Tune();}
void closeTune(){::Tune()->Free();}
// The original tries a song's music again for ever when it is missing or not a sound.
bool musicStuck(){
    static int frames=0;
    const auto* tune=::Tune();
    const bool waits=hasTask("CGameMainTask")&&(tune->step_==STEP_SOUND||(tune->step_==STEP_SOUND_WAIT&&!filesPending()));
    frames=waits?frames+1:0;
    return frames==300;
}
}

int CTuneGameManager::Step(){return step_;}
namespace flow {CNesysCommTask* session; ///< The task that keeps the player's records. NULL at first.
}
Session* CurrentSession(){return flow::session;}
int Region(){return 2;}

int CheckDevice(){return ReloadItemPictures()?1:0;}

void CCommonPanel::Draw(){}

