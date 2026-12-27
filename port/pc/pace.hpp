/**
 * @file
 * Finds out when the game does not keep up with 60 frames a second, and why. Writes it to the log.
 */
#pragma once
namespace pc {
/** A frame begins. All of this is only called when the game keeps the time, not with `--fast`. */
void paceBegin();
/**
 * A part of the frame is done.
 * @param part  Its name, for the log. Not copied.
 */
void paceMark(const char* part);
/** A picture with this frame was handed to Windows. Measures how long that is after the switches were read. */
void pacePicture();
/** The work of the frame is done, waiting follows. A frame that took too long is counted, and logged if it was bad. */
void paceEnd();
/** Writes the totals, at the end of the program. */
void paceTotals();
}
