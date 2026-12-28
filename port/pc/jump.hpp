/**
 * @file
 * Moves the running song to another place, for practice (`practice.hpp`). A song that is not practiced never comes here.
 *
 * Camera, track, scenery and notes only depend on the song's time, so the game draws any moment at once. What remembers
 * something is set to what it would be there: the judge, the score, the history of the switches, the avatar's trail, the
 * sprites and sparks, and the music. Then the game goes on with its own code. Nothing is loaded.
 *
 * Times are milliseconds of the song, as in a note. Frames are those of the song, 60 a second.
 */
#pragma once
#include <vector>
namespace pc {
/** How often each grade was given in a part of a song, and how many notes it has. */
struct PartResult {
    int hits[4]{},                 ///< MISS, GOOD, COOL and GREAT.
        notes=0;                   ///< All notes, without AD-LIBs that were not hit. Each hit of a spin counts.
};
/** The time that a frame of the song shows. */
float timeOf(int frame);
/** The first frame that shows this time or a later one. */
int frameOf(float time);
/** The last frame that practice may reach. The game makes a result shortly behind it. */
int lastFrame();
/**
 * Shows a frame of the song, as if everything before it had been hit. Chain, points and gauge are those of the beginning.
 *
 * The game has drawn this frame then, but for the picture itself: the next `flow::drawTasks()` shows it.
 * @param frame   Which one, from 1 to lastFrame().
 * @param sparks  With the chart's sparks, as they would have drifted until then. Not while the player skims.
 */
void showSongAt(int frame,bool sparks);
/** The song goes on by a frame, with the game's own step. */
void stepSong();
/** Has the next `flow::drawTasks()` draw the frame of the song that it has drawn before. */
void drawSongAgain();
/**
 * The game plays by itself, as in its tutorial, or not any more.
 * @param on  Which of the two.
 */
void playsItself(bool on);
/**
 * The player's part begins here: the game does not play any more, and points, chain and gauge begin with the first note from there on.
 * @param from  Where that part begins, which can be a little later than now.
 */
void beginPart(float from);
/**
 * Hits the notes before the player's part that he has not hit himself, at their time. Once a frame until none is left.
 * @param from  Where his part begins.
 */
void hitBefore(float from);
/** When the first note from a time on can be hit. That time itself without one. */
float firstPress(float from);
/**
 * When the last note of a part is over at the latest, so that its grade is known.
 * @param from  Where the part begins.
 * @param to    Where it ends. A note at that time is no part of it.
 */
float overAt(float from,float to);
/** What became of the notes of a part, see overAt(). */
PartResult resultOf(float from,float to);
/** For tests: a sum over all that the judge knows about the notes of a part. */
unsigned sumOf(float from,float to);
/** The beats of the song in order, from its beginning to its end. In fast songs every second one. */
std::vector<float> beatsOfSong();
/**
 * How full of notes the song is.
 * @param pieces  Into how many pieces of the same length it is divided.
 * @return A number for each piece, 0 for nothing to do to 1 for the fullest one.
 */
std::vector<float> fullness(int pieces);
/** Starts the music where the song is. */
void startMusic();
/** Stops it. The place stays. */
void haltMusic();
/** How loud the music is, 0 silent to 1 as always. startMusic() sets it to 1. */
void fadeMusic(float to);
/** The item in play counts anew when it is used up: ten misses with BREAK would end the song. */
void renewItem();
}
