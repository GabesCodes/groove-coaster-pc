/**
 * @file
 * The sides of the window, see `sides.hpp`.
 *
 * The main thread collects what there is to show (#Scene). When that has changed and stayed the same for a moment, the
 * thread draws it with GDI+ into two pictures (#Painted), and the window paints those.
 *
 * All sizes are in units of 1/1080 of the window's height, and shrink with a narrow side.
 */
#include "sides.hpp"
#include "flip.hpp"
#include "../../decomp/src/flow.h"
#include "../../decomp/src/selectmusic.h"
#include "../../decomp/src/soundtasks.h"
#include "courses.hpp"
#include "favorites.hpp"
#include "finder.hpp"
#include "hd.hpp"
#include "missions.hpp"
#include "paint.hpp"
#include "records.hpp"
#include "store.hpp"
#include "wide.hpp"
#include <condition_variable>
#include <iterator>
#include <mutex>
#include <objidl.h>
#include <thread>
namespace Gdiplus{using std::max;using std::min;}
#include <gdiplus.h>

namespace pc {
namespace {
constexpr int kRest=6,             ///< Frames for which the scene has to stay the same.
    kArt=196;                      ///< Width and height of a song's art.
constexpr float kColumn=520,       ///< Width of what is written on a side.
    kLeastScale=.42f;              ///< Below this nobody could read it, so there is only the background.
constexpr unsigned kColors[]={0xff6fd3ff,0xffffe27a,0xffff7a6b,0xffc08bff}; ///< The difficulties, as in the records.
/** A chart of the song. */
struct Line {
    bool there=false;              ///< There is such a chart.
    int level=0,                   ///< Its level.
        rank=0;                    ///< See Chart::rank.
    unsigned score=0,              ///< Best score.
        plays=0,                   ///< Times played.
        clears=0,                  ///< Times cleared.
        chains=0,                  ///< Times with a full chain.
        chain=0;                   ///< Longest chain.
    /** The same line. */
    bool operator==(const Line&)const=default;
};
/** Everything that the sides show. */
struct Scene {
    int width=0,                   ///< Width of the window.
        height=0;                  ///< Its height.
    int song=-1,                   ///< Song id, -1 for none.
        difficulty=-1;             ///< The chosen difficulty, -1 while there is none.
    std::wstring title,            ///< Title of the song.
        artist,                    ///< Its artist.
        tempo;                     ///< Its tempo.
    std::string art;               ///< The game's name of its picture.
    std::filesystem::path better;  ///< The jacket of an HD pack. Empty without one.
    unsigned betterSize=0;         ///< Its width and height.
    std::string betterFor;         ///< The mark of the sheet that it is made for, see hdMark().
    bool favorite=false;           ///< It is one.
    Line charts[4];                ///< Its charts.
    enum Who {NOBODY,GUEST,PLAYER} who=NOBODY; ///< Who plays.
    std::wstring name;             ///< The player's name.
    CourseView course;             ///< The course that runs.
    std::vector<MissionLine> missions; ///< The missions of the day.
    /** The same picture. */
    bool operator==(const Scene&)const=default;
};
/** The finished pictures. */
struct Painted {
    int width=0,                   ///< Width of the window they are for.
        height=0;                  ///< Its height, and theirs.
    int left=0,                    ///< Width of the left one.
        right=0;                   ///< Width of the right one.
    std::vector<unsigned> dots[2]; ///< The pixels, left and right.
    int number=0;                  ///< Counts the pictures.
};
std::mutex lock;                   ///< Protects the next five.
std::condition_variable wake;      ///< Wakes the thread.
Scene wanted;                      ///< What to draw next.
bool waiting=false,                ///< #wanted has not been drawn yet.
    ending=false;                  ///< The thread has to end.
Painted fresh;                     ///< New pictures. Empty when the main thread has taken them.
std::thread painter;               ///< Runs paintLoop().
Painted shown;                     ///< What the window shows. Main thread only, like the next ones.
Scene last,                        ///< The scene of the last frame.
    asked;                         ///< The one that was last given to the thread.
int same=0;                        ///< Frames for which #last has stayed the same.

/** The game's place in the window: as large as fits, in the middle. The same as `fitted()` in `screen.cpp`. */
RECT gamePlace(int w,int h){
    const int width=std::min(w,h*720/1280),height=std::min(h,w*1280/720);
    return {(w-width)/2,(h-height)/2,(w-width)/2+width,(h-height)/2+height};
}
/** Draws a side. */
class Board {
    Gdiplus::Bitmap room;          ///< Its pixels.
    Gdiplus::Graphics on;          ///< Draws into #room.
    Gdiplus::FontFamily latin,     ///< For letters.
        japanese;                  ///< For Japanese.
    float left=0,                  ///< Left edge of the column, in pixels.
        top=0,                     ///< Its upper edge.
        scale=1;                   ///< Pixels for a unit.
    /** A rectangle in pixels. */
    Gdiplus::RectF at(float x,float y,float w,float h)const{return {left+x*scale,top+y*scale,w*scale,h*scale};}
public:
    /** Draws into these pixels. */
    Board(std::vector<unsigned>& dots,int w,int h):room(w,h,w*4,PixelFormat32bppRGB,reinterpret_cast<BYTE*>(dots.data())),on(&room),
        latin(L"Segoe UI"),japanese(L"Yu Gothic UI"){
        on.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        on.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAlias);
        on.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
        on.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
        scale=std::min(float(h)/1080,float(w)/(kColumn+50));
        left=(float(w)-kColumn*scale)/2;
        top=float(h)/2;
    }
    /** Whether there is room to read anything. */
    bool readable()const{return scale>=kLeastScale;}
    /** Has the column begin so that `height` units are in the middle. */
    void center(float height){top=(float(room.GetHeight())-height*scale)/2;}
    /** The background: the song's art, very blurred and dark, or a plain color. */
    void background(Gdiplus::Bitmap* art){
        const float w=float(room.GetWidth()),h=float(room.GetHeight());
        if(art){
            Gdiplus::Bitmap tiny(12,12,PixelFormat32bppRGB);
            Gdiplus::Graphics g(&tiny);
            g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
            g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
            Gdiplus::ImageAttributes edge;
            edge.SetWrapMode(Gdiplus::WrapModeTileFlipXY);
            g.DrawImage(art,Gdiplus::Rect(0,0,12,12),0,0,int(art->GetWidth()),int(art->GetHeight()),Gdiplus::UnitPixel,&edge);
            const float side=std::max(w,h);                            // the middle of the art, without stretching it
            on.DrawImage(&tiny,Gdiplus::RectF((w-side)/2,(h-side)/2,side,side),0,0,12,12,Gdiplus::UnitPixel,&edge);
        }
        Gdiplus::LinearGradientBrush shade(Gdiplus::PointF(0,-1),Gdiplus::PointF(0,h+1),Gdiplus::Color(art?0xb0140c2cu:0xff1c1238u),
                                           Gdiplus::Color(art?0xd8080414u:0xff080414u));
        on.FillRectangle(&shade,-1.f,-1.f,w+2,h+2);
    }
    /** A rectangle with round corners. */
    void box(float x,float y,float w,float h,unsigned color,float radius=14,unsigned edge=0){
        const auto r=at(x,y,w,h);
        const float d=std::max(1.f,radius*2*scale);
        Gdiplus::GraphicsPath path;
        path.AddArc(r.X,r.Y,d,d,180,90);path.AddArc(r.X+r.Width-d,r.Y,d,d,270,90);
        path.AddArc(r.X+r.Width-d,r.Y+r.Height-d,d,d,0,90);path.AddArc(r.X,r.Y+r.Height-d,d,d,90,90);
        path.CloseFigure();
        Gdiplus::SolidBrush brush{Gdiplus::Color(color)};
        on.FillPath(&brush,&path);
        if(edge){Gdiplus::Pen pen(Gdiplus::Color(edge),2*scale);on.DrawPath(&pen,&path);}
    }
    /** The song's art. */
    void picture(Gdiplus::Bitmap* art,float x,float y,float size){
        Gdiplus::ImageAttributes edge;
        edge.SetWrapMode(Gdiplus::WrapModeTileFlipXY);
        on.DrawImage(art,at(x,y,size,size),0,0,float(art->GetWidth()),float(art->GetHeight()),Gdiplus::UnitPixel,&edge);
    }
    /** A text in one line, with an ellipsis when it is too long. `width` is the room for it. */
    void write(const std::wstring& text,float x,float y,float size,unsigned color,float width,Side side=SIDE_LEFT,bool bold=false){
        const bool far_=std::any_of(text.begin(),text.end(),[](wchar_t c){return c>=0x2e80;});
        const auto& family=far_&&japanese.IsAvailable()?japanese:latin;
        Gdiplus::StringFormat format(Gdiplus::StringFormat::GenericTypographic());
        format.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
        format.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
        format.SetAlignment(side==SIDE_LEFT?Gdiplus::StringAlignmentNear:side==SIDE_MIDDLE?Gdiplus::StringAlignmentCenter:Gdiplus::StringAlignmentFar);
        Gdiplus::Font font(family.IsAvailable()?&family:Gdiplus::FontFamily::GenericSansSerif(),size*scale,
                           bold?Gdiplus::FontStyleBold:Gdiplus::FontStyleRegular,Gdiplus::UnitPixel);
        Gdiplus::SolidBrush brush{Gdiplus::Color(color)};
        on.DrawString(text.c_str(),-1,&font,at(side==SIDE_LEFT?x:side==SIDE_RIGHT?x-width:x-width/2,y,width,size*1.5f),&format,&brush);
    }
};
/** Reads the art of a song. Empty when it cannot be used. */
std::unique_ptr<Gdiplus::Bitmap> readArt(const std::string& name){
    std::vector<char> file;
    unsigned head[32]{};
    if(name.empty()||!flow::hasFile(name.c_str())||!flow::readFile(name.c_str(),file)||file.size()<sizeof head)return {};
    memcpy(head,file.data(),sizeof head);
    const unsigned h=head[3],w=head[4];
    if(memcmp(file.data(),"DDS ",4)||head[22]!=32||head[23]!=0xff0000||w<kArt+1||h<kArt+1||w>4096||h>4096||file.size()<sizeof head+size_t(w)*h*4)return {};
    auto art=std::make_unique<Gdiplus::Bitmap>(kArt,kArt,PixelFormat32bppRGB);
    Gdiplus::BitmapData to{};
    const Gdiplus::Rect all(0,0,kArt,kArt);
    if(art->LockBits(&all,Gdiplus::ImageLockModeWrite,PixelFormat32bppRGB,&to)!=Gdiplus::Ok)return {};
    // The art is part SONG_ART of the sheet: 196 pixels from (1, 1) on.
    for(int y=0;y<kArt;++y)memcpy(static_cast<char*>(to.Scan0)+y*to.Stride,file.data()+sizeof head+(size_t(y+1)*w+1)*4,kArt*4);
    art->UnlockBits(&to);
    return art;
}
/** Reads the better jacket of an HD pack. Empty when there is none, or when it cannot be used. */
std::unique_ptr<Gdiplus::Bitmap> readBetter(const Scene& s){
    if(s.better.empty())return {};
    try{
        std::vector<char> sheet;
        unsigned head[32]{};
        if(!flow::readFile(s.art.c_str(),sheet)||sheet.size()<sizeof head)return {};
        memcpy(head,sheet.data(),sizeof head);
        if(head[4]>4096||head[3]>4096||sheet.size()<sizeof head+size_t(head[4])*head[3]*4||hdMark(sheet.data()+sizeof head,int(head[4]*4),head[4],head[3])!=s.betterFor)return {};
        const auto picture=HdReader().read(s.better,s.betterSize,s.betterSize);
        const int size=int(picture.width);
        auto art=std::make_unique<Gdiplus::Bitmap>(size,size,PixelFormat32bppRGB);
        Gdiplus::BitmapData to{};
        const Gdiplus::Rect all(0,0,size,size);
        if(art->LockBits(&all,Gdiplus::ImageLockModeWrite,PixelFormat32bppRGB,&to)!=Gdiplus::Ok)return {};
        for(int y=0;y<size;++y)memcpy(static_cast<char*>(to.Scan0)+y*to.Stride,&picture.dots[size_t(y)*picture.width],size_t(size)*4);
        art->UnlockBits(&to);
        return art;
    }catch(const std::exception&){return {};}
}
/** The left side: the song and its charts. */
void drawSong(Board& b,const Scene& s,Gdiplus::Bitmap* art){
    if(s.song<0)return;
    b.center(910);
    if(art)b.picture(art,70,0,380);
    b.write(s.title,260,404,40,PAINT_WHITE,520,SIDE_MIDDLE,true);
    b.write(s.artist,260,462,24,PAINT_SOFT,520,SIDE_MIDDLE);
    b.write((s.favorite?L"★ Favorite    ":L"")+(s.tempo.empty()?std::wstring():L"BPM "+s.tempo),260,s.artist.empty()?464.f:500.f,20,PAINT_YELLOW,520,SIDE_MIDDLE);
    float y=546;
    for(int d=0;d<4;++d){
        const auto& c=s.charts[d];
        if(!c.there)continue;
        const bool chosen=d==s.difficulty;
        b.box(0,y,520,80,chosen?0xd04a2a8c:0x90120a28,14,chosen?unsigned(PAINT_PINK):0);
        b.write(difficultyName(d),22,y+20,28,kColors[d],150,SIDE_LEFT,true);
        b.write(std::to_wstring(c.level),206,y+14,36,PAINT_WHITE,60,SIDE_RIGHT,true);
        if(s.who==Scene::PLAYER){
            b.write(c.plays?number(c.score):L"Not played",c.plays?400.f:500.f,y+21,c.plays?28.f:22.f,c.plays?PAINT_WHITE:PAINT_FAINT,180,SIDE_RIGHT);
            if(c.plays)b.write(rankName(c.rank),500,y+14,36,PAINT_YELLOW,90,SIDE_RIGHT,true);
        }
        y+=91;
    }
}
/** The right side: the best result, then the course or the missions. */
void drawPlayer(Board& b,const Scene& s){
    if(s.who==Scene::NOBODY)return;
    const Line* c=s.song>=0&&s.difficulty>=0?&s.charts[s.difficulty]:nullptr;
    const bool course=!s.course.name.empty();
    const int songs=int(s.course.songs.size());
    const float first=s.who==Scene::GUEST?150.f:c?300.f:0.f,
        second=course?170.f+float(songs)*74:s.missions.empty()?0.f:70.f+float(s.missions.size())*92;
    b.center(70+first+(second>0?40+second:0));
    b.write(s.who==Scene::GUEST?L"Guest":s.name,0,0,38,PAINT_WHITE,520,SIDE_LEFT,true);
    float y=70;
    if(s.who==Scene::GUEST){
        b.box(0,y,520,first,0xd0120a28,16,PAINT_YELLOW);
        b.write(L"You are playing without your card.",260,y+34,26,PAINT_YELLOW,490,SIDE_MIDDLE,true);
        b.write(L"Scores are not saved.",260,y+80,24,PAINT_WHITE,490,SIDE_MIDDLE);
    }else if(c){
        b.box(0,y,520,first,0x90120a28,16);
        b.write(L"Your best",24,y+16,24,PAINT_SOFT,220);
        b.write(std::wstring(difficultyName(s.difficulty))+L" "+std::to_wstring(c->level),496,y+16,24,kColors[s.difficulty],250,SIDE_RIGHT,true);
        if(!c->plays)b.write(L"Not played yet",260,y+122,30,PAINT_SOFT,480,SIDE_MIDDLE);
        else{
            b.write(number(c->score),24,y+56,64,PAINT_WHITE,360,SIDE_LEFT,true);
            b.write(rankName(c->rank),496,y+56,64,PAINT_YELLOW,130,SIDE_RIGHT,true);
            const std::pair<const wchar_t*,unsigned> parts[]={{L"Played",c->plays},{L"Cleared",c->clears},{L"Full chain",c->chains},{L"Longest chain",c->chain}};
            for(int i=0;i<int(std::size(parts));++i){
                const float x=i%2?272.f:24.f,row=y+168+float(i/2)*62;
                b.write(parts[i].first,x,row,20,PAINT_SOFT,150);
                b.write(number(parts[i].second),x+224,row-5,28,PAINT_WHITE,110,SIDE_RIGHT,true);
            }
        }
    }
    y+=first+(first>0?40:0);
    if(course){
        b.write(s.course.name,0,y,30,PAINT_PINK,370,SIDE_LEFT,true);
        b.write(s.course.finished<songs?std::to_wstring(s.course.finished+1)+L" of "+std::to_wstring(songs):L"Finished",520,y+4,26,PAINT_YELLOW,140,SIDE_RIGHT,true);
        y+=54;
        for(int i=0;i<songs;++i,y+=74){
            const auto& e=s.course.songs[size_t(i)];
            const bool now=i==s.course.finished,over=i<s.course.finished;
            b.box(0,y,520,66,now?0xd04a2a8c:0x90120a28,12,now?unsigned(PAINT_PINK):0);
            b.write(e.title,20,y+8,22,over||now?PAINT_WHITE:PAINT_SOFT,330,SIDE_LEFT,now);
            b.write(e.chart,20,y+36,17,PAINT_SOFT,330);
            if(over)b.write(number(e.score),500,y+17,25,PAINT_YELLOW,140,SIDE_RIGHT,true);
        }
        b.write(L"Total  "+number(s.course.total),0,y+12,28,PAINT_WHITE,280,SIDE_LEFT,true);
        b.write(s.course.best?L"Best  "+number(s.course.best):L"No best result yet",520,y+15,22,PAINT_SOFT,240,SIDE_RIGHT);
    }else if(!s.missions.empty()){
        b.write(L"Missions of today",0,y,30,PAINT_PINK,520,SIDE_LEFT,true);
        y+=54;
        for(auto& m:s.missions){
            const bool done=m.have>=m.amount;
            b.box(0,y,520,82,0x90120a28,12);
            b.write(m.text,20,y+10,21,done?PAINT_SOFT:PAINT_WHITE,480);
            b.box(20,y+54,350,12,0xff2a1d50,6);
            const float part=m.amount>0?std::clamp(float(m.have)/float(m.amount),0.f,1.f):0;
            if(part>0)b.box(20,y+54,std::max(12.f,350*part),12,done?PAINT_YELLOW:PAINT_PINK,6);
            b.write(done?L"Done":number(unsigned(m.have))+L" / "+number(unsigned(m.amount)),500,y+44,20,done?PAINT_YELLOW:PAINT_SOFT,120,SIDE_RIGHT,done);
            y+=92;
        }
    }
}
/** Draws a scene. */
Painted paint(const Scene& s){
    Painted p{s.width,s.height};
    const RECT game=gamePlace(s.width,s.height);
    p.left=int(game.left);p.right=s.width-int(game.right);
    auto art=readBetter(s);
    if(!art)art=readArt(s.art);
    for(int side=0;side<2;++side){
        const int w=side?p.right:p.left;
        p.dots[side].resize(size_t(w)*s.height);
        Board b(p.dots[side],w,s.height);
        b.background(art.get());
        if(!b.readable())continue;
        if(side)drawPlayer(b,s);
        else drawSong(b,s,art.get());
    }
    return p;
}
/** The thread: draws the last scene that was asked for. */
void paintLoop(){
    SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_LOWEST);
    std::unique_lock l(lock);
    for(;;){
        wake.wait(l,[]{return ending||waiting;});
        if(ending)return;
        const Scene s=wanted;
        waiting=false;
        l.unlock();
        auto p=paint(s);
        l.lock();
        static int count=0;
        p.number=++count;
        if(!waiting)fresh=std::move(p);
    }
}
/** Size of the window's inside. For tests `sides.width` and `sides.height` take its place. */
SIZE inside(){
    RECT r{};
    if(const int w=setting("sides.width",0))return {w,std::max(1,setting("sides.height",1080))};
    if(!flow::noPicture&&!IsIconic(flow::window))GetClientRect(flow::window,&r);
    return {r.right,r.bottom};
}
/** Whether a side is wide enough to draw on it. */
bool wide(SIZE size){return size.cy>=200&&gamePlace(size.cx,size.cy).left>=24;}
/** Collects what the sides show now, for a window of this size. */
Scene look(SIZE size){
    Scene s;
    s.width=size.cx;s.height=size.cy;
    const bool list=flow::hasTask("CSelectMusicTask"),chosen=flow::hasTask("CDifficultyTask")||flow::hasTask("CGameMainTask");
    if(!flow::hasTask("CGameTask"))return s;                           // title and start screen
    auto* card=CurrentSession();
    s.who=canMark()?Scene::PLAYER:Scene::GUEST;
    if(s.who==Scene::PLAYER)MultiByteToWideChar(CP_UTF8,0,card->card.name,-1,s.name.assign(32,0).data(),32);
    s.name.resize(wcslen(s.name.c_str()));
    s.missions=missionLines();
    s.course=courseView();
    if(chosen){s.song=Options()->stageId;s.difficulty=Options()->difficulty;}
    else if(list&&StageBgmTask()){const auto* t=StageBgmTask();s.song=t->next!=-1?t->next:t->song;}
    const auto* song=s.song>=0&&s.song<=Avatars()->lastSong?Avatars()->Song(s.song):nullptr;
    if(!song||song->kind==3||s.difficulty>3){s.song=s.difficulty=-1;return s;}
    s.title=gameText(song->title);
    s.artist=gameText(song->artist);
    s.tempo=gameText(song->tempo);
    s.art=std::string("data/stage/2d/")+song->art+"_menu.dds";
    unsigned width=0,height=0;
    s.better=hdFile(s.art,{1,1,kArt,kArt},width,height,s.betterFor);
    if(width==height)s.betterSize=width;else s.better.clear();
    s.favorite=isFavorite(s.song);
    for(int d=0;d<4;++d){
        if(!chartThere(s.song,d))continue;
        auto& c=s.charts[d];
        c.there=true;
        c.level=std::clamp(song->level[d],1,15);
        if(s.who!=Scene::PLAYER)continue;
        const auto r=readChart(s.song,d);
        c.rank=r.rank;c.score=r.score;c.plays=r.plays;c.clears=r.clears;c.chains=r.fullChains;c.chain=r.chain;
    }
    if(s.difficulty>=0&&!s.charts[s.difficulty].there)s.difficulty=-1;
    return s;
}
/** Paints into a device context of the window's size. */
void paintInto(HDC dc){
    BITMAPINFO info{};
    info.bmiHeader={sizeof info.bmiHeader,0,-shown.height,1,32,BI_RGB};
    const RECT game=gamePlace(shown.width,shown.height);
    for(int side=0;side<2;++side){
        const int w=side?shown.right:shown.left;
        info.bmiHeader.biWidth=w;
        SetDIBitsToDevice(dc,side?int(game.right):0,0,DWORD(w),DWORD(shown.height),0,0,0,UINT(shown.height),shown.dots[side].data(),&info,DIB_RGB_COLORS);
    }
    const RECT bars[]={{game.left,0,game.right,game.top},{game.left,game.bottom,game.right,shown.height}};
    for(auto& r:bars)if(r.bottom>r.top)FillRect(dc,&r,HBRUSH(GetStockObject(BLACK_BRUSH)));
}
/** For tests: paints into a grey picture in the place of the window, and saves it as `sides-<n>.bmp` beside the card. */
void saveForTest(){
    static int n=0;
    const HDC dc=CreateCompatibleDC(nullptr);
    BITMAPINFO info{};
    info.bmiHeader={sizeof info.bmiHeader,shown.width,-shown.height,1,32,BI_RGB};
    void* dots=nullptr;
    const HBITMAP picture=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&dots,nullptr,0);
    if(picture){
        const auto old=SelectObject(dc,picture);
        std::fill_n(static_cast<unsigned*>(dots),size_t(shown.width)*shown.height,0x808080u);
        paintInto(dc);
        GdiFlush();
        const DWORD size=DWORD(shown.width*shown.height*4);
        const BITMAPFILEHEADER head{0x4d42,DWORD(sizeof head+sizeof info.bmiHeader+size),0,0,DWORD(sizeof head+sizeof info.bmiHeader)};
        const std::wstring card=flow::savePath();
        const auto path=card.substr(0,card.find_last_of(L"\\/")+1)+L"sides-"+std::to_wstring(++n)+L".bmp";
        if(FILE* out=_wfopen(path.c_str(),L"wb")){
            fwrite(&head,sizeof head,1,out);fwrite(&info.bmiHeader,sizeof info.bmiHeader,1,out);fwrite(dots,size,1,out);
            fclose(out);
        }
        SelectObject(dc,old);
        DeleteObject(picture);
    }
    DeleteDC(dc);
    flow::note("Sides: picture %d, song %d, difficulty %d, %s, course song %d of %d, %d missions",n,asked.song,asked.difficulty,
               asked.who==Scene::PLAYER?"card":asked.who==Scene::GUEST?"guest":"nobody",asked.course.finished,int(asked.course.songs.size()),int(asked.missions.size()));
}
}
bool sidesOn(){return setting("window.sides",1)!=0;}
void showSides(bool on){
    set("window.sides",on);
    last=asked=Scene();
    shown=Painted();
    {std::lock_guard l(lock);waiting=false;fresh=Painted();}
    if(flow::window)InvalidateRect(flow::window,nullptr,FALSE);
}
void watchSides(){
    if(!sidesOn()||wideNow())return;   // the wide picture covers them
    bool arrived=false;
    {
        std::lock_guard l(lock);
        if(fresh.width){shown=std::move(fresh);fresh=Painted();arrived=true;}
    }
    const SIZE size=inside();
    if(arrived){
        if(setting("sides.width",0))saveForTest();
        else InvalidateRect(flow::window,nullptr,FALSE);
    }
    if(!wide(size)){last=asked=Scene();return;}
    const bool resized=size.cx!=last.width||size.cy!=last.height;
    // The result of a song must not be told before its own screen does. And a running song needs no look at the card.
    const bool frozen=!resized&&(flow::hasTask("CResultTask")||(flow::hasTask("CGameMainTask")&&same>kRest));
    if(frozen)return;
    Scene now;
    if(resized&&flow::hasTask("CResultTask")){now=last;now.width=size.cx;now.height=size.cy;}
    else now=look(size);
    if(!(now==last)){last=std::move(now);same=0;return;}
    if(++same!=kRest||last==asked)return;
    asked=last;
    {std::lock_guard l(lock);wanted=asked;waiting=true;}
    if(!painter.joinable())painter=std::thread(paintLoop);
    wake.notify_one();
    if(setting("sides.width",0))for(bool there=false;!there;Sleep(1)){  // a test must not run away from the thread
        std::lock_guard l(lock);
        there=fresh.width!=0;
    }
}
bool paintSides(HWND window){
    RECT r{};
    GetClientRect(window,&r);
    if(flipRuns()||wideNow()){ValidateRect(window,nullptr);return true;} // the pictures cover the whole window
    if(!sidesOn()||!shown.width||r.right!=shown.width||r.bottom!=shown.height)return false;
    PAINTSTRUCT p;
    paintInto(BeginPaint(window,&p));
    EndPaint(window,&p);
    return true;
}
const unsigned* sidePixels(int side,int& width,int& height,int& number){
    RECT r{};
    GetClientRect(flow::window,&r);
    if(!sidesOn()||wideNow()||!shown.width||r.right!=shown.width||r.bottom!=shown.height)return nullptr;
    width=side?shown.right:shown.left;height=shown.height;number=shown.number;
    return shown.dots[side].data();
}
void closeSides(){
    {std::lock_guard l(lock);ending=true;}
    wake.notify_all();
    if(painter.joinable())painter.join();
}
}
