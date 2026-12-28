/**
 * @file
 * Practice: a part of a song again and again. Off unless the player chooses it, from the pause menu or from the menu of the song list.
 *
 * The page of `skim.cpp` lies over the running song and shows the moment to which the player skims. He sets where his part begins and
 * ends. Then rounds follow each other without a stop: the game plays a few beats by itself, as in its tutorial, the player takes over
 * where his part begins, and behind its end the song goes back (`jump.hpp`). A strip at the lower edge tells how it goes.
 *
 * Judging is the arcade's. Nothing of it counts: a song that was practiced never gets to its result, and what it has changed on the
 * card is taken back as when a song is left, see `song.hpp`. A song that is played afterwards is loaded again from its beginning.
 */
#pragma once
namespace pc {
/** A part of a song, in milliseconds. Notes at #to are no part of it. */
struct Part {
    float from=0,                  ///< Where the player begins.
        to=0;                      ///< Where he ends.
};
/** Whether the running song is practiced, so that nothing of it counts. Also while a song that was chosen for that is loading. */
bool practiceOn();
/** Whether the running song can be practiced: not in a match, a course or the tutorial. */
bool canPractice();
/** Opens the page. From now on the running song is practiced. */
void openPractice();
/** Whether the song list is there, so that a song can be chosen for practice. */
bool canChoosePractice();
/** Asks for a song and a difficulty, which are then practiced. */
void choosePractice();
/** Once a frame, after the game's tasks and its buttons: takes over, goes back, counts. */
void watchPractice();
/** Draws the strip and the short fade between two rounds. After the game's own drawing. */
void showPracticeStrip();

// ---- For the page
/** The part. */
Part& practicePart();
/** How many beats the game plays before the part. */
int leadBeats();
/** Another number of beats. */
void changeLead(int by);
/** Begins with the first round. When the game goes on, see closePanel(). */
void beginRounds();
/** Begins the present round again. For `song.cpp`. */
void repeatRound();
/** The song is played from its beginning, and counts. When the game goes on. */
void playForReal();
/** The page itself, in `skim.cpp`. */
void openSkim();

// ---- For the game's screens
/** Whether a song was chosen for practice and the song list shall close for it. */
bool practiceBegins();
/** Sets that song, in the place of the one from the list. False when there is none. */
bool nextPracticeSong();
}
