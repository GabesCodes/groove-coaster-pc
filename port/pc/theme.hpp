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
 */
void page(Sheet& s,const std::wstring& title);
/**
 * Tabs above a list. The little arrows follow the controller's focus.
 * @param s  Sheet to draw on.
 * @param names  View names in order.
 * @param current  Index of the visible view.
 * @param focus  Whether the selection is here.
 */
void tabs(Sheet& s,std::initializer_list<const wchar_t*> names,int current,bool focus);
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
 * A slanting tab with centered text.
 * @param s  Sheet to draw on.
 * @param x  Horizontal position in pixels.
 * @param y  Vertical position in pixels.
 * @param width  Available width in pixels.
 * @param text  Caption to draw.
 * @param color  ARGB tint.
 */
void tag(Sheet& s,float x,float y,float width,const std::wstring& text,unsigned color);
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
