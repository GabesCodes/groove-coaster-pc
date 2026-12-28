/**
 * @file
 * The two columns beside the page of a room: the talk with its stickers, and the queue. In a wide window they stand at the left and the
 * right of the page, else they are tabs of it. Hall has all three, and the page itself is what its children draw.
 */
#pragma once
#include "pages.hpp"
#include "room.hpp"
namespace pc {
/** Color of a seat, as beside a song. */
unsigned seatColor(int seat);
/** A player's name, for the pages. */
std::wstring playerName(int seat);
/** A score with commas and its rate, such as "S+". */
std::wstring rateOf(unsigned points);
/** What was said, the stickers, and a line to type. */
class TalkPanel {
    std::wstring text;             ///< What was typed.
    int at=-1,                     ///< The chosen sticker, or -1 for the line.
        top=0;                     ///< First row of stickers that is shown.
public:
    /** What update() has noticed. */
    enum Does {NOTHING,CHANGED,LEAVES}; ///< The last one: the player goes on to the right.
    /** Reacts to the player. Letters are typed here. */
    Does update(const Moves& m);
    /** What only this panel knows of its looks. */
    std::wstring looks()const{return text+L"/"+std::to_wstring(at)+L"/"+std::to_wstring(top);}
    /** Goes to the line, to type. */
    void type(){at=-1;}
    /** Draws it, from y=176 on. */
    void draw(Sheet& s,bool focus)const;
};
/** The songs that wait. */
class QueuePanel {
    int at=0,                      ///< The chosen line: first the commands, then the songs.
        top=0;                     ///< First song that is shown.
    /** The commands. */
    enum Press {PRESS_ADD,PRESS_LOCK,PRESS_ORDER};
    /** Those that there are now. */
    static std::vector<Press> commands();
public:
    /** What only this panel knows of its looks. */
    std::wstring looks()const{return std::to_wstring(at)+L"/"+std::to_wstring(top);}
    /** Reacts to the player. TalkPanel::LEAVES: he goes on to the left. */
    TalkPanel::Does update(const Moves& m);
    /** Draws it, from y=176 on. */
    void draw(Sheet& s,bool focus);
};
/** A page of a room, with the talk and the queue. */
class Hall:public Page {
public:
    bool update(const Moves& m)final;
    void draw(Sheet& s)final;
    void drawSide(Sheet& s,bool right)final;
    std::wstring sideShows(bool right)const final;
    void drawLive()final;
    bool sides()const final{return withRoom();}
    bool types()const final{return column==TALK&&withRoom();}
protected:
    /** The columns. */
    enum Column {TALK,MIDDLE,QUEUE};
    int column=MIDDLE;             ///< Where the cursor is.
    /** Whether there is a room with a talk and a queue. */
    virtual bool withRoom()const{return inRoom();}
    /** The heading. */
    virtual const wchar_t* heading()const=0;
    /** Name of the tab in the middle. */
    virtual const wchar_t* tab()const=0;
    /** Reacts to the player while the cursor is in the middle. Left and right are already gone. */
    virtual bool middle(const Moves& m)=0;
    /** Draws the middle, from y=176 on. */
    virtual void drawMiddle(Sheet& s,bool focus)=0;
    /** Everything that the middle shows, as a text. It is drawn again when that changes. */
    virtual std::wstring shows()const=0;
    /** Where the sticker of a player appears: middle, in pixels of the page. False when he is not shown. */
    virtual bool spot(int seat,float& x,float& y)const=0;
private:
    TalkPanel talk;                ///< The left column.
    QueuePanel queue;              ///< The right one.
    std::wstring last;             ///< What was shown.
    static inline unsigned heard=0;///< talkCount() when the talk was seen last, on any page.
};
/** Draws the stickers that players have just sent, over a page. */
void drawStickers(const std::function<bool(int,float&,float&)>& spot);
/** Sends the sticker of a digit, `1` to `9`. False when there is none in the text. */
bool stickerKeys(const std::wstring& typed);
}
