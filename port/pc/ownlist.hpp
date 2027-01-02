/**
 * @file
 * What the game's song list has to know about custom songs, see `ownsongs.hpp`: they are in a folder of their own, and unlock nothing.
 */
#pragma once
namespace pc {
/** Their folder in the song list, in the tabs with folders by genre: behind the eight of the arcade, see FolderOf() in `selectmusic.h`. */
constexpr int kOwnFolder=8;
constexpr const char* kOwnFolderName="data/stage/2d/gcs_folder.dds"; ///< The picture with the name of this folder, 256 x 32. Made by readOwnFile().
/** Whether a song is a custom one. */
bool isOwn(int song);
/** Whether there are any custom songs in the list. */
bool hasOwnSongs();
}
