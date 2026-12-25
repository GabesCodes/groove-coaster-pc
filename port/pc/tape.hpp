/**
 * @file
 * Records what the game draws in a frame, and draws it again: larger, or a part of a frame later.
 *
 * The game draws its 60 pictures a second as always, on the device that it gets from recordOn(). That device passes
 * everything on and notes each draw call with all that it depends on. play() repeats the notes on another target.
 *
 * For a moment between two frames, play() moves the scene of a song on. Camera and player are where the song itself puts
 * them at that time, because both only depend on it. Everything else keeps its place in the world, unless it was found in
 * the frame before without a doubt and moves steadily. What is flat never moves on: menus, texts, and the song's display.
 * The game takes no part in that and knows nothing of it: not its clock, its judge, or its random numbers.
 */
#pragma once
#include "../flow/flow.hpp"
namespace pc {
/**
 * Puts the recorder in front of a device.
 * @param real  The device. The recorder takes over its reference.
 * @return The recorder, for everybody who draws.
 */
IDirect3DDevice9* recordOn(IDirect3DDevice9* real);
/** The device behind the recorder. NULL without one. */
IDirect3DDevice9* realDevice();
/** Notes the draw calls from now on, or not. Switching it off forgets the notes. */
void record(bool on);
/** The frame is complete: its notes can be played, and the next one begins. */
void endTape();
/** Forgets everything that belongs to the device, before it is reset or freed. */
void dropTape();
/** Whether there is a frame to play. */
bool hasTape();
/**
 * Draws the last frame again. Between `BeginScene()` and `EndScene()` of the real device, whose state it leaves changed.
 * @param to     Target, in the place of the screen. At least `scale` times as large, plus `scale` pixels on each side.
 * @param depth  Its depth buffer, with a stencil.
 * @param scale  Pixels for each pixel of the game, in both directions.
 * @param part   How far to go on from this frame to the next, 0 not at all to 1.
 * @return False when a call has failed.
 */
bool play(IDirect3DSurface9* to,IDirect3DSurface9* depth,int scale,float part);
/** What the last endTape() found, for tests. */
struct TapeReport {
    int calls,                     ///< Draw calls.
        things,                    ///< Things in their scenes.
        moving;                    ///< Those of them that go on moving in play().
    double usual,                  ///< Milliseconds that it takes to find them, on average.
        longest;                   ///< The longest time.
};
/** The report of the last frame. */
TapeReport tapeReport();
}
