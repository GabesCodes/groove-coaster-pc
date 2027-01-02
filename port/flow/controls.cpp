/**
 * @file
 * The boosters: keyboard and controllers, see `port/devices.hpp`.
 */
/** Keeps `min` and `max` of `windows.h` away: `devices.hpp` uses `std::min` and `std::max`. */
#define NOMINMAX
#include "flow.hpp"
#include "buttons.hpp"
#include "../devices.hpp"
#include "../../decomp/src/input.h"

namespace flow {
namespace {
/** Keyboard and controllers. */
devices::Devices boosters;
bool started=false,                ///< #boosters is running.
    scripted=false;                ///< A test presses the buttons, see pressForTest().
ButtonStates now;                  ///< This frame's buttons. Bit 0 is the game's switch 5, `SWITCH_LEFT`.
unsigned test=0;                   ///< What the test holds.
}
void pressForTest(unsigned bits){scripted=true;test=bits;}
#ifdef PC_EDITION
/** Ends what pressForTest() began: the devices are read again. For the quick start. */
void releaseForTest();
void releaseForTest(){scripted=false;test=0;}
ButtonStates& buttonStates(){return now;}
bool testPresses(){return scripted;}
/** Looks for the controllers again. Returns how many there are, or -1 while a test presses the buttons. */
int lookForControllers();
int lookForControllers(){
    if(scripted||!started)return -1;
    boosters.look();
    return boosters.controllers();
}
#endif
unsigned typingBits(){return scripted?0:boosters.typing();}
bool boosterKey(unsigned code){return !scripted&&boosters.uses(code);}
void readControls(){
    if(!scripted&&!started){started=true;boosters.start(window,GetModuleHandleW(nullptr));}
    now.feed(scripted?test:boosters.read());
}
/**
 * Whether a switch of the cabinet exists here.
 * @param n  Number of the switch.
 * @return True for the ten switches of the boosters, 5 to 14.
 */
static bool wired(int n){return n>=SWITCH_LEFT&&n<SWITCH_LEFT+10;}
}
using namespace flow;
bool SwitchDown(int n){return wired(n)&&now.held>>(n-SWITCH_LEFT)&1;}
bool SwitchPressed(int n){return wired(n)&&now.pressed>>(n-SWITCH_LEFT)&1;}
bool SwitchReleased(int n){return wired(n)&&now.released>>(n-SWITCH_LEFT)&1;}
bool SwitchRepeated(int n){return wired(n)&&now.repeated>>(n-SWITCH_LEFT)&1;}
/** Whether a key of the developers' keyboard is down. Never. */
int KeyDown(int){return 0;}
