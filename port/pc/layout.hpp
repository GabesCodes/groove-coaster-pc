/**
 * @file
 * Where the parts of the game's menus go in a wide window, and what is drawn beneath them.
 *
 * Lengths here are units: the window is 1280 of them high, like the game's screen, and as wide as it is.
 */
#pragma once
#include "tape.hpp"
#include <string>
namespace pc {
/** What something covers on the game's screen, in its pixels. Empty at first. */
struct Area {
    float left=1e9f,               ///< Left edge.
        top=1e9f,                  ///< Upper edge.
        right=-1e9f,               ///< Right edge.
        bottom=-1e9f,              ///< Lower edge.
        row=-1,                    ///< Upper edge of the line of a list to which it belongs. Below 0 for none.
        shift=8;                   ///< Where that line is from side to side. 8 when it is at its place.
    bool plain=false;              ///< It has no picture, only a color.
};
/** Something's places. Hardly anything has more than one. */
using Places=std::vector<Placement>;
/** Lets go of all pictures. Before the device is reset or freed. */
void dropLayout();
/** The arrangement of a frame for a window. */
class Layout {
    /** The screens that have an arrangement of their own. */
    enum Kind {PLAIN,              ///< Any other: in the middle, with bands that go across the window.
        MUSIC,                     ///< The song list.
        MODE,                      ///< Difficulty, item, skin and sounds.
        RESULT,                    ///< The result of a song.
        GAME,                      ///< The kind of game.
        CUSTOM,                    ///< Avatar, title and navigator.
        START                      ///< The card.
    } kind=PLAIN;                  ///< Which one this is.
    SIZE window;                   ///< Size of the window in pixels.
    float unit,                    ///< Pixels of the window for a unit.
        wide;                      ///< Width of the window in units.
    float light=1;                 ///< How far the background has appeared, 0 to 1.
    bool framed=false,             ///< The screen has the header and footer of the menus.
        numbered=false;            ///< The number of the song is in the header.
    float left=0,                  ///< Where the content begins. In a very wide window it does not go to the edges.
        right=0;                   ///< Where it ends.
    // the song list
    bool folder=false,             ///< The focus is on a folder.
        extra=false,               ///< The song in the focus has a chart for Extra.
        listed=false,              ///< The list is there.
        back=false;                ///< The guide at the bottom has a fourth picture, see `guide` in `cards.hpp`.
    float free=0;                  ///< Middle of the room beside the navigator.
    int focusCall=-1,              ///< The call with jacket and titles of the song in the focus, or -1.
        navigator=-1;              ///< The call with the navigator, or -1. Its face comes in the next one.
    float listLeft=0,              ///< Left edge of the lines.
        listScale=1,               ///< Their size.
        panel=0,                   ///< Middle of the panel with the jacket.
        panelScale=1,              ///< Size of its difficulties.
        jacket=0,                  ///< Size of the jacket.
        figure=1;                  ///< Size of the navigator.

    /** From one point of the game's screen to one of the window, at a size. */
    Placement at(float fromX,float fromY,float toX,float toY,float scale,float alpha=1)const;
    /** In the middle of the window, as the game has it. */
    Placement middle()const;
    /** Middle of a line in the list, for the upper edge that it has in the game. */
    float line(float row)const;
    /** Middle of the line with the focus. */
    float focusLine()const;
    /** A line of the list with everything on it. */
    Placement row(float row,float x)const;
    /** What lies in the middle between header and footer, larger than in the game. */
    Placement content()const;
    /** The panel of a folder in the song list. */
    Placement folderPanel()const;
    /** The tabs of the screen after the song list. */
    Placement modeTabs()const;
    /** What they show. */
    Placement modeContent()const;
    /** Header, footer and the words of the navigator, which all menus have. None when it is something else. */
    Places frame(const std::string& path,const Area& area)const;
    /** The screen with difficulty and items, see clip(). */
    Places mode(const std::string& path,const Area& area)const;
    /** The result of a song, see clip(). */
    Places result(const std::string& path,const Area& area)const;
    /** A band with large words over the whole screen, such as "Let's groove". */
    Placement shout(const Area& area)const;
    /** The song list, see clip(). */
    Places music(const std::string& path,const Area& area)const;
    /** What is common to all menus, see clip(). */
    Places common(const std::string& path,const Area& area)const;
    /** The song list, see play(). */
    bool playMusic(int index,const FlatCall& call)const;
    /** Difficulty and items, see play(). */
    bool playMode(int index,const FlatCall& call)const;
    /**
     * Draws a line of text from a song's sheet around the middle of the panel.
     * @param index  The draw call.
     * @param quad   Which of its rectangles.
     * @param call   What is known about it.
     * @param line   0 title, 1 artist, 2 where it comes from.
     */
    void playText(int index,int quad,const FlatCall& call,int line)const;
    /** Draws the jacket of the song into the panel, see `jacket.hpp`. `quad` is its rectangle in the call. */
    void playJacket(const FlatCall& call,int quad)const;
    /** Draws the navigator, see play(). */
    bool playNavigator(int index)const;
public:
    /** The picture has the shape of the game's screen, so everything has the place that the game gives it. */
    bool arcade()const{return wide<725;}
    /** Works out the arrangement for a window. */
    explicit Layout(SIZE size);
    /** Looks at a part of a movie before anything is drawn. */
    void learn(const std::string& movie,const std::string& path);
    /** The same for a draw call. */
    void learn(int index,const FlatCall& call);
    /**
     * Where a part of a movie goes.
     * @param movie  Name of the movie, such as `selectmusic2_eng`.
     * @param path   Path of the clip that it lies in, such as `imc_focus/imc_diff`.
     * @param area   What it covers. For a text only where its field begins.
     * @return Its places, none when it is not drawn.
     */
    Places clip(const std::string& movie,const std::string& path,const Area& area)const;
    /** Whether a part of a movie covers everything else, also what the game draws after it. Then it is drawn last. */
    bool above(const std::string& movie,const std::string& path)const;
    /**
     * Draws what the game has drawn itself, without a movie.
     * @param index  Number of the draw call.
     * @param call   What is known about it.
     */
    void play(int index,const FlatCall& call)const;
    /** Draws what is behind the movies: header, footer, and the frames of this arrangement. */
    void beneath()const;
};
}
