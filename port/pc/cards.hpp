/**
 * @file
 * Additions of the PC edition to the game's menu movies.
 */
#pragma once
#include "../anim_movie.hpp"
namespace pc {
/**
 * Changes a movie right after it was read, before anybody plays it. May run on any thread.
 *
 * It adds the card for Free Play to the screen "kind of game", and to the song list the stars of favorites and hints about both sticks. Both are made
 * from the player's own game files while the game runs: this project contains none of the game's pictures. A movie that
 * does not look as expected stays as it is, and the log says so.
 * @param path      Path of the movie's `.rvb` file.
 * @param[in,out] movie  What was read.
 */
void addToMovie(const std::string& path,anim::MovieData& movie);
}
