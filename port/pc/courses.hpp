/**
 * @file
 * Courses: several songs one after the other, with one total and a best result.
 *
 * There are courses for each day, ready-made ones for each level, and those that the player puts together. A course runs
 * inside Free Play. Each of its songs has the game's own screen for item, skin and sounds, the song as always, and its
 * result, which counts on the card like any other. Only the song list between them is left out, and the difficulty is
 * the one of the course. A song knows nothing of this.
 *
 * A match of Link Play (`room.hpp`) uses the same places of the game's screens, so the functions for these screens ask it too.
 *
 * The courses for days and levels follow from the date and the game's list of songs, so everybody gets the same ones.
 * The player's own and all best results are kept in `pc.ini`.
 */
#pragma once
#include <string>
#include <vector>
struct PlayResult;
namespace pc {
/** A running course, for the sides of the window. */
struct CourseView {
    /** One of its songs. */
    struct Song {
        std::wstring title,        ///< Its title.
            chart;                 ///< Its chart, such as "Hard 9".
        unsigned score;            ///< Its points, when it is finished.
        /** The same line. */
        bool operator==(const Song&)const=default;
    };
    std::wstring name;             ///< Its name. Empty without a course.
    std::vector<Song> songs;       ///< Its songs in order.
    int finished=0;                ///< How many are finished.
    unsigned total=0,              ///< Points so far.
        best=0;                    ///< The highest total before, 0 for none.
    /** The same view. */
    bool operator==(const CourseView&)const=default;
};
/** The course that runs. */
CourseView courseView();
/** Whether there are courses: for a player with a card, outside of a song and of a running course. */
bool hasCourses();
/** Opens the page. Nothing happens without courses. */
void openCourses();
/** Forgets all best results, for another card. The player's own courses stay. */
void forgetCourseResults();
/** Forgets a course that runs. When a new game begins. */
void dropCourse();
/** Opens the result of a course that is over, as soon as the song list takes orders. Once a frame. */
void watchCourses();
/** Draws which song of the course comes next, on the screen before it. After the game's own drawing. */
void showCourseStrip();

// ---- For the game's screens
/** The song list takes orders. From `listReady()`. */
void courseListReady();
/** Whether a course has been chosen and the song list shall close for it. For `selectmusic.cpp`. */
bool courseBegins();
/**
 * Sets the next song of the course. For `credit.cpp`, in the place of the song list.
 * @return False without a course, or when it is over. Then the song list is due.
 */
bool nextCourseSong();
/** Whether songs of a course are being played. */
bool courseRuns();
/** Difficulty of the course's present song, 0 to 3. */
int courseDifficulty();
/**
 * Number of the present song and of all songs of the course, for the screens that show them.
 * @param[out] song  The number, from 1.
 * @param[out] all   How many there are.
 * @return False without a course. Then nothing changes.
 */
bool courseCount(int* song,int* all);
/**
 * Counts a finished song. For `result.cpp`.
 * @param result  Its result.
 */
void courseResult(const PlayResult& result);

// ---- Stopping
/** Whether the player can stop the course now. */
bool canStopCourse();
/** Stops the course. The song list follows, after the result if there is one. Finished songs are on the card. */
void stopCourse();
/** The player leaves a song of the course: stops it, or begins it again with its first song. For `song.cpp`. */
void leaveCourse(bool again);
/** Whether the player has stopped the course and the song list has not come yet. */
bool courseStopped();
/**
 * The screen before the song closes. For `difficulty.cpp`.
 * @return True when no song follows, because the course was stopped. Then no item may be used up.
 */
bool courseSkipsSong();
}
