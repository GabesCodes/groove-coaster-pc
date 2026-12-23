/**
 * @file
 * One question to the navigator's window. A file of its own because of the types it needs.
 */
#include "flow.hpp"
#include "../../decomp/src/selectgame.h"

namespace flow {
/** Loads the picture of the navigator's speech bubble. Call it until it says true. */
bool balloonLoaded();
bool balloonLoaded(){return Talker()->LoadBalloon();}
}
