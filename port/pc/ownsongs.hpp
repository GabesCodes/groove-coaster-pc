/**
 * @file
 * Custom songs: files that players have made, in the folder `CustomSongs` beside the program. Without such files nothing here has an effect.
 *
 * - **A song is one file**, `<name>.gcsong`, see `port/custom/package.hpp`. It is checked before it gets into the list. What fails is left out by
 *   itself, and the log says why.
 * - **The game does not know that they are custom.** They get rows at the end of its list of songs, in memory. Their charts, music and pictures are
 *   made under names that begin with #kOwnMark when the game asks for these files. No file of the game begins like that.
 * - **Their numbers mean nothing.** They are given out at every start, behind the last song of the game. What has to last goes by the song's own id.
 * - **The card stays the game's.** Their scores are in `custom.sav` beside `arcade.sav`, and they do not count for anything else.
 */
#pragma once
#include "ownlist.hpp"
#include <filesystem>
#include <string>
#include <vector>
struct CardExtra;
struct CoinRow;
struct RecordRow;
namespace pc {
constexpr const char* kOwnMark="gcs_"; ///< How the names of their files begin.
/** Whether a file belongs to a custom song. `name` is the original's name, `data/...`. From any thread. */
bool ownFile(const char* name);
/** Makes such a file. False when it is none, or when it cannot be read any more. From any thread. */
bool readOwnFile(const char* name,std::vector<char>& out);
/** Adds the rows of the custom songs to the list of songs that was just read. Does nothing for other files. */
void addOwnSongs(const char* name,std::vector<char>& data);
/** The records of a card, as CNesysCommTask::records has them: by kind, song and difficulty. */
using Records=std::vector<std::vector<std::vector<RecordRow>>>;
/** What belongs into `arcade.sav`. Valid until the next call of takeOwnOut(). */
struct OwnCard {
    const Records& records;            ///< The records without custom songs.
    const CardExtra& extra;            ///< Small values, such as the place in the song list.
    const CoinRow& coins;              ///< The coins.
    bool good;                         ///< False when `custom.sav` could not be written.
};
/** Splits a card that is about to be written: the scores of custom songs go into `custom.sav`. Without custom songs the rest is what was given. */
OwnCard takeOwnOut(const std::filesystem::path& card,const Records& records,const CardExtra& extra,const CoinRow& coins);
/** Puts the scores of `custom.sav` into a card that was just read. */
void putOwnIn(const std::filesystem::path& card,Records& records);
/**
 * Sees to it that playing a custom song adds nothing to coins, streaks and the notes that were ever hit, and that its stage may have more models than those of the
 * arcade. Once a frame, after the game's tasks.
 */
void watchOwnSong();
/** Paints the cover of the custom song `n`, counted from 0. Nothing when there are fewer. `bgra` has four bytes for a pixel. */
void paintOwnCover(size_t n,unsigned char* bgra,int width,int height);
/** Sets `custom.sav` aside as `custom.sav.old`, because a new card begins. */
void beginOwnCard(const std::filesystem::path& card);
}
