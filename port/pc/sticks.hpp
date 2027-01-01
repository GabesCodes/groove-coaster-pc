/**
 * @file
 * Signs that the player gives with both sticks at once in the song list and on the screen after it. The arcade game gives them no meaning.
 *
 * One stick alone changes the tab. The two sticks of a sign never move in the same frame, so a single one waits a
 * moment for its partner.
 */
#pragma once
namespace pc {
/** What both sticks do. */
enum Sign {
    SIGN_NONE,                     ///< Nothing special.
    SIGN_TOGETHER,                 ///< Left stick to the right and right stick to the left.
    SIGN_APART                     ///< Left stick to the left and right stick to the right.
};
/** Reads the sticks for the song list. Once a frame, before the functions below. */
void readSticks();
/** What both sticks do in this frame. */
Sign sign();
/** For how many frames in a row they have done so. */
int signFrames();
/** The sign has done its work: it means nothing more until the player lets go of a stick. */
void forgetSign();
/**
 * Whether a stick changes the tab in this frame, in the place of `IsAnyDown()`.
 *
 * True after 4 frames with only one stick to the side, and also for a shorter push when the stick is let go. False
 * during a sign and until both sticks are back in the middle.
 * @param button  `EITHER_LEFT` or `EITHER_RIGHT`.
 * @return Whether the list shall move that way.
 */
bool tabStick(int button);
}
