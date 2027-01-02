/**
 * @file
 * The player's shortcuts in the running game, see `port/shortcuts.hpp`: what a button, or several controls together, open.
 *
 * In a menu they are read with the boosters, and what belongs to a shortcut does not reach the game. In a song the boosters are
 * read by the arcade program's own function and nothing is changed. Then only shortcuts with another control count, for the pause
 * and for a restart.
 */
#pragma once
#include "../shortcuts.hpp"
#include <string>
namespace pc {
/** Reads the boosters for a frame, in the place of `flow::readControls()`, and notes which shortcuts are pressed. */
void readWithShortcuts();
/** Windows has told that a device was plugged in, or is gone. */
void controllersChange();
/** Looks for the controllers again after that, as soon as no song runs. Once a frame. */
void watchControllers();
/** What a program that is still starting ignores. Call it once a frame. @param ready  The game has begun. */
void shortcutsCount(bool ready);
/**
 * Whether the player has given the shortcut for a favorite, if it is not both sticks together. The answer is given once.
 * @return False also when it is the usual one, which `sticks.hpp` sees.
 */
bool favoriteShortcut();
/** The same for the end of Free Play. */
bool stopShortcut();
/** Whether an action still has its usual sign with both sticks. */
bool usualSign(shortcuts::Action a);
/** The shortcut of an action in a few words for a hint, such as `Button 9`. Empty for none. */
std::wstring shortcutName(shortcuts::Action a);
/** The buttons of an Xbox controller that open the menu without any choice. Those with a shortcut of their own are left out. */
unsigned startButtons();
}
