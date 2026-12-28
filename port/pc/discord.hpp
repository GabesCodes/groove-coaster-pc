/**
 * @file
 * Tells the Discord program on this computer what the player does, so that friends see it there: the menu, or the song with its
 * difficulty and the time since it has begun. Off until the player switches it on (`discord.status`).
 *
 * This talks only to that program, over the named pipe that it has for this, and to nobody on the internet. Only the covers do, which have
 * a switch of their own, see `covers.hpp`. Without Discord, now or in ten years, nothing happens. Neither the player's name nor anything about a room is sent, only how many are in it.
 *
 * - A message is its kind and its length, four bytes each, the lowest first, and then JSON: #SAY_HELLO first, then #SAY_THIS.
 * - Discord counts the seconds itself. It only has to know when the song has begun, and that changes after a pause.
 * - All of that is done by a thread of its own. The game only leaves a note for it, a few times a second, so a song never waits.
 */
#pragma once
namespace pc {
/** How it goes. */
enum DiscordState {
    DISCORD_OFF,                   ///< Not wanted.
    DISCORD_NO_NUMBER,             ///< This build has no application number, see `DiscordApplication` in `version.hpp`.
    DISCORD_AWAY,                  ///< Discord does not run. It is asked again every few seconds.
    DISCORD_ON,                    ///< Friends can see it.
    DISCORD_REFUSED                ///< Discord does not want to. The log has its reason.
};
/** The present state, for the options. */
DiscordState discordState();
/** Looks what the player does. Once a frame, also while a menu is open. */
void watchDiscord();
/** Takes it back and ends the thread, at the end of the program. */
void closeDiscord();
}
