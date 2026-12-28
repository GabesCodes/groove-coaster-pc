/**
 * @file
 * The panels of the PC edition: menus of our own over the frozen picture of the game.
 *
 * While a panel is open the game is held (`hold.hpp`): the main loop calls panelFrame() and showPanel() instead of the
 * game's tasks. Pages lie on each other. Closing the last one lets the game go on.
 */
#pragma once
#include "paint.hpp"
#include <functional>
namespace pc {
/** What the player does in a frame, from both boosters and the keyboard. */
struct Moves {
    bool up,                       ///< Up, repeated while it is held.
        down,                      ///< Down, in the same way.
        left,                      ///< Left, in the same way.
        right,                     ///< Right, in the same way.
        button,                    ///< One of the two big buttons has gone down.
        back;                      ///< The key for this menu: Escape, or Start of a controller.
    std::wstring typed;            ///< Letters from the keyboard. 8 is the backspace.
};
/** A page of a panel. */
class Page {
public:
    /** Frees it. */
    virtual ~Page()=default;
    /**
     * Reacts to the player, once a frame.
     * @param moves  What he does.
     * @return Whether the page looks different now.
     */
    virtual bool update(const Moves& moves)=0;
    /** Draws the page into an empty sheet. */
    virtual void draw(Sheet& sheet)=0;
    /** Draws what moves in every frame, on top of the sheet. */
    virtual void drawLive(){}
    /** Whether drawSide() has something for the left and the right of a wide window. */
    virtual bool sides()const{return false;}
    /**
     * Draws what is beside the page in a wide window, into an empty sheet. It is shown in the middle of that side, as large as the page.
     * @param sheet  The sheet.
     * @param right  The right side, else the left one.
     */
    virtual void drawSide(Sheet&,bool){}
    /** Everything that a side shows, as a text. It is only drawn again when that has changed: a side takes about 15 ms. */
    virtual std::wstring sideShows(bool)const{return {};}
    /** Whether the page stays in sight until the game goes on, because the picture of the game behind it is of no use. */
    virtual bool lasts()const{return false;}
    /** Whether the keyboard types here. Its keys then move nothing, apart from the arrows and Enter. */
    virtual bool types()const{return false;}
};
/** A line of a menu. */
struct Row {
    std::wstring name,             ///< What it is.
        value,                     ///< Its value, on the right. Empty for a line that is only pressed.
        help;                      ///< Explains the selected line inside its ribbon.
    std::function<void()> press;   ///< What the button does. May be empty.
    std::function<void(int)> change; ///< What left (-1) and right (1) do. May be empty.
};
/** A page with a heading and lines to choose from. */
class Menu:public Page {
public:
    /**
     * Makes one.
     * @param heading  The heading.
     * @param overlay  True for the pause menu over a song.
     * @param make     Gives the lines. Asked again after everything that the player does.
     */
    Menu(std::wstring heading,std::function<std::vector<Row>()> make,bool overlay=false);
    bool update(const Moves& moves)override;
    void draw(Sheet& sheet)override;
private:
    bool pause;                   ///< Keep the song visible.
    std::wstring heading;          ///< The heading.
    std::function<std::vector<Row>()> make; ///< Gives the lines.
    std::vector<Row> rows;         ///< The lines as they are now.
    int at=0;                      ///< The chosen one.
};
/** Opens a page over the others. The game is held from the next frame on. */
void openPage(std::unique_ptr<Page> page);
/** Closes the uppermost page after this frame. */
void closePage();
/**
 * Closes all pages after this frame.
 * @param then       Is done when the game goes on.
 * @param countdown  Counts down first, so that the player can get ready for the song.
 */
void closePanel(std::function<void()> then={},bool countdown=false);
/** Whether a panel is open, so that the game is held. */
bool panelOpen();
/**
 * A frame of the open panel, after `flow::readControls()`.
 * @param key  The key for this menu was pressed.
 */
void panelFrame(bool key);
/** Draws the panel over the game's picture. Between `flow::beginFrame()` and `flow::endFrame()`. */
void showPanel();
/**
 * What is beside the uppermost page, see Page::drawSide(). For `wide.cpp`.
 * @param right         The right side, else the left one.
 * @param[out] version  Changes whenever the sheet does.
 * @return NULL when the page has nothing there.
 */
const Sheet* pageSide(bool right,unsigned& version);
/** Frees all pages and pictures at the end of the program, while sound and graphics are still there. */
void dropPanel();
/** Plays a sound of the menus. */
void beep(const char* name);

// ---- The keyboard and the window
/** Text from the clipboard, 2,000 letters at most, without those that control something. Ctrl+V types it on every page with text. */
std::wstring clipboardText();
/** Puts a text there. False when another program has it. */
bool toClipboard(const std::string& text);
/** Listens to the game's window: Escape no longer ends the game, and letters can be typed. After it was made. */
void watchWindow();
/** Whether the key for the menu was pressed since the last question: Escape, or Start or Back of an Xbox controller. */
bool menuKey();
/** The window's key for a function, once for each press: `VK_F1` to `VK_F7`. 0 for none. */
int shortKey();
/** For tests: what menuKey() answers next. */
void pressMenuKey();
/**
 * For tests: what the test player does in the next panel, a letter each time: `U` `D` `L` `R`, `B` the button, `M` the
 * key for the menu, anything else is typed in small letters.
 * @param letters  The letters.
 */
void setPanelOrders(const std::string& letters);
}
