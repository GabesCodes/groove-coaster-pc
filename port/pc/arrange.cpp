/**
 * @file
 * The layouts of a match, see `arrange.hpp`.
 */
#include "../flow/flow.hpp"
#include "arrange.hpp"
#include "panels.hpp"
#include "room.hpp"
#include "store.hpp"
#include "theme.hpp"
#include "wide.hpp"
#include <algorithm>
#include <cmath>

namespace pc {
namespace {
constexpr LONG kLeast=120;         ///< Width in pixels below which nobody sees anything in a picture.
/** What the player reads about a layout. */
struct Look {
    const wchar_t *name,           ///< Its name.
        *help;                     ///< What it is good for.
};
constexpr Look kLooks[ARRANGEMENTS]={
    {L"In the middle",L"You as large as alone, friends at both sides."},
    {L"Even split",L"The same size for everybody: halves, thirds or quarters."},
    {L"Mine large",L"You as large as alone, friends smaller beside you."},
    {L"Small column",L"You in the middle, friends small at one side."}};
/** Name of the setting for so many players. */
std::string settingOf(int players){return "link.layout"+std::to_string(players);}
/** The largest picture of the game that fits into a room. */
SIZE inside(double w,double h){const double by=std::min(w/720,h/1280);return {LONG(720*by),LONG(1280*by)};}
/** A rectangle around a point. */
RECT around(double x,double y,SIZE s){const LONG left=LONG(std::floor(x-s.cx/2.)),top=LONG(std::floor(y-s.cy/2.));return {left,top,left+s.cx,top+s.cy};}
/** Rows and columns for so many pictures, as large as they can be. */
struct Grid {
    int across=1,                  ///< Pictures in a row.
        down=1;                    ///< Rows.
    SIZE size{};                   ///< Size of each.
};
/** Plans one. A single row may be as high as the room. */
Grid gridFor(int many,double w,double h,double gap){
    Grid best;
    for(int across=many;across>0;--across){
        const int down=(many+across-1)/across;
        const auto size=inside((w-gap*(across-1))/across,down>1?(h-gap*(down+1))/down:h);
        if(size.cx>best.size.cx)best={across,down,size};
    }
    return best;
}
/** The usual one. */
LinkLayout inTheMiddle(SIZE window,int friends){
    LinkLayout out;
    const double w=window.cx,h=window.cy;
    const RECT middle=ownPlace(window);
    const double own=middle.right-middle.left,gap=std::max(6.,std::floor(h/90));
    out.own=middle;
    if(friends<1||own<1)return out;
    // Beside the own picture in the middle: the first one at the right, the second at the left, the third at the right again.
    const int right=(friends+1)/2,left=friends/2;
    const auto across=[&](int many){return ((w-own)/2-gap*(many+1))/many;};
    const SIZE beside=inside(std::min(across(right),left?across(left):1e9),h);
    // Or all in a row, with the own picture at the left end.
    const SIZE row=inside((w-own-gap*(friends+1))/friends,h);
    const bool inRow=row.cx>beside.cx*1.15;
    const SIZE size=inRow?row:beside;
    if(size.cx<kLeast)return out;
    const auto put=[&](double x){const LONG y=(window.cy-size.cy)/2;out.friends.push_back({LONG(x),y,LONG(x)+size.cx,y+size.cy});};
    if(inRow){
        const double all=own+friends*(size.cx+gap),from=std::floor((w-all)/2);
        out.own={LONG(from),middle.top,LONG(from+own),middle.bottom};
        for(int n=0;n<friends;++n)put(from+own+gap+n*(size.cx+gap));
        return out;
    }
    // Close to the own picture, the first ones nearest. A little apart, so that nobody takes them for one.
    const auto away=[&](int many,int n){return std::min(h/45,((w-own)/2-many*size.cx-(many-1)*gap)/2)+n*(size.cx+gap);};
    for(int n=0;n<friends;++n)put(n%2?middle.left-away(left,n/2)-size.cx:middle.right+away(right,n/2));
    return out;
}
}
Arrangement arrangementFor(int players){return Arrangement(std::clamp(setting(settingOf(players).c_str(),ARRANGE_MIDDLE),0,int(ARRANGEMENTS)-1));}
bool ownAtRight(){return setting("link.side",0)!=0;}
LinkLayout arrange(SIZE window,int friends,Arrangement how,bool right){
    const double w=window.cx,h=window.cy,gap=std::max(6.,std::floor(h/90));
    const RECT alone=ownPlace(window);
    const SIZE own{alone.right-alone.left,alone.bottom-alone.top};
    LinkLayout out;
    if(friends>0&&own.cx>0)switch(how){
    case ARRANGE_EVEN:{
        const auto grid=gridFor(friends+1,w-2*gap,h,gap);
        if(grid.size.cx<kLeast)break;
        for(int n=0;n<=friends;++n){
            const int row=n/grid.across,here=std::min(grid.across,friends+1-row*grid.across);
            const double shift=(grid.across-here)/2.;                  // the last row may have fewer
            const auto r=around(w*(n%grid.across+shift+.5)/grid.across,h*(row+.5)/grid.down,grid.size);
            if(n)out.friends.push_back(r);else out.own=r;
        }
        break;
    }
    case ARRANGE_LARGE:{
        const double apart=std::max(gap*2,h/36),room=w-own.cx-apart-2*gap;
        auto grid=gridFor(friends,room,h,gap);
        if(const auto most=inside(1e9,h*.62);grid.size.cx>most.cx)grid.size=most;
        if(grid.size.cx<kLeast)break;
        const double wide=grid.across*grid.size.cx+(grid.across-1)*gap,from=std::floor((w-own.cx-apart-wide)/2);
        out.own={LONG(from),alone.top,LONG(from)+own.cx,alone.bottom};
        for(int n=0;n<friends;++n){
            const int row=n/grid.across,here=std::min(grid.across,friends-row*grid.across);
            const double shift=(grid.across-here)*(grid.size.cx+gap)/2;
            out.friends.push_back(around(from+own.cx+apart+shift+(n%grid.across)*(grid.size.cx+gap)+grid.size.cx/2.,h/2+(row-(grid.down-1)/2.)*(grid.size.cy+gap),grid.size));
        }
        break;
    }
    case ARRANGE_COLUMN:{
        const double side=(w-own.cx)/2;
        const auto size=inside(side-2*gap,std::min(h*.46,(h-gap*(friends+1))/friends));
        if(size.cx<kLeast)break;
        out.own=alone;
        const double x=alone.right+std::min(h/30,(side-size.cx)/2)+size.cx/2.;
        for(int n=0;n<friends;++n)out.friends.push_back(around(x,h/2+(n-(friends-1)/2.)*(size.cy+gap),size));
        break;
    }
    default:break;
    }
    if(out.friends.empty())out=inTheMiddle(window,friends);
    if(right&&!out.friends.empty()){
        const auto turn=[&](RECT& r){r={window.cx-r.right,r.top,window.cx-r.left,r.bottom};};
        turn(out.own);
        for(auto& r:out.friends)turn(r);
    }
    return out;
}
namespace {
/** The page. */
class ArrangePage:public Page {
    static constexpr int kSide=3,  ///< The line for the own side, after those for 2, 3 and 4 players.
        kBack=4,                   ///< The last line.
        kLines=5;                  ///< Number of lines.
    int at=0,                      ///< The chosen line.
        players=2;                 ///< For so many the picture is.
public:
    /** Begins with as many players as there are in the room. */
    ArrangePage(){if(inRoom())players=std::clamp(roomPlayers(),2,int(kSeats));at=players-2;}
    bool update(const Moves& m)override{
        if(m.back||(m.button&&at==kBack)){beep("SE_CANCEL");closePage();return true;}
        if(m.up||m.down){
            at=(at+(m.up?kLines-1:1))%kLines;
            if(at<kSide)players=at+2;
            beep("SE_MOVE");
            return true;
        }
        const int by=m.left?-1:m.right||m.button?1:0;
        if(!by||at==kBack)return false;
        if(at==kSide)set("link.side",!ownAtRight());
        else set(settingOf(players).c_str(),(arrangementFor(players)+by+ARRANGEMENTS)%ARRANGEMENTS);
        beep("SE_MOVE");
        return true;
    }
    void draw(Sheet& s)override{
        theme::page(s,L"Match layout");
        static const wchar_t* const names[]={L"Two players",L"Three players",L"Four players",L"My side",L"Back"};
        for(int i=0;i<kLines;++i){
            const float y=146.f+float(i)*62;
            const bool on=at==i;
            theme::strip(s,y,54,on);
            s.write(names[i],84,y+11,24,on?PAINT_WHITE:PAINT_SOFT,SIDE_LEFT,on);
            if(i==kBack)continue;
            const std::wstring value=i==kSide?ownAtRight()?L"Right":L"Left":kLooks[arrangementFor(i+2)].name;
            s.write(on?L"‹  "+value+L"  ›":value,632,y+11,24,PAINT_YELLOW,SIDE_RIGHT,on);
        }
        // The window, small, with everybody in it
        const SIZE window=wideWindow();
        const float by=std::min(600.f/float(std::max(1L,window.cx)),400.f/float(std::max(1L,window.cy))),w=float(window.cx)*by,h=float(window.cy)*by,x=360-w/2,y=506+(400-h)/2;
        s.write(std::to_wstring(players)+L" players in this window",360,466,19,PAINT_SOFT,SIDE_MIDDLE);
        s.box(x-4,y-4,w+8,h+8,0xe0120a28,4,0x99e3dcff);
        const auto how=arrangementFor(players);
        const auto plan=arrange(window,players-1,how,ownAtRight());
        for(int n=0;n<players;++n){
            if(n&&plan.friends.empty())break;
            const RECT& r=n?plan.friends[size_t(n-1)]:plan.own;
            const float left=x+float(r.left)*by,top=y+float(r.top)*by,wide=float(r.right-r.left)*by,high=float(r.bottom-r.top)*by;
            s.box(left+1,top+1,wide-2,high-2,(seatColor(n)&0xffffff)|(n?0x40000000:0x78000000),3,seatColor(n));
            theme::lettering(s,n?std::to_wstring(n+1)+L"P":L"You",left+wide/2,top+high/2,std::clamp(wide*.3f,11.f,30.f),wide-6,PAINT_WHITE,SIDE_MIDDLE);
        }
        s.write(kLooks[how].name,360,926,26,PAINT_WHITE,SIDE_MIDDLE,true);
        s.write(kLooks[how].help,360,964,20,PAINT_SOFT,SIDE_MIDDLE,false,660);
        const auto alone=ownPlace(window);
        const auto note=plan.friends.empty()?L"Too narrow for the pictures of friends. F11 fills the screen.":
            setting("link.view",0)==LINK_RIVAL?L"You see your friends' points only now: Friends' view, in the menu Link Play.":
            plan.own.bottom-plan.own.top<alone.bottom-alone.top?L"Your own picture is smaller here than when you play alone.":L"";
        s.write(note,360,1000,18,PAINT_YELLOW,SIDE_MIDDLE,false,680);
        s.write(L"Left and right change a line. Your song and its timing stay the same in every layout.",360,1118,17,PAINT_FAINT,SIDE_MIDDLE,false,690);
    }
};
}
void openArrangement(){openPage(std::make_unique<ArrangePage>());}
}
