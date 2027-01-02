/**
 * @file
 * What the PC edition keeps for the player: its own settings, copies of the card, and what is left after a crash.
 *
 * The card `arcade.sav` stays exactly what the arcade program can read. Everything that it has no place for goes into
 * `pc.ini`, a text file beside it.
 *
 * A player can have several cards and chooses one in Play.exe. The setting `card.use` is its number. 0 is the card beside `pc.ini`, as ever.
 * Any other one has a folder of its own, `cards/<number>`, with the same files as the first. What belongs to one card alone is in `card.ini`
 * beside it: how its songs are opened (`keys.hpp`), and for the cards with a number also the missions, the best results of courses and the
 * last place in the song list. settingText() and set() find the right file by the name.
 */
#pragma once
#include <string>
namespace pc {
/**
 * Keeps the log of the last start as `arcade-before.log`, because the new one replaces it. Before the log is opened.
 * @param folder  Folder of the profile.
 */
void keepLog(const wchar_t* folder);
/**
 * Reads `pc.ini`. Without the file every setting has its usual value.
 * @param folder  Folder of the profile.
 */
void openSettings(const wchar_t* folder);
/** Files with settings that could not be read at the start, a line for each, or nothing. They stay as they are, and nothing of this session is kept in them.
 * After cardFolder(). The answer is given once. */
std::wstring settingsTrouble();
/**
 * The folder of the card that is in use. Made if it is not there yet: the game then asks for a name, as for any new card.
 * After openSettings(), and after the command line has set `card.use`.
 */
std::wstring cardFolder();
/**
 * A setting that is a number.
 * @param name   Its name in the file.
 * @param usual  What it is as long as nobody has set it.
 * @return The number. `usual` also when the file has something else there.
 */
int setting(const char* name,int usual);
/**
 * A setting that is a text.
 * @param name   Its name in the file.
 * @param usual  What it is as long as nobody has set it.
 */
std::string settingText(const char* name,const std::string& usual);
/**
 * Changes a setting and writes the file at once, unless nothing has changed.
 * @param name   Its name: letters, digits, dots.
 * @param value  Its value, one line.
 */
void set(const char* name,const std::string& value);
/** The same for a number. */
void set(const char* name,int value);
/**
 * Copies the card into the folder `card-copies`, if it has changed since the last copy, and deletes old copies.
 *
 * The newest ten stay, and the newest one of each of the last 14 days with a copy. A damaged card is set aside as
 * `arcade.sav.damaged` first, and the newest good copy takes its place. Before the game reads the card.
 * @param folder  Folder of the card, see cardFolder().
 * @return Text for the player when a copy was put back, else empty.
 */
std::wstring protectCard(const wchar_t* folder);
/**
 * From here on a crash leaves a folder `crash-<time>` with the log and a picture of the memory (`crash.dmp`), and tells
 * the player where. After `flow::watchCrashes()`, whose lines still go to the log.
 * @param folder  Folder of the profile.
 * @param tell    False without a player, for tests.
 */
void keepCrashes(const wchar_t* folder,bool tell);
}
