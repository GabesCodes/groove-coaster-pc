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
/** Names or numbers of the levels of a song, each in the color of its difficulty. Returns where they end. */
float drawLevels(Sheet& s,int song,float x,float y,float size,bool names);
/** Where a column stands on its sheet. */
struct Column {
    float x,                       ///< Its left edge.
        w,                         ///< Its width.
        bottom;                    ///< Where it has to end.
    /** Its middle. */
    float middle()const{return x+w/2;}
};
/** What was said, the stickers, and a line to type. */
class TalkPanel {
    static inline std::wstring text; ///< What was typed. It stays while the player looks at something else.
    static inline unsigned textOf=0; ///< In which room, see roomVisit().
    static constexpr int kText=-1, ///< #at for the line to type.
        kSaid=-2;                  ///< #at for what was said, to scroll in it.
    int at=kText,                  ///< The chosen sticker, or one of these two.
        top=0,                     ///< First row of stickers that is shown.
        back=0;                    ///< So many of the newest lines are left out.
    unsigned seen=0;               ///< talkLines() at that time, so that the lines stay where they are.
    mutable bool begins=true;      ///< The first line is in sight.
public:
    /** What update() has noticed. */
    enum Does {NOTHING,CHANGED,LEAVES}; ///< The last one: the player goes on to the right.
    /** Reacts to the player. Letters are typed here. */
    Does update(const Moves& m);
    /** What only this panel knows of its looks. */
    std::wstring looks()const{return text+L"/"+std::to_wstring(at)+L"/"+std::to_wstring(top)+L"/"+std::to_wstring(back);}
    /** Goes to the line, to type. */
    void type(){at=kText;}
    /** What the button does. */
    std::wstring does()const{return at==kText?L"Send":at==kSaid?L"Write":L"Send the sticker";}
    /** What up and down do. */
    std::wstring moves()const{return at==kSaid?L"Older, newer":L"Stickers";}
    /** Draws it, from y=176 on. */
    void draw(Sheet& s,const Column& c,bool focus)const;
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
    /** What the button does with the chosen line. Empty for nothing. */
    std::wstring does()const;
    /** Reacts to the player. TalkPanel::LEAVES: he goes on to the left. */
    TalkPanel::Does update(const Moves& m);
    /** Draws it, from y=176 on. */
    void draw(Sheet& s,const Column& c,bool focus);
};
/** A page of a room, with the talk and the queue: beside it in a wide window, else as tabs. */
class Hall:public Page {
public:
    bool update(const Moves& m)final;
    void draw(Sheet& s)final;
    std::vector<Pane> panes(float wide)final;
    std::wstring wideHeading()const final{return heading();}
    void drawLive()final;
    bool types()const final{return column==TALK&&withRoom();}
protected:
    /** The columns. */
    enum Place {TALK,MIDDLE,QUEUE};
    int column=MIDDLE;             ///< Where the cursor is.
    /** Whether all three are there at once now. */
    bool together()const;
    /** Whether there is a room with a talk and a queue. */
    virtual bool withRoom()const{return inRoom();}
    /** The heading. */
    virtual const wchar_t* heading()const=0;
    /** Name of the tab in the middle. */
    virtual const wchar_t* tab()const=0;
    /** Width that the middle needs when the columns stand beside each other. 0: it takes what it gets. */
    virtual float needs()const{return 0;}
    /** Reacts to the player while the cursor is in the middle. Left and right are already gone. */
    virtual bool middle(const Moves& m)=0;
    /** Draws the middle, from y=176 on. */
    virtual void drawMiddle(Sheet& s,const Column& c,bool focus)=0;
    /** Everything that the middle shows, as a text. It is drawn again when that changes. */
    virtual std::wstring shows()const=0;
    /** What the button does while the cursor is in the middle, for the hints below. */
    virtual std::wstring does()const=0;
    /** Where the sticker of a player appears: middle, in pixels of the sheet that drawMiddle() gets. False when he is not shown. */
    virtual bool spot(int seat,const Column& c,float& x,float& y)const=0;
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
