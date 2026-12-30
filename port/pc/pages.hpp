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
        back,                      ///< The key for this menu: Escape, or Start of a controller.
        second;                    ///< With #button: it was that of the right booster.
    int held;                      ///< A stick is held to the left (-1) or to the right (1). 0 for none, or for both ways.
    std::wstring typed;            ///< Letters from the keyboard. 8 is the backspace.
};
/**
 * A part of a page in a wide window. It has a sheet of its own. When a part of the same size showed the same before, its picture is taken
 * again, also in another place: a list that moves on only draws the lines that are new.
 */
struct Pane {
    float x,                       ///< Its left edge, in pixels of the page to the right of the window's middle.
        y,                         ///< Its upper edge, in pixels of the page.
        w,                         ///< Width.
        h;                         ///< Height.
    std::wstring shows;            ///< Everything that it shows, as a text.
    std::function<void(Sheet&)> draw; ///< Draws it. Its left edge is 0, but downwards it counts like the page. Not used when #shows was seen before.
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
    /**
     * The parts of the page in a wide window. Then draw() is not asked, and behind them there is only the background with wideHeading().
     * @param wide  Width of the window, in pixels of the page.
     * @return Nothing for a page that looks the same in every window, or when there is not enough room.
     */
    virtual std::vector<Pane> panes(float){return {};}
    /** The heading over the parts. */
    virtual std::wstring wideHeading()const{return {};}
    /** Whether the page stays in sight until the game goes on, because the picture of the game behind it is of no use. */
    virtual bool lasts()const{return false;}
    /** Whether the running song is drawn behind the page in every frame, and not the picture that the game had before. */
    virtual bool overSong()const{return false;}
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
/**
 * Whether there is something to draw after panelFrame(). Not in the frame in which the panel has closed, unless a song has already moved
 * on: the last picture then stays until the game draws its next one.
 */
bool panelShows();
/** Draws the panel over the game's picture. Between `flow::beginFrame()` and `flow::endFrame()`. */
void showPanel();
/** A drawn part of the uppermost page, for `wide.cpp`. */
struct DrawnPane {
    float x=0,                     ///< See Pane.
        y=0,                       ///< See Pane.
        w=0,                       ///< See Pane.
        h=0;                       ///< See Pane.
    std::unique_ptr<Sheet> sheet;  ///< Its picture.
    std::wstring shows;            ///< What that shows.
    unsigned version=0;            ///< Another number for every picture.
};
/** Those that there are now. */
const std::vector<DrawnPane>& pageParts();
/** Width of the window in pixels of a page, which is 1280 high there. 720 when the page is all that there is. */
float pageWidth();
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
/** The key for the menu was given in another way, by a shortcut or by a test: what menuKey() answers next. */
void pressMenuKey();
/** The same for shortKey(). */
void pressShortKey(int key);
/**
 * For tests: what the test player does in the next panel, a letter each time: `U` `D` `L` `R`, `B` the button, `M` the
 * key for the menu, `E` the right button, `<` and `>` hold a stick to a side for 40 frames, anything else is typed in small letters.
 * @param letters  The letters.
 */
void setPanelOrders(const std::string& letters);
}
