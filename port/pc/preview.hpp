/**
 * @file
 * The previews of the song list, without a halt of the game.
 *
 * The arcade program opens the music of a song while the list waits for it. Here every file is read as a whole and
 * compared with its known hash first, which takes up to 0.6 seconds. So a thread of its own does that, and the game's
 * task for the previews (`CStageBgmTask`) waits in the step before it opens the files. Songs do not use this.
 */
#pragma once
#include <cstdio>
namespace pc {
/** Has the files of the next preview opened, and lets the game wait for them. Once a frame, before the tasks. */
void watchPreview();
/**
 * Hands over a file that was opened. For `OpenStreamFile()`.
 * @param[out] out  The open file. Unchanged when there is none.
 * @param name      The original's name.
 * @return False when it was not opened here. Always on the thread that opens them.
 */
bool takePreview(FILE** out,const char* name);
/** Ends the thread and closes what nobody has taken. At the end of the program. */
void closePreview();
}
