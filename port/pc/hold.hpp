/**
 * @file
 * Holds the game: no time passes for it, and the music of a song stands still.
 *
 * While the game is held the main loop calls none of its tasks. When it goes on, every clock it can ask shows the same
 * time as before, and the music is at the same sample. So a song does not notice.
 */
#pragma once
namespace pc {
/**
 * The time that the game sees, in the place of the system's.
 * @param real  Milliseconds of the system's clock, or of the frames with `--fast`.
 * @return The same without the time for which the game was held, and with the time that fast frames have skipped.
 */
unsigned long gameClock(unsigned long real);
/** Stops the game's time. Nothing happens when it stands still already. */
void stopClock();
/** Lets the game's time go on. */
void runClock();
/**
 * From here on every frame counts as a sixtieth of a second, however fast it is done, until runFrames() is called with
 * false. For the quick start.
 * @param on  True begins, false goes back to the system's clock without a jump.
 */
void runFrames(bool on);
/** A frame of runFrames() is over. */
void frameDone();
/** Stops everything that sounds and remembers it. Nothing happens the second time. */
void stopSound();
/** Lets everything go on that stopSound() has stopped, at the same place. Sounds of the menus are left out. */
void runSound();
}
