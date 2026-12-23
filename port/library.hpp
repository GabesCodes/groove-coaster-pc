/**
 * @file
 * Where the game data is on the disk, and whether a file is the expected one.
 *
 * Two folders make up the game: the 4.71 data, named by the environment variable `GC471_GAME_DIR`, and the update from
 * 4.71 to 4.74, named by `GC474_DIFF_DIR`. The second one is optional. `index474.inc` lists the files of the songs of
 * 4.74, says which of the two folders has each, and gives its SHA-1.
 */
#pragma once
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <vector>

/** The game's files on the disk. Used by `port/flow/files.cpp` and by the tests that read charts. */
namespace library {
/** Contents of a file, owned. */
using Bytes=std::vector<std::uint8_t>;
/** Contents of a file or a part of one, owned by somebody else. */
using Block=std::span<const std::uint8_t>;
/** A file on the disk. */
struct File {
    std::filesystem::path path;    ///< Where it is. Empty when there is no such file.
    std::string_view sha1;         ///< The SHA-1 it must have, 40 hexadecimal digits. Empty when any content will do.
    /** Whether there is such a file. */
    explicit operator bool()const{return !path.empty();}
};
/** The folder `data` of the 4.71 game: the one in `GC471_GAME_DIR`, without that the one in the current folder. */
std::filesystem::path dataPath();
/** The folder with the update to 4.74, or an empty path without one. */
const std::filesystem::path& updatePath();
/**
 * Finds a file in the 4.71 data. Its contents are not checked.
 * @param name  Path below `data/`.
 * @return The file, or an empty one.
 */
File findInstalled(const std::filesystem::path& name);
/**
 * Finds a file in the list of the 4.74 songs.
 * @param name  Path below `data/`. Upper and lower case are the same.
 * @return The file with its SHA-1. Empty when there is no update folder, or when the file is not listed or not there.
 */
File findListed(const std::filesystem::path& name);
/**
 * Reads a whole file. Throws `std::runtime_error` when it is missing, empty, too large, or not the expected one.
 * @param file   What one of the two functions above returned.
 * @param limit  Largest size allowed, in bytes.
 * @return The contents.
 */
Bytes read(const File& file,size_t limit);
}
