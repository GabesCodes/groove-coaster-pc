/**
 * @file
 * Draws what is beside the picture of a song: the chart's own background and scenery, seen by the same camera.
 *
 * | Layer | How it goes on |
 * |---|---|
 * | Colors | The colors at the edge go on to the side |
 * | Patterns | The same pattern in the same moment. What would end within sight fades out |
 * | Models | All that the chart shows at this time, also those that the game leaves out because they are not on its screen |
 * | Sparks | The same ones, and copies of them beside, because the game only starts them on its own screen |
 *
 * Track, notes, avatar, hits, effects and display are never drawn here.
 */
#pragma once
#include "tape.hpp"
namespace pc {
/** Where a scene is drawn. */
struct SceneRoom {
    SIZE size;                     ///< Size of the target in pixels.
    RECT place;                    ///< The game's place in it.
    Lens lens;                     ///< The same, for matrices.
};
/**
 * Draws the frame of hasScene() into the target that is set, over its whole size. The game's own place is covered later.
 * Between `BeginScene()` and `EndScene()`. Changes the state of the device.
 * @param room  Where.
 * @param part    How far to go on to the next frame, see play().
 * @param sparks  With the sparks. They fall by chance, so a test leaves them out.
 * @return False when a call has failed.
 */
bool drawScene(const SceneRoom& room,float part,bool sparks=true);
/**
 * Draws a plain rectangle that covers the game's screen, and what is beyond its edges in the colors of the edge.
 * @param cover  The rectangle.
 * @param room   Where.
 */
void drawCover(const Cover& cover,const SceneRoom& room);
/** Writes to the log what was drawn. At the end of the program. */
void sceneTotals();
}
