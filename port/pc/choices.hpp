/**
 * @file
 * The options menu and the menu behind Escape.
 */
#pragma once
namespace pc {
/** Opens the options. */
void openOptions();
/** Asks for the options from inside a screen of the game. They open with the next frame. For `selectgame.cpp`. */
void askOptions();
/** Whether somebody has asked. True once. */
bool optionsAsked();
/** Opens the menu that Escape has outside of songs. */
void openGameMenu();
/** Sets the volumes that the player has chosen, as a part of the machine's own. After the machine's were read. */
void applyVolumes();
/** Whether the game begins in full screen. */
bool beginsFull();
/** Whether the song list opens the folder of the last song by itself. For `selectmusic.cpp`. */
bool opensLastFolder();
/** Whether the menus have no countdowns: always in Free Play, and elsewhere unless the player wants them. */
bool noTimeLimits();
/** Whether a song pauses when the player goes to another window. */
bool pausesAway();
/** For tests: "Quit the game" only closes the menu. */
void neverQuit();
}
