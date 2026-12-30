/** @file
 * Number of this build and where newer ones are. `package.py` reads the number, so that the name of a package, the
 * tag of its release and the programs always agree. */
#pragma once
/** The number of this build. Raise it by one for every package that is given to players. Its release has the tag
 * `pc-<number>`. */
constexpr int BuildNumber=30;
/** Owner and name of the repository on GitHub that has the releases. */
constexpr wchar_t UpdateRepository[]=L"GabesCodes/groove-coaster-pc";
/** Number of the application at https://discord.com/developers/applications under whose name Discord shows the status. It is no secret. Empty:
 * this build has none, and `discord.app` in `pc.ini` can name one. */
constexpr char DiscordApplication[]="1587162207022751848";
