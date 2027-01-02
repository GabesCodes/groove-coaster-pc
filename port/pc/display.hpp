/**
 * @file
 * Shows the game sharper, and with more pictures than its 60 a second.
 *
 * Both are off at first. Then the game's picture goes to the window as in the arcade program, 720x1280 pixels, 60 times
 * a second. Otherwise each frame is noted (`tape.hpp`) and drawn again at two or three times the size. For smooth motion
 * that happens once for each picture of the monitor, moved on to the moment at which it will be seen. The game still
 * runs 60 frames a second: buttons, judge, chart and music are not concerned.
 *
 * If anything here fails, the log says so and the game's own picture is shown again.
 */
#pragma once
#include "../flow/flow.hpp"
#include <wrl/client.h>
namespace pc {
/**
 * Takes over a new device.
 * @param real  The device.
 * @return The device for everybody who draws.
 */
IDirect3DDevice9* openDisplay(IDirect3DDevice9* real);
/** Frees everything that belongs to the device, before a reset and at the end. */
void dropDisplay();
/**
 * The game has drawn a frame. In the place of `Present()`.
 * @param to  The picture's place in the window.
 * @return False when the game's own picture shall be shown the usual way.
 */
bool displayFrame(const RECT& to);
/** The game has drawn a frame that nobody sees, because its window is minimized. In the place of displayFrame(). */
void skipFrame();
/** The graphics card's driver has crashed or was updated. The device for the faster display is never lost, but it is gone for good then, and the last picture
 * would stay. So the game ends and says why. */
void driverGone();
/** Whether the main loop keeps 60 frames a second and calls fillTime(). Not with `--fast`. */
void keepsTime(bool yes);
/**
 * Shows pictures between two frames of the game, until shortly before the next one. Returns at once when that is off.
 * @param from  When this frame was due, in ticks of the clock.
 * @param due   When the next one is.
 */
void fillTime(long long from,long long due);
/**
 * For tests: plays 100 seconds of game and monitor without either, and writes to the log how the pictures fall.
 * @param hertz  Pictures that the monitor shows in a second.
 */
void testPace(double hertz);
/** For tests with `wide.width`: whether the picture of this frame is saved. The others are not drawn. */
void expectShot(bool yes);
/**
 * Saves the last picture that was shown here.
 * @param file  Path of the `.bmp` file.
 * @return False when the game's own picture is shown.
 */
bool captureDisplay(const char* file);
/** For tests: saves the game's picture as the window shows it without the wide picture, see captureUsual(). */
bool captureShown(const char* file);
/**
 * The last picture that was shown here, as a texture.
 * @param[out] picture  The texture.
 * @param[out] right    Where the picture ends in it, 0 to 1.
 * @param[out] bottom   The same downwards.
 * @return False when the game's own picture is shown.
 */
bool copyDisplay(Microsoft::WRL::ComPtr<IDirect3DTexture9>& picture,float& right,float& bottom);
/** Forgets that something was too slow or did not work, because the player has changed a setting. */
void tryAgain();
/** How many times larger the picture is drawn: 1 as in the arcade, 2 or 3. */
int pictureScale();
/** Whether the monitor's own number of pictures is shown. */
bool smoothMotion();
/** Pictures that the monitor shows in a second, rounded. */
int monitorRate();
/** Writes to the log how many pictures were shown. At the end of the program. */
void displayTotals();
}
