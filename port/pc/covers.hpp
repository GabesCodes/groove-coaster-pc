/**
 * @file
 * The covers of songs, for the status on Discord. Off until the player switches it on (`discord.covers`), because title and artist go to
 * MusicBrainz then.
 *
 * MusicBrainz says on which releases a song is, and the Cover Art Archive has a fixed address for the front of each release group. Only
 * that address goes to Discord, which loads the picture itself. The game never loads one. A wrong cover is worse than none, so title and
 * artist must both be the same.
 *
 * - One thread does everything with the network. The game leaves the song that it wants, and asks now and then what is known.
 * - What was found, and what was not, stays in `covers.tsv` in the profile: song, address or `none`, and the day.
 */
#pragma once
#include <string>
#include <vector>
namespace pc {
/** Says where `covers.tsv` is: in this folder, the profile. Reads nothing. */
void keepCovers(const wchar_t* profile);
/** Whether covers are wanted: this switch and the one for the status are both on. */
bool coversOn();
/**
 * Has the cover of a song looked up, unless it is known. Returns at once. A song that was still waiting is dropped.
 * @param song  Song id. -1 when none is wanted any more: what is going on is stopped.
 */
void wantCover(int song);
/**
 * What is known about the cover of a song.
 * @param song  Song id.
 * @return Its https address, or an empty text.
 */
std::string coverOf(int song);
/** Stops what is going on and ends the thread, at the end of the program. */
void closeCovers();
/**
 * What MusicBrainz is asked about a song.
 * @param title   Its title.
 * @param artist  Its artist, as the game writes it.
 * @return The question in Lucene's language. Empty when there is not enough to ask.
 */
std::wstring coverQuestion(const std::wstring& title,const std::wstring& artist);
/**
 * Chooses the releases on which a song is for certain.
 * @param title   Its title.
 * @param artist  Its artist, as the game writes it.
 * @param answer  What MusicBrainz has sent. Throws BadJson when it is not JSON.
 * @return Ids of release groups, the best first: a single, then an album, then a compilation.
 */
std::vector<std::string> coverChoices(const std::wstring& title,const std::wstring& artist,const std::string& answer);
}
