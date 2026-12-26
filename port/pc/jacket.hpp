/**
 * @file
 * Where the wide menus take a song's jacket from. The one place to give them a better picture.
 *
 * The game has the jacket on a sheet of 512 x 256 pixels, together with title and artist: 196 x 196 pixels from (1, 1) on,
 * `PART_JACKET` in `selectmusic.h`. The wide menus show it about 400 units high, which are 441 pixels of a window with 1440
 * rows. Another picture of any size can take its place in jacketFor(). Everything else stays as it is, and without one
 * the game's own is shown.
 */
#pragma once
#include "../flow/flow.hpp"
#include <string>
namespace pc {
/** A picture and the part of it that is the jacket. */
struct Jacket {
    IDirect3DBaseTexture9* picture=nullptr; ///< The picture. Not owned.
    float left=0,                  ///< Left edge of the part, 0 to 1. Half a pixel inside, so that no neighbor is mixed in.
        top=0,                     ///< Its upper edge.
        right=1,                   ///< Its right edge.
        bottom=1;                  ///< Its lower edge.
};
/**
 * The jacket for a song.
 * @param sheet  The sheet that the game draws at this moment.
 * @param song   Id of the song, see jacketFile(). -1 when unknown.
 */
Jacket jacketFor(IDirect3DBaseTexture9* sheet,int song);
/**
 * The game's file with the sheet of a song, found as in `CSelectMusicInformation::Load()`: the English one if there is one.
 * @param song  Id of the song.
 * @return Its name in the game's data, such as `data/stage/2d/bless_menu.dds`. Empty for an unknown song.
 */
std::string jacketFile(int song);
/**
 * Draws a jacket.
 * @param jacket  What to draw.
 * @param x       Its middle, in pixels of the target.
 * @param y       The same downwards.
 * @param size    Width and height in pixels.
 * @param alpha   0 invisible to 1 solid.
 */
void drawJacket(const Jacket& jacket,float x,float y,float size,float alpha);
}
