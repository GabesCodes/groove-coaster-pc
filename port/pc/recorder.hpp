/**
 * @file
 * Records what the player does in a song, see `plays.hpp`, and what a player may do with these files.
 *
 * It only looks: at the switches just before the game files them for its judge, and at judge and score after each frame. Off at first.
 */
#pragma once
#include "plays.hpp"
#include <filesystem>
namespace pc {
/**
 * For tests: a recorded play presses the switches, in the same frames of the song. `test.input` is its file.
 * @param[out] bits  The switches, as for `flow::pressForTest()`.
 * @return False without such a file, or outside of a song.
 */
bool testInput(unsigned& bits);
/** Whether songs are recorded: the player wants it, or Link Play is on, which needs it. */
bool recordsPlays();
/**
 * Once a frame, after the game's tasks and just before the switches are filed. Nothing happens outside of a song, or when nobody
 * wants a recording.
 */
void recordFrame();
/** The program ends. For tests, `link.keep`: a play that is not over is kept too, here and when a song is left. */
void endPlays();
/**
 * The own play for the friends of a match: the same with marks that say up to which frame everything is known. It stays after the end
 * of the song, until the next one begins.
 * @param[out] number  Changes with every song.
 * @param[out] ready   So many of its bytes can be sent. It grows ten times a second.
 * @return NULL when there is none.
 */
const PlayWriter* livePlay(int& number,size_t& ready);
/** Folder of the recorded plays, `plays` in that of the profile. */
std::filesystem::path playFolder();
/** Names that folder's place. At the start. */
void keepPlays(const wchar_t* profile);
/** A recorded play. */
struct KeptPlay {
    std::filesystem::path file;    ///< The file.
    PlayHead head;                 ///< What was played.
    PlayEnd end;                   ///< How it went.
};
/** The recorded plays, the newest first. Files that make no sense are left out. */
std::vector<KeptPlay> keptPlays();
/** Reads a play. False when it is none. A file that was cut off is read as far as it goes. */
bool readPlay(const std::filesystem::path& file,PlayReader& out);
/** A sum of the notes of the running song. */
unsigned chartSum();
/** A sum of everything that judge and score of the running song know. */
unsigned judgeSum();
/** For tests, `link.trace`: writes the state of judge and score after this frame, and what was held. */
void traceFrame(unsigned held);
/** The points of the running song, as its display shows them. */
unsigned pointsNow();
/**
 * For tests: the switches of a play that `test_practice.py` has written, a number for each frame of the song. `test.input` is its file.
 * @param[in,out] bits  The switches, as for `flow::pressForTest()`. They stay as they are without such a file, or outside of a song.
 * @return Whether they have changed.
 */
bool testInput(unsigned& bits);
}
