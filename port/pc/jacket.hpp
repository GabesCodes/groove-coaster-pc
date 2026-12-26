/**
 * @file
 * Where the wide menus take a song's jacket from. The one place to give them a better picture.
 *
 * The game has the jacket on a sheet of 512 x 256 pixels, together with title and artist: 196 x 196 pixels from (1, 1) on,
 * `PART_JACKET` in `selectmusic.h`. The wide menus show it about 400 units high, which are 441 pixels of a window with 1440
 * rows. jacketFor() takes the better picture of an HD pack, if there is one. Everything else stays as it is.
 */
#pragma once
#include "../flow/flow.hpp"
namespace pc {
/** A picture and the part of it that is the jacket. */
struct Jacket {
    IDirect3DBaseTexture9* picture=nullptr; ///< The picture. Not owned.
    float left=0,                  ///< Left edge of the part, 0 to 1. Half a pixel inside, so that no neighbor is mixed in.
        top=0,                     ///< Its upper edge.
        right=1,                   ///< Its right edge.
        bottom=1;                  ///< Its lower edge.
    bool better=false;             ///< It is one of `hd.hpp`, with smaller levels.
};
/**
 * The jacket for a song.
 * @param sheet  The sheet that the game draws at this moment.
 * @param size   Width and height at which it is seen, in pixels of the window.
 */
Jacket jacketFor(IDirect3DBaseTexture9* sheet,float size);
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
