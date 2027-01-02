/**
 * @file
 * The faces of navigators that the game does not know, see `pack.hpp`. A header of its own, because the game's menus
 * include it.
 */
#pragma once
namespace pc {
/**
 * The place of a navigator's moving face, for navigators of the folder.
 * @param navigator  Navigator id.
 * @param[out] x     Left edge in pixels. Not touched for others.
 * @param[out] y     Upper edge.
 * @return Whether it is one of the folder's.
 */
bool packedFace(int navigator,float* x,float* y);
}
