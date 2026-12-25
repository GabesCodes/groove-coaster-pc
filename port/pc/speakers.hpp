/**
 * @file
 * Three ways from the game's sound to the loudspeakers.
 *
 * The game knows only DirectSound. speakers.cpp has a `DirectSoundCreate8()` of its own, which the linker takes before
 * that of Windows, so not a line of the game's sound code differs from the arcade program. Its buffers either pass
 * everything on to the real DirectSound, as at first, or are mixed here and go to Windows' newer interface (WASAPI),
 * with less delay. The way can be changed while something plays.
 */
#pragma once
#include <string>
namespace pc {
/** The ways, as `sound.way` in `pc.ini` has them. */
enum SoundWay {
    WAY_ARCADE=0,                  ///< DirectSound, like the arcade program. The usual one.
    WAY_SHARED=1,                  ///< Modern, through Windows' mixer. Other programs can be heard.
    WAY_ALONE=2                    ///< Modern, without the mixer. The game has the loudspeakers for itself.
};
/** The way that the player wants. */
SoundWay soundWay();
/** Changes it at once, and keeps that. */
void setSoundWay(SoundWay way);
/** Whether the loudspeakers have refused #WAY_ALONE, so that #WAY_SHARED is used in its place. */
bool aloneRefused();
/** Writes to the log what the thread has to say. Once a frame. */
void watchSpeakers();
/** Ends the thread that mixes. At the end of the program, after the game has freed its sounds. */
void closeSpeakers();
}
