/**
 * @file
 * The newer way of Windows to show a picture (DXGI, "flip model"), with less delay.
 *
 * Off at first. Then the window gets its pictures as copies, which Windows' compositor puts on the desktop with the
 * next picture of the monitor. In the newer way the finished picture itself goes to the monitor, without that detour.
 *
 * The game goes on drawing with Direct3D 9. The finished picture lies on the graphics card in a place that both can
 * use, and flipShow() puts it together with the sides of the window (`sides.hpp`) and shows it, in a window of its own
 * inside the game's one. When anything fails, that window goes away and pictures are shown the usual way.
 */
#pragma once
#include "../flow/flow.hpp"
namespace pc {
/** Whether the player wants it. It begins with the next start of the program, because the device differs. */
bool flipWanted();
/** Whether pictures really go this way. */
bool flipRuns();
/** Whether the device can make textures that another program can open. That stays so when showing pictures this way has failed. */
bool deviceShares();
/** Whether the monitor may wait for the picture (G-Sync, FreeSync), if the player wants that and Windows allows it. */
bool flipWaits();
/**
 * Makes the game's device in the way that sharing needs (Direct3D 9Ex).
 * @param window   The game's window.
 * @param present  How the device shall be made.
 * @return The device, or NULL when it is not wanted or not possible.
 */
IDirect3DDevice9* makeFlipDevice(HWND window,const D3DPRESENT_PARAMETERS& present);
/**
 * That device has no memory that Windows manages. What the game wants there goes to the graphics card, and can still be
 * written to. Changes nothing with the usual device.
 * @param[in,out] pool   Where something shall be.
 * @param[in,out] usage  How it is used.
 * @param texture        It is a texture. Those need a mark that they can be written to.
 */
void flipMemory(D3DPOOL& pool,DWORD& usage,bool texture);
/**
 * Shows a picture.
 * @param picture  The picture. Of the device of makeFlipDevice(), not the recorder.
 * @param from     The part of it that is shown.
 * @param to       Its place in the window. The rest shows the sides, or black.
 * @return False when it has to be shown the usual way.
 */
bool flipShow(IDirect3DSurface9* picture,const RECT& from,const RECT& to);
/**
 * Says for which picture of the monitor the next flipShow() is, for smooth motion.
 * @param at     When the monitor takes that one, in ticks of the clock.
 * @param apart  Ticks from one to the next.
 */
void flipAim(long long at,double apart);
/** When the monitor took one of the last pictures, in ticks of the clock. 0 if unknown. */
long long flipSeen();
/**
 * For tests: goes through pictures with a graphics card that needs as long as the test wants, and writes to the log whether an
 * unfinished one was ever taken, how long the game was held up, and whether work piled up.
 */
void testFlip();
/** Frees what depends on the window's size. */
void dropFlip();
/** Writes to the log how pictures went, and frees everything. Before the device and the window are gone. */
void closeFlip();
}
