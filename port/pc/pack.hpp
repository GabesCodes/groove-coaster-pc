/**
 * @file
 * The Switch songs: an optional folder with songs, avatars and navigators of the Switch game, in the formats of this one.
 *
 * The player brings the folder and chooses it in `Play.exe`, which names it in the environment variable `GC_SWITCH_DIR`.
 * Without it nothing here has an effect. What is in it: `docs/guide/port.md`, "The Switch songs".
 *
 * - **The game's files always win.** A file of the folder is only used when the 4.71 data and the update do not have it.
 * - **Rows are added** to the lists of songs, avatars, navigators and voices in memory. Their ids begin at #kPackFirst,
 *   far behind those of the game, so none is replaced.
 * - **The card stays the game's.** What belongs to the folder is kept in `switch.sav` beside `arcade.sav`, so that the
 *   card also works without the folder, and in the arcade program.
 */
#pragma once
#include "../library.hpp"
#include <filesystem>
#include <vector>

struct RecordRow;
struct OwnedRow;
struct CardExtra;
namespace pc {
/** First id of things from the folder. The game's own songs end at 999, its avatars and navigators earlier. */
constexpr int kPackFirst=1000;
/**
 * Finds a file of the folder. The caller has looked in the game's own folders before.
 * @param name  Path below `data/`.
 * @return The file, or an empty one. Never one of the lists, which addPackRows() reads.
 */
library::File findPacked(const std::filesystem::path& name);
/**
 * Adds the folder's rows to a list that was just read. Does nothing for other files, and when a row does not fit.
 * @param name          The original's name, `data/...`.
 * @param[in,out] data  The file.
 */
void addPackRows(const char* name,std::vector<char>& data);
/** The records of a card, as CNesysCommTask::records has them: by kind, song and difficulty. */
using CardRecords=std::vector<std::vector<std::vector<RecordRow>>>;
/** What belongs into `arcade.sav`. Valid until the next call of takePackOut(). */
struct CardPart {
    const CardRecords& records;    ///< The records, as long as without the folder.
    const std::vector<std::vector<OwnedRow>>& owned; ///< The things that the player owns, by kind.
    const CardExtra& extra;        ///< Small values, such as the place in the song list.
    bool good;                     ///< False when `switch.sav` could not be written.
};
/**
 * Splits a card that is about to be written: what belongs to the folder goes into `switch.sav`.
 * @param card     The card's file, `arcade.sav`.
 * @param records  The records that the game holds.
 * @param owned    The things that the player owns, by kind.
 * @param extra    Small values of the card.
 * @return The rest. Without the folder that is the same as what was given.
 */
CardPart takePackOut(const std::filesystem::path& card,const CardRecords& records,const std::vector<std::vector<OwnedRow>>& owned,
                     const CardExtra& extra);
/**
 * Puts what `switch.sav` has into a card that was just read, and gives the player the folder's avatars and navigators.
 *
 * What the player chose without the folder in the meantime stays chosen.
 * @param card             The card's file, `arcade.sav`.
 * @param[in,out] records  The card's records, with a place for every song.
 * @param[in,out] owned    The things that the player owns, by kind.
 * @param[in,out] extra    Small values of the card.
 */
void putPackIn(const std::filesystem::path& card,CardRecords& records,std::vector<std::vector<OwnedRow>>& owned,CardExtra& extra);
/**
 * The folder. Empty when there is none, or when it cannot be used. It may have covers in full size, which `hd.cpp` shows:
 * the sheets of this game only have room for smaller ones than the Switch game has.
 */
const std::filesystem::path& packFolder();
/** Sets `switch.sav` aside as `switch.sav.old`, because a new card begins. Does nothing without the folder. */
void beginPackCard(const std::filesystem::path& card);
}
