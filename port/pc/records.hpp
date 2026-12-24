/**
 * @file
 * The records page: what the player has reached on every chart, as the card keeps it.
 *
 * It only reads the card. Three views: numbers by difficulty, progress by level, and a list of charts.
 */
#pragma once
#include <string>
namespace pc {
/** What the card says about a chart. */
struct Chart {
    int song,                      ///< Song id.
        difficulty,                ///< 0 to 3.
        level,                     ///< 1 to 15, as the song list shows it.
        rank;                      ///< 0 to 7 for S++, S+, S, A, B, C, D, E. 8 without a play.
    unsigned plays,                ///< Times played.
        clears,                    ///< Times cleared.
        noMisses,                  ///< Times with NO MISS.
        fullChains,                ///< Times with FULL CHAIN.
        perfects,                  ///< Times with PERFECT.
        score,                     ///< Best score.
        chain,                     ///< Longest chain.
        adlibs;                    ///< Most AD-LIBs.
    int when;                      ///< When the best score was set, in seconds since 1970. 0 for unknown.
};
/** Whether there is a chart to play: its files are there, and it is no entry for a random song. */
bool chartThere(int song,int difficulty);
/** Reads a chart of the present player. There must be such a song. */
Chart readChart(int song,int difficulty);
/** A number with a comma after every third digit. */
std::wstring number(unsigned long long n);
/** Name of a Chart::rank. */
const wchar_t* rankName(int rank);
/** Name of a difficulty, 0 to 3. */
const wchar_t* difficultyName(int difficulty);
/** Whether there are records to show: a player with a card, outside of a song. */
bool hasRecords();
/** Opens the page. Nothing happens without records. */
void openRecords();
}
