/**
 * @file
 * Adds our own cards and texts to the game's menu movies, see `cards.hpp`.
 *
 * A menu movie is a tree of clips with timelines (`anim_movie.hpp`). The screen "kind of game" has two clips for each
 * card, a small one for the list and a large one for the cursor. The clip around them has one frame for each card under
 * the cursor. A new card is a copy of these two clips with other pictures, and one more frame.
 */
#include "../flow/flow.hpp"
#include "cards.hpp"
#include "ownsongs.hpp"
#include "free_play.hpp"
#include "lobby.hpp"
#include "shortcuts.hpp"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <functional>
#include <objidl.h>
#include <set>
#include <stdexcept>
namespace Gdiplus{using std::max;using std::min;}
#include <gdiplus.h>

namespace pc {
namespace {
using namespace anim;
std::atomic<bool> offered=false;   ///< The cards for Free Play and the options are in the menu.

// ---- Pictures
/** Pink of the cards' names. */
const Gdiplus::Color kPink(255,255,68,161);
/** Almost black, for descriptions. */
const Gdiplus::Color kDark(255,52,42,42);
/** Purple of what the navigator says. */
const Gdiplus::Color kPurple(255,72,32,128);

/** Draws into one of the movie's pictures. */
class Canvas {
public:
    /**
     * Takes a picture.
     * @param picture  The picture. It must stay where it is as long as this object lives.
     */
    explicit Canvas(Bitmap& picture):
        room(INT(picture.width),INT(picture.height),INT(picture.width*4),PixelFormat32bppARGB,picture.bgra.data()),on(&room){
        if(on.GetLastStatus()!=Gdiplus::Ok)throw std::runtime_error("GDI+ cannot draw");
        on.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        on.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
    }
    /**
     * Writes a line in the style of the menus, with a white edge.
     * @param text    The text.
     * @param size    Size of the letters in pixels.
     * @param bold    Bold letters.
     * @param color   Color of the letters.
     * @param edge    Thickness of the edge in pixels.
     * @param x       Left end, or the right end if `right` is true.
     * @param middle  Middle of the capital letters.
     * @param right   Whether the text ends at `x`.
     */
    void write(const wchar_t* text,float size,bool bold,Gdiplus::Color color,float edge,float x,float middle,bool right){
        const Gdiplus::FontFamily wanted(L"Segoe UI");
        const auto* family=wanted.IsAvailable()?&wanted:Gdiplus::FontFamily::GenericSansSerif();
        Gdiplus::GraphicsPath path,capital;
        const int style=bold?Gdiplus::FontStyleBold:Gdiplus::FontStyleRegular;
        const auto* format=Gdiplus::StringFormat::GenericTypographic();
        path.AddString(text,-1,family,style,size,Gdiplus::PointF(0,0),format);
        capital.AddString(L"F",-1,family,style,size,Gdiplus::PointF(0,0),format);
        Gdiplus::RectF box,height;
        path.GetBounds(&box);
        capital.GetBounds(&height);
        Gdiplus::Matrix move(1,0,0,1,x-box.X-(right?box.Width:0),middle-height.Y-height.Height/2);
        path.Transform(&move);
        Gdiplus::Pen pen(Gdiplus::Color(255,255,255,255),edge*2);
        pen.SetLineJoin(Gdiplus::LineJoinRound);
        on.DrawPath(&pen,&path);
        Gdiplus::SolidBrush brush(color);
        on.FillPath(&brush,&path);
    }
    /**
     * Writes a line in the same style around a middle.
     * @param text    The text.
     * @param size    Size of the letters in pixels.
     * @param color   Color of the letters.
     * @param x       Its middle.
     * @param middle  Middle of the capital letters.
     */
    void centered(const wchar_t* text,float size,Gdiplus::Color color,float x,float middle){
        const Gdiplus::FontFamily wanted(L"Segoe UI");
        Gdiplus::GraphicsPath path;
        path.AddString(text,-1,wanted.IsAvailable()?&wanted:Gdiplus::FontFamily::GenericSansSerif(),Gdiplus::FontStyleBold,size,
                       Gdiplus::PointF(0,0),Gdiplus::StringFormat::GenericTypographic());
        Gdiplus::RectF box;
        path.GetBounds(&box);
        write(text,size,true,color,2.5f,x-box.Width/2,middle,false);
    }
    /**
     * Draws a player's card in the middle, without the word "IC card": here it is a file.
     * @param width   Width of the picture.
     * @param height  Its height.
     * @param w       Width of the card.
     * @param ground  On a dark ground, else on nothing.
     */
    void playerCard(float width,float height,float w,bool ground){
        if(ground)dark(width,height);
        const float h=w*.63f,x=(width-w)/2,y=(height-h)/2,d=18;
        Gdiplus::LinearGradientBrush fill(Gdiplus::PointF(x,y),Gdiplus::PointF(x+w,y+h),Gdiplus::Color(255,255,120,190),Gdiplus::Color(255,120,70,220));
        Gdiplus::GraphicsPath path;
        path.AddArc(x,y,d,d,180,90);path.AddArc(x+w-d,y,d,d,270,90);path.AddArc(x+w-d,y+h-d,d,d,0,90);path.AddArc(x,y+h-d,d,d,90,90);
        path.CloseFigure();
        on.FillPath(&fill,&path);
        Gdiplus::Pen edge(Gdiplus::Color(255,255,255,255),3);
        on.DrawPath(&edge,&path);
        endless(x+w/2,y+h/2,w*.48f,w*.1f,255);
    }
    /** Fills the picture with a dark ground, brighter at the bottom. */
    void dark(float width,float height){
        Gdiplus::LinearGradientBrush ground(Gdiplus::PointF(0,0),Gdiplus::PointF(0,height),Gdiplus::Color(255,58,48,92),Gdiplus::Color(255,104,92,150));
        on.FillRectangle(&ground,0.f,0.f,width,height);
    }
    /**
     * Draws the sign for "without end", a lying eight, as a band with two edges like the game's own signs.
     * @param x      Middle.
     * @param y      Middle.
     * @param width  Width of the middle line in pixels.
     * @param band   Thickness of the band in pixels.
     * @param alpha  0 invisible to 255 solid.
     */
    void endless(float x,float y,float width,float band,int alpha){
        const float w=width/2,h=width*.31f;
        Gdiplus::GraphicsPath path;
        path.AddBezier(x,y,x+w*.42f,y-h,x+w,y-h,x+w,y);
        path.AddBezier(x+w,y,x+w,y+h,x+w*.42f,y+h,x,y);
        path.AddBezier(x,y,x-w*.42f,y-h,x-w,y-h,x-w,y);
        path.AddBezier(x-w,y,x-w,y+h,x-w*.42f,y+h,x,y);
        path.CloseFigure();
        // The bands lie on each other, so they are drawn solid first and made transparent together.
        Bitmap layer;
        layer.width=room.GetWidth();
        layer.height=room.GetHeight();
        layer.bgra.resize(size_t(layer.width)*layer.height*4);
        {
            Canvas solid(layer);
            const std::pair<Gdiplus::Color,float> bands[]={{{255,237,81,45},band},{{255,231,181,60},band-2},{{255,251,214,172},band-6}};
            for(auto& [color,thick]:bands){
                if(thick<=0)continue;
                Gdiplus::Pen pen(color,thick);
                pen.SetLineJoin(Gdiplus::LineJoinRound);
                solid.on.DrawPath(&pen,&path);
            }
        }
        for(size_t i=3;i<layer.bgra.size();i+=4)layer.bgra[i]=std::uint8_t(layer.bgra[i]*alpha/255);
        Gdiplus::Bitmap from(INT(layer.width),INT(layer.height),INT(layer.width*4),PixelFormat32bppARGB,layer.bgra.data());
        on.DrawImage(&from,0,0,INT(layer.width),INT(layer.height));
    }
    /**
     * Draws a star in the colors of the game's own signs.
     * @param x       Middle.
     * @param y       Middle.
     * @param radius  From the middle to the points, without the edge.
     */
    void star(float x,float y,float radius){
        Gdiplus::PointF points[10];
        for(int i=0;i<10;++i){
            const float angle=float(i)*.62831853f,far_=i%2?radius*.5f:radius;
            points[i]={x+std::sin(angle)*far_,y-std::cos(angle)*far_};
        }
        Gdiplus::GraphicsPath path;
        path.AddPolygon(points,10);
        const std::pair<Gdiplus::Color,float> edges[]={{{255,255,255,255},radius*.42f},{{255,237,81,45},radius*.2f}};
        for(auto& [color,thick]:edges){
            Gdiplus::Pen pen(color,thick);
            pen.SetLineJoin(Gdiplus::LineJoinRound);
            on.DrawPath(&pen,&path);
        }
        Gdiplus::LinearGradientBrush fill(Gdiplus::PointF(x,y-radius-1),Gdiplus::PointF(x,y+radius+1),Gdiplus::Color(255,255,241,120),
                                          Gdiplus::Color(255,255,176,20));
        on.FillPath(&fill,&path);
    }
    /**
     * Draws a gear, in the colors of the sign for "without end".
     * @param x       Middle.
     * @param y       Middle.
     * @param radius  From the middle to the end of the teeth.
     * @param alpha   0 invisible to 255 solid.
     */
    void gear(float x,float y,float radius,int alpha){
        constexpr int kTeeth=8;
        std::vector<Gdiplus::PointF> points;
        for(int i=0;i<kTeeth*4;++i){
            const float angle=(float(i)-.5f)*6.2831853f/float(kTeeth*4)+(i%4==0?.05f:i%4==1?-.05f:0),far_=i%4<2?radius:radius*.74f;
            points.push_back({x+std::sin(angle)*far_,y-std::cos(angle)*far_});
        }
        Gdiplus::GraphicsPath path(Gdiplus::FillModeAlternate);
        path.AddPolygon(points.data(),INT(points.size()));
        path.AddEllipse(x-radius*.34f,y-radius*.34f,radius*.68f,radius*.68f);
        Gdiplus::SolidBrush brush(Gdiplus::Color(BYTE(alpha),231,181,60));
        on.FillPath(&brush,&path);
        Gdiplus::Pen pen(Gdiplus::Color(BYTE(alpha),237,81,45),std::max(1.5f,radius*.07f));
        pen.SetLineJoin(Gdiplus::LineJoinRound);
        on.DrawPath(&pen,&path);
    }
    /**
     * Draws two rings that hold each other, the sign for Link Play, in the same colors.
     * @param x       Middle.
     * @param y       Middle.
     * @param radius  Of a ring.
     * @param alpha   0 invisible to 255 solid.
     */
    void linked(float x,float y,float radius,int alpha){
        const float away=radius*.62f;
        const auto ring=[&](float cx,float from,float sweep){
            const std::pair<Gdiplus::Color,float> bands[]={{Gdiplus::Color(BYTE(alpha),237,81,45),radius*.42f},{Gdiplus::Color(BYTE(alpha),231,181,60),radius*.3f},
                                                           {Gdiplus::Color(BYTE(alpha),251,214,172),radius*.1f}};
            for(auto& [color,thick]:bands){Gdiplus::Pen pen(color,thick);on.DrawArc(&pen,cx-radius,y-radius,radius*2,radius*2,from,sweep);}
        };
        // The left one lies over the right one above, and under it below.
        ring(x-away,0,360);
        ring(x+away,0,360);
        ring(x-away,-75,60);
    }
    /**
     * Limits drawing to a rectangle.
     * @param left    Left edge in pixels.
     * @param top     Upper edge.
     * @param width   Width.
     * @param height  Height.
     */
    void limit(int left,int top,int width,int height){on.SetClip(Gdiplus::Rect(left,top,width,height));}
private:
    Gdiplus::Bitmap room;          ///< The picture, for GDI+.
    Gdiplus::Graphics on;          ///< Draws into #room.
};
/**
 * An empty picture.
 * @param width   Width in pixels.
 * @param height  Height in pixels.
 * @return It, all transparent.
 */
Bitmap blank(unsigned width,unsigned height){
    Bitmap out;
    out.width=width;out.height=height;
    out.bgra.resize(size_t(width)*height*4);
    return out;
}
/**
 * The background of a small card, without its sign and name. They are painted over with what is beside them: the
 * background only changes from left to right.
 * @param card  The game's picture of the card "Solo Play", 442 x 58 pixels.
 * @return The same without sign and name.
 */
Bitmap emptyCard(const Bitmap& card){
    if(card.width!=442||card.height!=58)throw std::runtime_error("The small card has another size");
    Bitmap out=card;
    // The sign is between columns 40 and 125, the name right of the slanted edge, which ends at column 245.
    constexpr int kFrom=40,kTo=125,kClean=260,kNameTo=432;
    for(unsigned y=2;y+2<out.height;++y){
        auto* row=&out.bgra[size_t(y)*out.width*4];
        for(int x=kFrom+1;x<kTo;++x)for(int c=0;c<4;++c)
            row[x*4+c]=std::uint8_t((row[kFrom*4+c]*(kTo-x)+row[kTo*4+c]*(x-kFrom))/(kTo-kFrom));
        for(int x=kClean+1;x<kNameTo;++x)std::copy_n(row+kClean*4,4,row+x*4);
    }
    return out;
}

// ---- Movies
/**
 * A symbol. Throws if there is none.
 * @param movie  The movie.
 * @param id     Its name in the file.
 * @return The symbol.
 */
Symbol& symbol(MovieData& movie,const std::string& id){
    const auto at=movie.symbols.find(id);
    if(at==movie.symbols.end())throw std::runtime_error("No symbol "+id);
    return at->second;
}
/**
 * The clip with a label. Throws if there is none.
 * @param movie  The movie.
 * @param label  The label.
 * @return The clip's symbol.
 */
Symbol& clipWith(MovieData& movie,const char* label){
    for(auto& [id,s]:movie.symbols)if(s.kind==Symbol::ClipKind&&s.timeline.label(label))return s;
    throw std::runtime_error(std::string("No label ")+label);
}
/**
 * What a clip puts somewhere, by the name of the instance. Throws if there is none.
 * @param timeline  The clip's frames.
 * @param name      Name of the instance.
 * @return The name of the symbol.
 */
std::string childOf(const Timeline& timeline,const char* name){
    for(auto& f:timeline.frames)for(auto& c:f.commands)if(c.name==name&&!c.symbol.empty())return c.symbol;
    throw std::runtime_error(std::string("No clip ")+name);
}
/**
 * The frame with a label. Throws if there is none.
 * @param timeline  The clip's frames.
 * @param label     The label.
 * @return The frame.
 */
FrameDef& frameAt(Timeline& timeline,const char* label){
    const int number=timeline.label(label);
    if(!number)throw std::runtime_error(std::string("No label ")+label);
    return timeline.frames[size_t(timeline.at[size_t(number)])];
}
/**
 * The first picture that a shape shows. Throws if it is not a shape with a picture.
 * @param s  The symbol.
 * @return Index in MovieData::images.
 */
int pictureOf(const Symbol& s){
    if(s.kind!=Symbol::ShapeKind||s.shape.parts.empty()||s.shape.parts[0].image<0)throw std::runtime_error("No picture in "+s.id);
    return s.shape.parts[0].image;
}
/**
 * Adds a symbol. Throws if there is one with that name.
 * @param movie  The movie.
 * @param s      The symbol, complete.
 */
void add(MovieData& movie,Symbol s){
    const auto id=s.id;
    if(!movie.symbols.emplace(id,std::move(s)).second)throw std::runtime_error("There already is a symbol "+id);
}
/**
 * Adds a picture as a symbol.
 * @param movie    The movie.
 * @param id       Name of the new symbol.
 * @param picture  The picture.
 * @param left     Place of its left edge, in pixels of the symbol.
 * @param top      Place of its upper edge.
 */
void addPicture(MovieData& movie,const char* id,Bitmap picture,float left,float top){
    const float right=left+float(picture.width),bottom=top+float(picture.height);
    Symbol s;
    s.id=id;
    s.kind=Symbol::ShapeKind;
    s.shape.triangles={{left,top,0,0},{right,top,1,0},{left,bottom,0,1},{right,top,1,0},{right,bottom,1,1},{left,bottom,0,1}};
    s.shape.parts.push_back({int(movie.images.size()),0xffffffff,0,6,false});
    movie.images.push_back(std::move(picture));
    add(movie,std::move(s));
}
/**
 * Adds a frame at the end of a clip.
 * @param timeline  The clip's frames.
 * @param frame     The frame. Gets its number here.
 */
void append(Timeline& timeline,FrameDef frame){
    frame.number=++timeline.length;
    timeline.at.resize(size_t(timeline.length)+1,-1);
    timeline.inForce.resize(size_t(timeline.length)+1,-1);
    timeline.at.back()=timeline.inForce.back()=int(timeline.frames.size());
    timeline.frames.push_back(std::move(frame));
}
/**
 * A command that puts a symbol somewhere for the first time.
 * @param depth   Its depth.
 * @param symbol  What to put there.
 * @param name    Name of the instance.
 * @param x       Place to the right.
 * @param y       Place down.
 * @param alpha   0 invisible to 1 solid.
 * @return The command.
 */
Command put(int depth,const char* symbol,const char* name,float x,float y,float alpha=1){
    Command c;
    c.depth=depth;c.symbol=symbol;c.name=name;
    c.hasMatrix=c.hasColor=true;
    c.matrix.tx=x;c.matrix.ty=y;
    c.color.mul[3]=alpha;
    return c;
}
/**
 * A command that changes the place of what is there.
 * @param depth  Its depth.
 * @param x      Place to the right.
 * @param y      Place down.
 * @param alpha  0 invisible to 1 solid.
 * @param flip   Upside down, for the lower arrow.
 * @return The command.
 */
Command change(int depth,float x,float y,float alpha,bool flip=false){
    Command c=put(depth,"","",x,y,alpha);
    c.move=true;
    if(flip)c.matrix.d=-1;
    return c;
}
/**
 * A command that shows or hides what is there.
 * @param depth  Its depth.
 * @param alpha  0 invisible to 1 solid.
 * @return The command.
 */
Command fade(int depth,float alpha){
    Command c;
    c.depth=depth;c.move=c.hasColor=true;c.color.mul[3]=alpha;
    return c;
}
/** The command that stops a clip at its frame. */
Action stop(){return {Action::Stop};}
/**
 * The command that sends one of the cards to a label.
 * @param clip   Name of the card's clip.
 * @param label  The label.
 * @return The command.
 */
Action tell(const char* clip,const char* label){
    return {Action::Tell,std::string("../../imc_select/imc_select_evon/")+clip,1,{{Action::GotoPlay,label}}};
}
/**
 * A copy of a clip for a new card.
 * @param from  The clip of the card "Solo Play".
 * @param id    Name of the copy.
 * @param word  Stands for `solo` in the copy's labels and names, so that the game finds it in the place of another card.
 * @return The copy.
 */
Symbol copyClip(const Symbol& from,const std::string& id,const char* word){
    Symbol out=from;
    out.id=id;
    const auto change=[&](std::string& s){if(const auto at=s.find("solo");at!=s.npos)s.replace(at,4,word);};
    for(auto& f:out.timeline.frames){
        for(auto& l:f.labels)change(l);
        for(auto& c:f.commands)change(c.name);
    }
    return out;
}
/**
 * Puts another symbol wherever a clip has a certain one.
 * @param clip  The clip.
 * @param from  Name of the old symbol.
 * @param to    Name of the new symbol.
 */
void swap(Symbol& clip,const std::string& from,const std::string& to){
    int found=0;
    for(auto& f:clip.timeline.frames)for(auto& c:f.commands)if(c.symbol==from){c.symbol=to;++found;}
    if(!found)throw std::runtime_error("No "+from+" in "+clip.id);
}
/**
 * The symbol that a clip has at a depth. Throws if there is none.
 * @param clip   The clip.
 * @param depth  The depth.
 * @return Name of the first one.
 */
std::string atDepth(const Symbol& clip,int depth){
    for(auto& f:clip.timeline.frames)for(auto& c:f.commands)if(c.depth==depth&&!c.symbol.empty())return c.symbol;
    throw std::runtime_error("Nothing at depth "+std::to_string(depth)+" of "+clip.id);
}
/** What a new card shows. */
struct Face {
    const char* place;             ///< The card whose place it takes, as in the names of its clips: `local` or `event`.
    const wchar_t *name,           ///< Its name.
        *text;                     ///< What it says when it is chosen.
    std::function<void(Canvas&,float x,float y,float width,float band,int alpha)> sign; ///< Draws its sign.
    bool endless;                  ///< It has a number of songs, without end.
};
/**
 * Gives one of the cards another face: name, sign and text, on copies of the card "Solo Play".
 * @param movie  The movie `selectgame2_eng`.
 * @param face   What it shall show.
 */
void giveFace(MovieData& movie,const Face& face){
    const std::string own=std::string("pc_")+face.place;
    auto& frames=clipWith(movie,"jf_s_tutorial").timeline;
    const auto slide=childOf(frames,"imc_solo_n_anim"),large=childOf(frames,"imc_solo"),
        little=childOf(symbol(movie,slide).timeline,"imc_solo_n");
    // The small card
    const auto smallPicture=atDepth(symbol(movie,little),1);
    auto card=emptyCard(movie.images[size_t(pictureOf(symbol(movie,smallPicture)))]);
    {
        Canvas on(card);
        on.write(face.name,23.5f,true,kPink,3,401,28.5f,true);
        on.limit(5,5,430,48);
        face.sign(on,87,29,76,17,255);
    }
    addPicture(movie,(own+"_n_dds").c_str(),std::move(card),-221,-29);
    auto copy=copyClip(symbol(movie,little),own+"_n",face.place);
    swap(copy,smallPicture,own+"_n_dds");
    add(movie,std::move(copy));
    copy=copyClip(symbol(movie,slide),own+"_n_anim",face.place);
    swap(copy,little,own+"_n");
    add(movie,std::move(copy));
    // The large card: name, sign, and what it says
    auto name=blank(170,45),sign=blank(168,128),text=blank(440,24),number=blank(40,20);
    Canvas(name).write(face.name,34,true,kPink,3.5f,166,19,true);
    {Canvas on(sign);face.sign(on,84,64,140,22,129);}
    Canvas(text).write(face.text,16.5f,false,kDark,2,437,11,true);
    Canvas(number).endless(20,10,26,7,255);
    addPicture(movie,(own+"_name").c_str(),std::move(name),-97,-19);
    addPicture(movie,(own+"_sign").c_str(),std::move(sign),-84,-64);
    addPicture(movie,(own+"_text").c_str(),std::move(text),-440,-12);
    addPicture(movie,(own+"_number").c_str(),std::move(number),-20,-10);
    const auto& from=symbol(movie,large);
    const auto songs=childOf(from.timeline,"imc_msc");
    Symbol says;                   // in the place of the number of songs
    says.id=own+"_msc";
    FrameDef only;
    only.commands={put(1,(own+"_text").c_str(),"",341,41)};
    if(face.endless){
        only.commands.push_back(put(2,(own+"_number").c_str(),"",345,0));
        only.commands.push_back(put(4,atDepth(symbol(movie,songs),4).c_str(),"",223,0));
    }
    only.actions={stop()};
    only.script=true;
    append(says.timeline,std::move(only));
    add(movie,std::move(says));
    copy=copyClip(from,own,face.place);
    swap(copy,songs,own+"_msc");
    swap(copy,atDepth(from,18),own+"_sign");
    swap(copy,atDepth(from,25),own+"_name");
    add(movie,std::move(copy));
    // The list keeps its frames, names and labels. Only the symbols are others.
    const auto oldLarge=childOf(frames,(std::string("imc_")+face.place).c_str()),
        oldSmall=childOf(frames,(std::string("imc_")+face.place+"_n_anim").c_str());
    for(auto& f:frames.frames)for(auto& c:f.commands){
        if(c.symbol==oldLarge)c.symbol=own;
        else if(c.symbol==oldSmall)c.symbol=own+"_n_anim";
    }
}
/** The card at the right was painted for Link Play, not for the options. */
bool linkPainted=false;
/**
 * Puts Free Play and the options in the places of the two cards that need other cabinets or an event.
 * @param movie  The movie `selectgame2_eng`.
 */
void addCards(MovieData& movie){
    giveFace(movie,{"local",L"Free Play",L"Play as many songs as you like, without time limits.",
        [](Canvas& on,float x,float y,float w,float band,int alpha){on.endless(x,y,w,band,alpha);},true});
    linkPainted=linkShown();
    if(linkPainted)giveFace(movie,{"event",L"Link Play",L"Play with friends: together, live, over the internet.",
        [](Canvas& on,float x,float y,float w,float,int alpha){on.linked(x,y,w*.3f,alpha);},false});
    else giveFace(movie,{"event",L"Options",L"Timing, volume, full screen, quick start.",
        [](Canvas& on,float x,float y,float w,float,int alpha){on.gear(x,y,w*.31f,alpha);},false});
}
/** Makes the picture of a shape transparent, or a part of it. */
void wipe(MovieData& movie,const std::string& shape,unsigned fromRow=0){
    auto& picture=movie.images[size_t(pictureOf(symbol(movie,shape)))];
    for(size_t i=size_t(fromRow)*picture.width*4+3;i<picture.bgra.size();i+=4)picture.bgra[i]=0;
}
/** Hides whatever a clip has under a name, in all of its frames. */
void hide(Symbol& clip,const char* name){
    std::set<int> depths;
    for(auto& f:clip.timeline.frames)for(auto& c:f.commands){
        if(!c.symbol.empty()){if(c.name==name)depths.insert(c.depth);else depths.erase(c.depth);}
        if(depths.contains(c.depth)&&(c.hasColor||!c.symbol.empty())){c.hasColor=true;c.color.mul[3]=0;}
    }
}
/** The clip that has an instance with this name. Throws if there is none. */
Symbol& clipAround(MovieData& movie,const char* name){
    for(auto& [id,s]:movie.symbols)if(s.kind==Symbol::ClipKind)for(auto& f:s.timeline.frames)for(auto& c:f.commands)
        if(c.name==name&&!c.symbol.empty())return s;
    throw std::runtime_error(std::string("No clip around ")+name);
}
/**
 * One half of the game's stick that moves to both sides: only the time in which it leans to one of them, and only the arrow there.
 * @param movie  The movie.
 * @param from   Name of the stick's symbol: the base, the knob, then the arrow at the right and that at the left. 120 frames, 60 for each side.
 * @param id     Name of the new symbol.
 * @param right  The side.
 */
void addHalfStick(MovieData& movie,const std::string& from,const char* id,bool right){
    constexpr int kHalf=60,kKnob=2,kRightArrow=3,kLeftArrow=4;
    const auto& whole=symbol(movie,from).timeline;
    const auto* second=whole.find(kHalf+1);
    if(whole.length!=2*kHalf||int(whole.frames.size())!=whole.length||!second)throw std::runtime_error("Another stick than expected");
    const auto knob=std::find_if(second->commands.begin(),second->commands.end(),[](auto& c){return c.depth==kKnob;});
    if(knob==second->commands.end())throw std::runtime_error("The stick has no knob");
    Symbol half;
    half.id=id;
    for(int n=1;n<=kHalf;++n){
        auto frame=*whole.find(n);                                     // the arrows do the same in both halves
        std::erase_if(frame.commands,[&](auto& c){return c.depth==(right?kLeftArrow:kRightArrow);});
        if(n==1&&right)for(auto& c:frame.commands)if(c.depth==kKnob)c.matrix=knob->matrix;
        append(half.timeline,std::move(frame));
    }
    add(movie,std::move(half));
}
/**
 * The guide at the bottom of the menus gets a layout with room for a fourth picture, "Back": both sticks, which lean apart again and again.
 *
 * All of it is the game's own: the word belongs to a guide that no screen of this edition uses, and the sticks are those of "Toggle setting".
 * @param movie  The movie `common_eng`.
 */
void addBackGuide(MovieData& movie){
    auto& texts=clipWith(movie,"jf_ctrl_tx14b").timeline;
    std::string word,stick;
    for(auto& c:frameAt(texts,"jf_ctrl_tx14").commands)if(c.depth==1)word=c.symbol;
    for(auto& c:frameAt(texts,"jf_ctrl_tx14b").commands)if(c.depth==2&&!c.symbol.empty())stick=c.symbol;
    if(word.empty()||stick.empty())throw std::runtime_error("No picture for the way back");
    addHalfStick(movie,stick,"pc_stick_left",false);
    addHalfStick(movie,stick,"pc_stick_right",true);
    constexpr float kStick=.74f;
    Symbol back;
    back.id="pc_ctrl_back";
    FrameDef one;
    one.commands={put(1,word.c_str(),"",-1,59),put(2,"pc_stick_left","",-27,0),put(3,"pc_stick_right","",27,0)};
    for(int i:{1,2})one.commands[size_t(i)].matrix.a=one.commands[size_t(i)].matrix.d=kStick;
    one.actions={stop()};
    one.script=true;
    append(back.timeline,std::move(one));
    add(movie,std::move(back));
    FrameDef four;
    four.labels={"jf_ctrl_pc_back"};
    Command box;                                                       // what the frame before has behind its pictures
    box.depth=1;box.remove=true;
    four.commands={box};
    const std::pair<int,int> places[]={{10,0},{6,1},{2,2}};           // depth of each picture, and its place from the left
    for(auto& [depth,n]:places){
        auto c=change(depth,guide::kFour[n]-guide::kMiddle,0,1);
        c.matrix.a=c.matrix.d=guide::kScale;
        four.commands.push_back(c);
    }
    auto last=put(14,"pc_ctrl_back","imc_ctrl_label4",guide::kFour[3]-guide::kMiddle,0);
    last.matrix.a=last.matrix.d=guide::kScale;
    four.commands.push_back(last);
    four.actions={stop()};
    four.script=true;
    append(clipWith(movie,"jf_ctrl_3").timeline,std::move(four));
}
/** What all menus share: no number of credits, which would always be "FREE PLAY", the name of our own card, and a guide for the way back. */
void cleanCommon(MovieData& movie){
    hide(clipAround(movie,"imc_foot_credit"),"imc_foot_credit");
    addBackGuide(movie);
}
/**
 * Repaints a text of a menu.
 * @param movie   The movie.
 * @param number  Index of its picture.
 * @param width   Width that the picture must have, to be sure that it is the right one.
 * @param height  Its height, in the same way.
 * @param lines   The new lines.
 */
void rewrite(MovieData& movie,size_t number,unsigned width,unsigned height,std::initializer_list<const wchar_t*> lines){
    auto& picture=movie.images.at(number);
    if(picture.width!=width||picture.height!=height)throw std::runtime_error("Another picture than expected");
    std::fill(picture.bgra.begin(),picture.bgra.end(),std::uint8_t(0));
    Canvas on(picture);
    float y=float(height)/2-11*float(lines.size()-1);
    for(auto* line:lines){on.centered(line,17.5f,kPurple,float(width)/2,y);y+=22;}
}
/**
 * The start screen: what it says about scanning a card, places in the ranking of the server, and the news that the first
 * game costs no coins.
 */
void cleanStart(MovieData& movie){
    rewrite(movie,59,282,44,{L"Your card is opened by itself.",L"Just a moment."});
    rewrite(movie,65,346,48,{L"To play as a guest without your card,",L"press a button."});
    rewrite(movie,43,390,64,{L"There is no card here yet.",L"Create your card now?"});
    rewrite(movie,73,378,28,{L"Play as a guest, without a card?"});
    rewrite(movie,40,252,22,{L"Play with this card?"});
    auto& reader=movie.images.at(60);
    if(reader.width!=378||reader.height!=178)throw std::runtime_error("Another picture of the reader");
    std::fill(reader.bgra.begin(),reader.bgra.end(),std::uint8_t(0));
    Canvas(reader).playerCard(378,178,150,true);
    for(size_t n:{61,62,63,64}){           // the cabinet's card, its glow, and the arrow to the reader
        auto& picture=movie.images.at(n);
        std::fill(picture.bgra.begin(),picture.bgra.end(),std::uint8_t(0));
    }
    auto& own=movie.images.at(31);
    if(own.width!=198||own.height!=126)throw std::runtime_error("Another picture of the card");
    std::fill(own.bgra.begin(),own.bgra.end(),std::uint8_t(0));
    Canvas(own).playerCard(198,126,190,false);
    auto& card=clipWith(movie,"jf_card_team_off");
    hide(card,"imc_card_rank_rkt_text");
    hide(card,"imc_card_rank_wld_text");
    wipe(movie,atDepth(card,1),78);
    auto& frame=frameAt(clipWith(movie,"jf_card_free_start").timeline,"jf_card_free_start");
    for(auto& c:frame.commands)if(c.depth==14&&!c.symbol.empty()){wipe(movie,c.symbol);return;}
    throw std::runtime_error("No text about coins");
}
/** The rewards: what the navigator says about coins. There is no official web site to spend them on. */
void cleanReward(MovieData& movie){
    const auto text=atDepth(symbol(movie,childOf(movie.root,"imc_navi")),1);
    wipe(movie,text);
    auto& picture=movie.images[size_t(pictureOf(symbol(movie,text)))];
    if(picture.width!=430||picture.height!=48)throw std::runtime_error("The text has another size");
    Canvas on(picture);
    on.write(L"You can buy items with your GC (in-game currency)",16.5f,false,kPurple,2,4,13,false);
    on.write(L"when you choose the difficulty of a song.",16.5f,false,kPurple,2,4,35,false);
}
/** The end of the game: the reminder to take the card along. */
void cleanEnd(MovieData& movie){
    auto& frame=frameAt(clipWith(movie,"jf_gmov_tx_on").timeline,"jf_gmov_tx_on");
    for(auto& c:frame.commands)if(!c.symbol.empty()){wipe(movie,c.symbol);return;}
    throw std::runtime_error("No reminder");
}
/**
 * Adds a clip that shows one of several pictures.
 * @param movie   The movie.
 * @param id      Name of the clip's symbol.
 * @param frames  Label and symbol of the picture for each frame. An empty symbol shows nothing.
 */
void addSwitch(MovieData& movie,const char* id,std::initializer_list<std::pair<const char*,const char*>> frames){
    Symbol out;
    out.id=id;
    for(auto& [label,picture]:frames){
        FrameDef f;
        f.labels={label};
        Command clear;
        clear.depth=1;clear.remove=true;
        if(*picture){f.commands={put(1,picture,"",0,0)};f.commands[0].replace=!out.timeline.frames.empty();}
        else if(!out.timeline.frames.empty())f.commands={clear};
        f.actions={stop()};
        f.script=true;
        append(out.timeline,std::move(f));
    }
    add(movie,std::move(out));
}
/**
 * Puts a new clip beside one that is there: it moves and fades with it.
 * @param clip    The clip around both.
 * @param like    Depth of the one that is there.
 * @param depth   Depth of the new one. Must be free.
 * @param symbol  What to put there.
 * @param name    Name of the instance.
 * @param x       How far it is to the right of the other one.
 * @param y       How far it is below the other one.
 */
void addBeside(Symbol& clip,int like,int depth,const char* symbol,const char* name,float x,float y){
    for(auto& f:clip.timeline.frames){
        const auto commands=f.commands;
        for(auto c:commands){
            if(c.depth==depth)throw std::runtime_error("The depth is taken in "+clip.id);
            if(c.depth!=like)continue;
            c.depth=depth;
            if(!c.symbol.empty()){c.symbol=symbol;c.name=name;}
            if(c.hasMatrix){c.matrix.tx+=x;c.matrix.ty+=y;}
            f.commands.push_back(std::move(c));
        }
    }
}
/**
 * Gives the folder with custom songs its picture, beside those of the arcade's folders: the covers of the first four songs.
 * @param movie  The movie `selectmusic2_eng`.
 */
void addOwnFolder(MovieData& movie){
    for(int n=0;;++n){                                                 // one clip for usual play and one for linked cabinets
        int at=0;
        const auto clip=std::find_if(movie.symbols.begin(),movie.symbols.end(),[&](auto& s){return s.second.kind==Symbol::ClipKind&&s.second.timeline.label("jf_jacket_anipop")&&at++==n;});
        if(clip==movie.symbols.end())break;
        auto frame=frameAt(clip->second.timeline,"jf_jacket_anipop");
        size_t song=0;
        for(auto& c:frame.commands)if(!c.symbol.empty()&&symbol(movie,c.symbol).kind==Symbol::ShapeKind){ // a row of four covers
            auto shape=symbol(movie,c.symbol);
            auto picture=movie.images.at(size_t(pictureOf(shape)));
            picture.bgra.assign(picture.bgra.size(),0);
            paintOwnCover(song,picture.bgra.data(),int(picture.width),int(picture.height));
            shape.id="pc_own_folder_"+std::to_string(n)+"_"+std::to_string(song++);
            shape.shape.parts[0].image=int(movie.images.size());
            movie.images.push_back(std::move(picture));
            c.symbol=shape.id;
            add(movie,std::move(shape));
        }
        frame.labels={"jf_jacket_pc_own"};
        append(movie.symbols.at(clip->first).timeline,std::move(frame));
    }
}
/**
 * Adds the hints about both sticks and the stars of favorites to the song list. All are hidden at first.
 * @param movie  The movie `selectmusic2_eng`.
 */
void addToSongList(MovieData& movie){
    std::pair<const char*,std::wstring> hints[]={{"pc_hint_favorite_dds",L"Sticks together: favorite. Esc or Start: menu."},
        {"pc_hint_both_dds",L"Sticks together: favorite. Apart: stop. Esc: menu."},{"pc_hint_stop_dds",L"Hold both sticks apart to stop. Esc: menu."}};
    const auto menu=shortcutName(shortcuts::MENU);
    if(!menu.empty()||!usualSign(shortcuts::FAVORITE)||!usualSign(shortcuts::STOP)){ // the player's own shortcuts, as many as there is room for
        const auto favorite=usualSign(shortcuts::FAVORITE)?L"Sticks together":shortcutName(shortcuts::FAVORITE),
            stop=usualSign(shortcuts::STOP)?usualSign(shortcuts::FAVORITE)?L"Apart":L"Sticks apart":shortcutName(shortcuts::STOP);
        const std::wstring parts[]={(menu.empty()?L"Esc":menu)+L": menu.",favorite.empty()?L"":favorite+L": favorite.",stop.empty()?L"":stop+L": stop."};
        const int which[][3]={{0,1,-1},{0,1,2},{0,2,-1}};
        for(int i=0;i<3;++i){
            auto& line=hints[i].second;
            line=parts[0];
            for(const int n:{which[i][1],which[i][2]})if(n>=0&&!parts[n].empty()&&line.size()+parts[n].size()<55)line+=L" "+parts[n];
        }
    }
    for(auto& [id,line]:hints){
        auto text=blank(420,24);
        Canvas(text).write(line.c_str(),17,false,kPurple,2,4,12,false);
        addPicture(movie,id,std::move(text),0,-12);
    }
    addSwitch(movie,"pc_hint",{{"jf_pc_hint_off",""},{"jf_pc_hint_favorite",hints[0].first},{"jf_pc_hint_both",hints[1].first},
                               {"jf_pc_hint_stop",hints[2].first}});
    addBeside(symbol(movie,childOf(movie.root,"imc_navi")),1,2,"pc_hint","imc_pc_hint",-167,10);
    // Two tabs that only the server can fill are left empty. The one of favorites shows its name instead of
    // "Unavailable", paler than when it can be opened.
    for(auto* label:{"jf_sort1_off","jf_sort2_off"}){
        auto& off=frameAt(clipWith(movie,label).timeline,label);
        for(auto& c:off.commands){c.symbol.clear();c.remove=true;c.replace=false;}
    }
    auto& tab=clipWith(movie,"jf_sort7_off");
    auto name=atDepth(tab,2);
    auto& off=frameAt(tab.timeline,"jf_sort7_off");
    for(auto& c:off.commands)if(c.depth==1){c.symbol=name;c.hasColor=true;c.color.mul[3]=.4f;}

    auto large=blank(52,52),little=blank(30,30);
    Canvas(large).star(26,27,20);
    Canvas(little).star(15,15.5f,11);
    addPicture(movie,"pc_favorite_dds",std::move(large),-26,-26);
    addPicture(movie,"pc_favorite_s_dds",std::move(little),-15,-15);
    addSwitch(movie,"pc_favorite",{{"jf_pc_favorite_off",""},{"jf_pc_favorite_on","pc_favorite_dds"}});
    addSwitch(movie,"pc_favorite_s",{{"jf_pc_favorite_off",""},{"jf_pc_favorite_on","pc_favorite_s_dds"}});
    // The panel of the focused song: beside the mark for a new song, in the free corner at the right.
    addBeside(symbol(movie,childOf(movie.root,"imc_focus")),76,77,"pc_favorite","imc_pc_favorite",413,45);
    // A row of the list: on its upper right corner.
    const auto row=movie.exports.find("mc_music_link");
    if(row==movie.exports.end())throw std::runtime_error("No row for a song");
    symbol(movie,row->second).timeline.frames.at(0).commands.push_back(put(20,"pc_favorite_s","imc_pc_favorite",520,16));
    if(hasOwnSongs())addOwnFolder(movie);
}
}
namespace {
/**
 * Adds the hint about the way back to the screen for difficulty and items. Hidden at first.
 * @param movie  The movie `selectmode2_eng`.
 */
void addToSettings(MovieData& movie){
    const auto own=shortcutName(shortcuts::MENU),stop=usualSign(shortcuts::STOP)?std::wstring():shortcutName(shortcuts::STOP); // the sticks have a picture
    auto text=blank(420,24);
    Canvas(text).write((L"Back to the songs: "+(own.empty()?L"Esc or Start":own)+(stop.empty()?L"":L" or "+stop)+L".").c_str(),17,false,kPurple,2,4,12,false);
    addPicture(movie,"pc_back_dds",std::move(text),0,-12);
    addSwitch(movie,"pc_back",{{"jf_pc_back_off",""},{"jf_pc_back_on","pc_back_dds"}});
    // Below the navigator's words. These stand at the origin of their clip, so there is no place to begin from.
    auto& navigator=symbol(movie,childOf(movie.root,"imc_navi"));
    addBeside(navigator,1,2,"pc_back","imc_pc_back",0,0);
    for(auto& f:navigator.timeline.frames)for(auto& c:f.commands)if(c.depth==2&&!c.symbol.empty()){
        if(c.hasMatrix)throw std::runtime_error("The navigator's words have a place");
        c.hasMatrix=true;c.matrix.tx=-183;c.matrix.ty=26;
    }
}
}
bool linkCard(){return linkPainted;}
bool freePlayOffered(){return offered;}
void addToMovie(const std::string& path,MovieData& movie){
    const std::pair<const char*,void(*)(MovieData&)> all[]={{"/selectgame2_eng.rvb",addCards},{"/selectmusic2_eng.rvb",addToSongList},{"/selectmode2_eng.rvb",addToSettings},
        {"/common_eng.rvb",cleanCommon},{"/start2_eng.rvb",cleanStart},{"/gameover_eng.rvb",cleanEnd},{"/reward2_eng.rvb",cleanReward}};
    const auto change=std::find_if(std::begin(all),std::end(all),[&](auto& a){return path.ends_with(a.first);});
    if(change==std::end(all))return;
    try{
        static ULONG_PTR gdi=[]{ULONG_PTR token=0;Gdiplus::GdiplusStartupInput in;Gdiplus::GdiplusStartup(&token,&in,nullptr);return token;}();
        if(!gdi)throw std::runtime_error("GDI+ does not start");
        MovieData changed=movie;                                       // all of it or nothing
        change->second(changed);
        // The text fields point into movie.fonts, also those of the copy, so the fonts stay.
        movie.images=std::move(changed.images);
        movie.root=std::move(changed.root);
        movie.symbols=std::move(changed.symbols);
        if(change->second==addCards)offered=true;
    }catch(const std::exception& e){flow::note("%s stays as it is: %s",path.c_str(),e.what());}
}
}
