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
/** Watches the card: gives a player who was just read his trophies, and finds long missions that are done. Once a frame. */
void watchMissions();
/** Draws the message about a mission that is done, in the menus after a song. After the game's own drawing. */
void showMissionNotice();
}
