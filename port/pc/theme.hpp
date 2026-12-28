/** @file Shared artwork of the PC menus, in the game's portrait coordinates. */
#pragma once
#include "pages.hpp"

namespace pc::theme {
constexpr unsigned ink=0xff241348, ///< Dark type on pale strips.
    pink=0xffff2199;               ///< Letters with white outlines.
/**
 * Full page with title band and footer.
 * @param s  Sheet to draw on.
 * @param title  Page heading.
 * @param wide  Behind the parts of a page in a wide window: the heading in the middle, and no rosette.
 */
void page(Sheet& s,const std::wstring& title,bool wide=false);
/**
 * A smaller title band with its text at the right, for what lies over a song.
 * @param s  Sheet to draw on.
 * @param x  Left edge in pixels.
 * @param y  Upper edge in pixels.
 * @param width  Width in pixels.
 * @param height  Height in pixels.
 * @param title  The text.
 */
void heading(Sheet& s,float x,float y,float width,float height,const std::wstring& title);
/**
 * The title band across a wide window, in one piece.
 * @param s  Sheet to draw on.
 * @param width  Width of the window in pixels of a page.
 * @param title  Page heading.
 */
void header(Sheet& s,float width,const std::wstring& title);
/**
 * The footer across a wide window, from y=1155 on.
 * @param s  Sheet to draw on.
 * @param width  Width of the window in pixels of a page.
 */
void footer(Sheet& s,float width);
/**
 * The white rosette of fine lines behind a page.
 * @param s  Sheet to draw on.
 * @param x  Its middle in pixels.
 * @param y  The same downwards.
 * @param size  Its radius.
 */
void rosette(Sheet& s,float x,float y,float size);
/** Color of a difficulty, 0 to 3, as in Records. */
unsigned difficulty(int n);
/**
 * A small slanting choice, such as "Favorites", or a value that can be changed.
 * @param s  Sheet to draw on.
 * @param x  Left edge in pixels.
 * @param y  Vertical position in pixels.
 * @param width  Width in pixels.
 * @param text  What it says.
 * @param active  It is switched on: white with pink letters.
 * @param focus  Whether the selection is here.
 * @param opens  It opens a list, so it has a little arrow.
 * @param possible  Whether it can be chosen.
 */
void chip(Sheet& s,float x,float y,float width,const std::wstring& text,bool active,bool focus,bool opens=false,bool possible=true);
constexpr float chipHeight=38;     ///< Height of chip().
/** What a key or a booster does, for hints(). */
struct Hint {
    enum Kind {KEY,STICK,SIDEWAYS,BUTTON} kind; ///< A key with its name, or a part of a booster.
    std::wstring key,              ///< Name of the key.
        does;                      ///< What it does.
};
/**
 * Hints in one line, as in the footer of a wide window.
 * @param s  Sheet to draw on.
 * @param all  The hints.
 * @param middle  Horizontal center in pixels.
 * @param y  Vertical center in pixels.
 */
void hints(Sheet& s,const std::vector<Hint>& all,float middle,float y);
/**
 * Tabs above a list. The little arrows follow the controller's focus.
 * @param s  Sheet to draw on.
 * @param names  View names in order.
 * @param current  Index of the visible view.
 * @param focus  Whether the selection is here.
 * @param left  Left edge in pixels.
 * @param width  Width in pixels.
 */
void tabs(Sheet& s,std::initializer_list<const wchar_t*> names,int current,bool focus,float left=12,float width=675);
/**
 * A dark data strip, with a luminous edge at the cursor.
 * @param s  Sheet to draw on.
 * @param y  Vertical position in pixels.
 * @param height  Height in pixels.
 * @param focus  Whether the selection is here.
 * @param left  Left edge in pixels.
 * @param width  Available width in pixels.
 */
void strip(Sheet& s,float y,float height,bool focus=false,float left=60,float width=600);
/**
 * A command in the arcade's menu style, the same ribbon, symbol and lettering as the lines of menu().
 * @param s  Sheet to draw on.
 * @param x  Left edge in pixels.
 * @param y  Vertical position in pixels.
 * @param width  Width in pixels. A selected one grows a little to both sides.
 * @param name  The command. Its symbol goes by this name, see icon().
 * @param value  What stands at the right, or empty.
 * @param focus  Whether the selection is here.
 * @param possible  Whether it can be pressed. Else it is paler.
 * @param symbol  Another name for the symbol, or empty.
 */
void button(Sheet& s,float x,float y,float width,const std::wstring& name,const std::wstring& value,bool focus,bool possible=true,const std::wstring& symbol={});
constexpr float buttonHeight=50;   ///< Height of button().
/**
 * Lettering of the menus: heavy, compressed when it is too long, with a white line around it if wanted.
 * @param s  Sheet to draw on.
 * @param text  What to write.
 * @param x  Its left end, middle or right end.
 * @param middle  Vertical center of the capitals.
 * @param size  Height of the letters in pixels.
 * @param width  Available width in pixels.
 * @param color  ARGB tint.
 * @param side  What `x` means.
 * @param stroke  Width of the white line, 0 for none.
 */
void lettering(Sheet& s,const std::wstring& text,float x,float middle,float size,float width,unsigned color,Side side=SIDE_LEFT,float stroke=0);
/** Numbers in the game's own score letters, as in Records, in any size. The parameters are those of lettering(). */
void score(Sheet& s,const std::wstring& value,float x,float middle,float size,float width,unsigned color,Side side=SIDE_RIGHT);
/**
 * A slanting tab with centered text.
 * @param s  Sheet to draw on.
 * @param x  Horizontal position in pixels.
 * @param y  Vertical position in pixels.
 * @param width  Available width in pixels.
 * @param text  Caption to draw.
 * @param color  ARGB tint.
 * @param focus  Whether the selection is here.
 */
void tag(Sheet& s,float x,float y,float width,const std::wstring& text,unsigned color,bool focus=false);
/**
 * A star for a favorite.
 * @param s  Sheet to draw on.
 * @param x  Its middle in pixels.
 * @param y  The same downwards.
 * @param size  Its radius.
 * @param full  It is one. Else only the outline is drawn.
 */
void star(Sheet& s,float x,float y,float size,bool full);
/**
 * One right-aligned statistic, vertically centered.
 * @param s  Sheet to draw on.
 * @param value  Formatted statistic.
 * @param x  Horizontal position in pixels.
 * @param middle  Vertical center in pixels.
 */
void digits(Sheet& s,const std::wstring& value,float x,float middle);
/**
 * A personal best or a most played song.
 * @param s  Sheet to draw on.
 * @param y  Vertical position in pixels.
 * @param label  Name of the record.
 * @param detail  Play count or score and date.
 * @param song  Song title and difficulty.
 * @param best  True for a new best score.
 */
void award(Sheet& s,float y,const std::wstring& label,const std::wstring& detail,const std::wstring& song,bool best);
/**
 * Booster and back hints below records.
 * @param s  Sheet to draw on.
 * @param settings  True for a list of settings, false for Records.
 * @param adjust  Show left and right for a value that can change.
 */
void controls(Sheet& s,bool settings,bool adjust=false);
/**
 * Settings, submenus and the pause overlay.
 * @param s  Sheet to draw on.
 * @param title  Page heading.
 * @param rows  Commands and values in order.
 * @param at  Selected row.
 * @param pause  Draw over the frozen track.
 */
void menu(Sheet& s,const std::wstring& title,const std::vector<Row>& rows,int at,bool pause);
/**
 * Seine, for the sides of a wide window: there the pages leave her out, see `wide.hpp`.
 * @param[out] size  Width and height in pixels.
 * @return Her picture, ARGB with the colors multiplied by the alpha. Empty when the game's files do not have her.
 */
const std::vector<unsigned>& figure(int& size);
/** Whether the page that was drawn last wants her. */
bool figureWanted();
/**
 * One number of the resume count.
 * @param s  Sheet to draw on.
 * @param number  Number to display.
 */
void count(Sheet& s,const std::wstring& number);
/**
 * The menu's orange line symbols.
 * @param s  Sheet to draw on.
 * @param label  Name of the command.
 * @param x  Horizontal position in pixels.
 * @param y  Vertical position in pixels.
 * @param size  Size in pixels.
 */
void icon(Sheet& s,const std::wstring& label,float x,float y,float size);
/**
 * A booster, seen from above or from the front.
 * @param s  Sheet to draw on.
 * @param x  Horizontal position in pixels.
 * @param y  Vertical position in pixels.
 * @param button  Draw the pushbutton instead of the stick.
 * @param horizontal  Put the arrows on the sides.
 */
void booster(Sheet& s,float x,float y,bool button,bool horizontal);
}
