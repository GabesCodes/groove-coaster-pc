/**
 * @file
 * Missions: three for each day, and long ones over all that is on the card. They earn trophies.
 *
 * The arcade's server gave trophies for missions of its own, and the game has rewards for them: titles, avatars, items
 * and coins (`data/trophy_reword.cfg`), with a screen that hands them out at the start of a game. Here one trophy comes
 * from each chart that was cleared (`countTrophies()` in `saves.cpp`), and those of the missions are added.
 *
 * The missions of the day and the trophies they have earned are kept in `pc.ini`. The long ones are worked out from the
 * card each time. Results are counted when the result screen closes, so a song knows nothing of this.
 */
#pragma once
#include <string>
#include <vector>
struct PlayResult;
namespace pc {
/** Whether there are missions: for a player with a card, outside of a song. */
bool hasMissions();
/** Opens the page. Nothing happens without missions. */
void openMissions();
/**
 * Counts a finished song for the missions of the day. For `result.cpp`, right before the card gets the result.
 * @param result  The result.
 */
void missionResult(const PlayResult& result);
/** The day by the clock of this computer, such as 20261231. */
int missionDay();
/**
 * Adds a trophy to those of the missions, with a message in the menus.
 * @param heading  What has happened.
 * @param text     More about it.
 */
void earnTrophy(const wchar_t* heading,const std::wstring& text);
/** Watches the card: gives a player who was just read his trophies, and finds long missions that are done. Once a frame. */
void watchMissions();
/** A mission of the day, for the sides of the window. */
struct MissionLine {
    std::wstring text;             ///< What it wants.
    int have,                      ///< How much there is.
        amount;                    ///< How much is wanted.
    /** The same line. */
    bool operator==(const MissionLine&)const=default;
};
/** The missions of the day. Empty for a guest, and before they were chosen. Chooses none itself. */
std::vector<MissionLine> missionLines();
/**
 * Shows a message of another kind at the same place. Left out when others wait already.
 * @param heading  What it is about.
 * @param text     More about it.
 */
void tellPlayer(const std::wstring& heading,const std::wstring& text);
/** Draws the message about a mission that is done, in the menus after a song. After the game's own drawing. */
void showMissionNotice();
}
