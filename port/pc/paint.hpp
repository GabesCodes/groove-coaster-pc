/**
 * @file
 * Draws the PC edition's own panels: a picture of 720x1280 pixels made with GDI+, over the frozen picture of the game.
 */
#pragma once
#include "../flow/flow.hpp"
#include <memory>
#include <string>
#include <vector>
namespace Gdiplus { class Graphics; }
namespace pc {
/** Colors of the panels, ARGB. */
enum Paint : unsigned {
    PAINT_WHITE=0xffffffff,        ///< Text.
    PAINT_SOFT=0xffeee8ff,         ///< Text that matters less.
    PAINT_FAINT=0xffb7aada,        ///< What cannot be chosen.
    PAINT_PINK=0xffff5fae,         ///< Headings and what is chosen.
    PAINT_YELLOW=0xffffe27a,       ///< Values.
    PAINT_FIELD=0xff120a28         ///< Behind a field for text.
};
/** Where a text is written, in relation to the given place. */
enum Side {SIDE_LEFT,SIDE_MIDDLE,SIDE_RIGHT};
/** A transparent picture, as large as the screen or a part of a wide window. */
class Sheet {
public:
    /**
     * Makes an empty one.
     * @param width   Its width, in the pixels that everything is drawn in.
     * @param height  Its height.
     * @param scale   How many of its own pixels there are for one of those: letters stay sharp in a large window.
     */
    explicit Sheet(float width=720,float height=1280,float scale=1);
    /** Frees it. */
    ~Sheet();
    /** Makes everything transparent. */
    void clear();
    /** Everything is drawn so much further up from now on, for a part of a page that begins there. */
    void startAt(float y);
    /**
     * Fills a rectangle with round corners.
     * @param x       Left edge.
     * @param y       Upper edge.
     * @param w       Width.
     * @param h       Height.
     * @param color   Its color.
     * @param radius  Radius of the corners.
     * @param edge    Color of its edge, 0 for none.
     */
    void box(float x,float y,float w,float h,unsigned color,float radius=0,unsigned edge=0);
    /**
     * Writes a text. Lines are only broken where the text says so. One that is too long gets an ellipsis.
     * @param text   The text.
     * @param x      Its left end, middle or right end.
     * @param y      Its upper edge.
     * @param size   Height of the letters in pixels.
     * @param color  Its color.
     * @param side   What `x` means.
     * @param bold   Bold letters.
     * @param width  Room for it, 0 for all.
     */
    void write(const std::wstring& text,float x,float y,float size,unsigned color,Side side=SIDE_LEFT,bool bold=false,float width=0);
    /** Width of a text as write() draws it. */
    float widthOf(const std::wstring& text,float size,bool bold=false);
    /**
     * Breaks a text into lines, at a gap if there is one.
     * @param text   The text.
     * @param size   Height of the letters.
     * @param first  Room for the first line.
     * @param rest   Room for the others.
     * @param bold   Bold letters.
     * @param most   Lines at most. What is left over is lost.
     */
    std::vector<std::wstring> wrapped(const std::wstring& text,float size,float first,float rest,bool bold=false,size_t most=6);
    /** The same drawing surface for gradients, paths and lettering. */
    Gdiplus::Graphics& graphics();
    /** Copies the whole background before any lettering.
     * @param other  The finished sheet.
     */
    void copyFrom(const Sheet& other);
    /** The pixels, across() in a row, each ARGB with straight alpha. */
    const unsigned* pixels()const{return dots.data();}
    /** Its own pixels in a row. */
    int across()const{return wide;}
    /** Rows of them. */
    int down()const{return high;}
private:
    struct Tools;                  ///< The objects of GDI+.
    float room,                    ///< Width in the pixels that everything is drawn in.
        by;                        ///< See Sheet().
    int wide,                      ///< See across().
        high;                      ///< See down().
    std::vector<unsigned> dots;    ///< The picture.
    std::unique_ptr<Tools> tools;  ///< Draws into #dots.
};
/** Keeps the last picture of the game, to draw it behind a panel. Black if it cannot be read. */
void keepPicture();
/** Frees that picture and the one of the panel. */
void dropPictures();
/**
 * Draws the kept picture of the game. Between `flow::beginFrame()` and `flow::endFrame()`, like the next two.
 * @param dim  How dark it becomes, 0 not at all to 1 black.
 */
void showPicture(float dim);
/**
 * Draws a sheet over everything.
 * @param sheet    The sheet.
 * @param changed  Whether it has changed since the last time.
 */
void showSheet(const Sheet& sheet,bool changed);
/** A small picture that moves. */
struct Sprite {
    int width=0,                   ///< Width in pixels.
        height=0;                  ///< Height.
    std::vector<unsigned> dots;    ///< The pixels, ARGB with straight alpha.
};
/**
 * Draws one, on top of the sheet. Between `flow::beginFrame()` and `flow::endFrame()`.
 * @param sprite  The picture. It has to stay where it is as long as a panel is open.
 * @param x       Its middle.
 * @param y       The same downwards.
 * @param w       Width.
 * @param h       Height.
 * @param alpha   0 invisible to 1 solid.
 */
void showSprite(const Sprite* sprite,float x,float y,float w,float h,float alpha=1);
/** A sprite that is drawn later, see spritesLater(). */
struct LateSprite {
    const Sprite* sprite;          ///< The picture.
    float x,                       ///< Its middle, in pixels of the page.
        y,                         ///< The same downwards.
        w,                         ///< Width.
        h,                         ///< Height.
        alpha;                     ///< 0 invisible to 1 solid.
};
/** Forgets the sprites of the last frame. From now on showSprite() only notes them, if wanted: over the parts of a page `wide.cpp` draws them. */
void spritesLater(bool later);
/** Those that were noted in this frame. */
const std::vector<LateSprite>& lateSprites();
/** Draws a rectangle of one color. */
void showBar(float x,float y,float w,float h,unsigned color);
}
