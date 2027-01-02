/**
 * @file
 * Custom songs, see `ownsongs.hpp`.
 */
#include "../flow/flow.hpp"
#include "../../decomp/src/model.h"
#include "../../decomp/src/session.h"
#include "../../decomp/src/tune.h"
#include <gdiplus.h>
#include <array>
#include <atomic>
#include <chrono>
#include <cstring>
#include <fstream>
#include <mutex>
#include <set>
#include <thread>
#include "../custom/package.hpp"
#include "../custom/sound.hpp"
#include "live.hpp"
#include "ownsongs.hpp"
#include "store.hpp"

namespace pc {
namespace {
namespace fs=std::filesystem;
constexpr int kFirst=2000,             ///< Lowest number of a custom song.
    kMost=2000;                        ///< Most custom songs at a time.
/** A song that passed the check. */
struct Song {
    fs::path file;                     ///< Its file.
    HANDLE held=INVALID_HANDLE_VALUE;  ///< Keeps others from changing it while the game runs.
    custom::About about;               ///< What it says about itself.
    bool there[4]{},                   ///< Which difficulties it has.
        title=false;                   ///< It brings its own picture for the beginning of the song, `title.png`.
    unsigned sums[4]{};                ///< Chart::sum of each difficulty.
    double length=0;                   ///< Seconds of its longest chart.
    std::string music,                 ///< Name of the music in the file.
        cover;                         ///< Name of the cover in the file. Empty without one.
};
/** Whether the game has a model or a motion. Remembers the answers. From any thread. */
bool hasModel(const std::string& name){
    static std::mutex lock;
    static std::map<std::string,bool> known;
    {std::lock_guard l(lock);if(const auto it=known.find(name);it!=known.end())return it->second;}
    const bool there=flow::hasFile(("data/model/"+name).c_str());
    std::lock_guard l(lock);
    return known[name]=there;
}
/** Opens and checks a song. Throws custom::Refused. */
Song open(const fs::path& file){
    Song s;
    s.file=file;
    if(!living())s.held=CreateFileW(file.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
    if(!living()&&s.held==INVALID_HANDLE_VALUE)custom::refuse("the file cannot be opened");
    try{
        custom::Package p(file);
        s.about=custom::about(p);
        for(const char* name:custom::kMusic)if(s.music.empty()&&p.has(name))s.music=name;
        if(s.music.empty())custom::refuse("the music is missing");
        for(const char* name:{"cover.png","cover.jpg"})if(s.cover.empty()&&p.has(name))s.cover=name;
        s.title=p.has("title.png");
        for(int i=0;i<4;++i){
            if(!p.has(std::string(custom::kLevels[i])+".dat")){
                if(i<3)custom::refuse(std::string(custom::kLevels[i])+": the chart is missing");
                continue;
            }
            if(!s.about.levels[i])custom::refuse(std::string("song.json has no level for: ")+custom::kLevels[i]);
            const auto l=custom::level(p,i,hasModel);
            s.there[i]=true;s.sums[i]=l.found.sum;s.length=std::max(s.length,l.found.duration);
        }
    }catch(...){if(s.held!=INVALID_HANDLE_VALUE)CloseHandle(s.held);throw;}
    return s;
}
/** All custom songs, read once. */
struct All {
    std::vector<Song> songs;           ///< Those that can be played.
    /** Looks through the folder with several threads. */
    All(){
        wchar_t path[MAX_PATH]{};
        fs::path folder;
        if(GetEnvironmentVariableW(L"GC_CUSTOM_DIR",path,MAX_PATH))folder=path;
        else{GetModuleFileNameW(nullptr,path,MAX_PATH);folder=fs::path(path).parent_path()/L"CustomSongs";}
        std::error_code e;
        std::vector<fs::path> files;
        for(auto& f:fs::directory_iterator(folder,e))
            if(_wcsicmp(f.path().extension().c_str(),L".gcsong")==0&&f.is_regular_file(e)&&int(files.size())<kMost)files.push_back(f.path());
        if(files.empty())return;
        const auto began=std::chrono::steady_clock::now();
        std::sort(files.begin(),files.end());
        std::vector<Song> found(files.size());
        std::vector<std::string> faults(files.size());
        std::atomic<size_t> next=0;
        const auto work=[&]{
            for(size_t i;(i=next++)<files.size();){
                try{found[i]=open(files[i]);}
                catch(const custom::Refused& r){faults[i]=r.why;}
                catch(const std::exception& x){faults[i]=x.what();}
            }
        };
        std::vector<std::thread> threads;
        for(unsigned i=1;i<std::clamp(std::thread::hardware_concurrency(),1u,8u)&&i<files.size();++i)threads.emplace_back(work);
        work();
        for(auto& t:threads)t.join();
        std::set<std::string> ids;
        for(size_t i=0;i<files.size();++i){
            if(faults[i].empty()&&!ids.insert(found[i].about.id).second){faults[i]="the same song is there twice";CloseHandle(found[i].held);}
            const auto name=files[i].filename().u8string();
            if(faults[i].empty())songs.push_back(std::move(found[i]));
            else flow::note("Custom song %s is left out: %s",reinterpret_cast<const char*>(name.c_str()),faults[i].c_str());
        }
        flow::note("Custom songs: %u of %u, checked in %.0f ms",unsigned(songs.size()),unsigned(files.size()),
                   std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-began).count());
    }
};
/** All custom songs. Read by the first caller. */
const All& all(){static const All one;return one;}
int first=0,                           ///< Number of the first custom song, 0 before the list was read.
    gameLast=0;                        ///< Highest number of the game's own songs.

// ---- Files that the game asks for
/** What a name means. */
struct Wanted {
    enum Kind {NONE,CHART,MORE,MUSIC,HITS,MENU,START,FOLDER} kind=NONE; ///< Which file of the song.
    size_t song=0;                     ///< Which song.
    int level=0;                       ///< Which difficulty, for charts and sound.
};
/** Takes a name apart: `data/stage/gcs_0012_2.dat` and so on. */
Wanted wantedBy(const char* name){
    std::string n=name;
    for(char& c:n)c=c=='\\'?'/':char(std::tolower(static_cast<unsigned char>(c)));
    if(n==kOwnFolderName){Wanted w;w.kind=Wanted::FOLDER;return w;}
    if(!n.starts_with("data/stage/"))return {};
    n.erase(0,11);
    Wanted w;
    const bool sound=n.starts_with("sound/"),picture=n.starts_with("2d/");
    n.erase(0,sound?6:picture?3:0);
    if(!n.starts_with(kOwnMark)||n.size()<9)return {};
    size_t song=0;
    for(int i=4;i<8;++i){if(n[size_t(i)]<'0'||n[size_t(i)]>'9')return {};song=song*10+size_t(n[size_t(i)]-'0');}
    if(song>=all().songs.size()||n[8]!='_')return {};
    w.song=song;
    n.erase(0,9);
    if(picture){w.kind=n=="menu.dds"?Wanted::MENU:n=="start.dds"?Wanted::START:Wanted::NONE;return w;}
    if(n.empty()||n[0]<'0'||n[0]>'3'||!all().songs[song].there[n[0]-'0'])return {};
    w.level=n[0]-'0';
    n.erase(0,1);
    if(sound)w.kind=n=="_bgm.wav"?Wanted::MUSIC:n=="_shot.wav"?Wanted::HITS:Wanted::NONE;
    else w.kind=n==".dat"?Wanted::CHART:n=="_ext.dat"?Wanted::MORE:Wanted::NONE;
    return w;
}
/** Text from UTF-8. */
std::wstring wide(const std::string& s){
    std::wstring w(s.size(),0);
    w.resize(size_t(MultiByteToWideChar(CP_UTF8,0,s.data(),int(s.size()),w.data(),int(w.size()))));
    return w;
}
/** The two tracks of a difficulty. The music of the last song stays decoded, because the game asks for one track after the other. */
std::vector<char> track(const Song& s,int level,bool hits){
    static std::mutex lock;
    static const Song* song=nullptr;
    static int made=-1;
    static custom::Samples music,rest,part;
    std::lock_guard l(lock);
    if(song!=&s||made!=level){
        custom::Package p(s.file);
        if(song!=&s){
            song=nullptr;music.clear();
            music=custom::music(s.music,custom::bytesOf(p.read(s.music,100u<<20)));
            music.resize(std::max(music.size(),size_t(s.length*custom::kRate+1)*2),0); // silence up to the end of the chart
            song=&s;
        }
        made=-1;
        const auto chart=custom::level(p,level,hasModel);
        rest=music;
        part=custom::takeHits(rest,chart.found.hits,s.about.hitPart);
        made=level;
    }
    return custom::waveFile(hits?part:rest);
}
// ---- Pictures
using namespace Gdiplus;
using Ink=Gdiplus::Color;               ///< Alpha, red, green, blue. The game has a Color of its own.
/** Starts GDI+ once. */
void needPaint(){static ULONG_PTR token=[]{ULONG_PTR t=0;GdiplusStartupInput in;GdiplusStartup(&t,&in,nullptr);return t;}();(void)token;}
/** A picture from bytes. Empty when it cannot be read, or is far too large. */
std::unique_ptr<Bitmap> picture(const std::string& bytes){
    Microsoft::WRL::ComPtr<IStream> stream;
    stream.Attach(SHCreateMemStream(reinterpret_cast<const BYTE*>(bytes.data()),UINT(bytes.size())));
    if(!stream)return {};
    Bitmap from(stream.Get());
    const UINT w=from.GetWidth(),h=from.GetHeight();
    if(from.GetLastStatus()!=Ok||!w||!h||w>4096||h>4096)return {};
    auto out=std::make_unique<Bitmap>(int(w),int(h),PixelFormat32bppARGB); // a copy, because the other one needs the stream
    Graphics g(out.get());
    g.SetInterpolationMode(InterpolationModeNearestNeighbor);
    g.DrawImage(&from,Rect(0,0,int(w),int(h)),0,0,int(w),int(h),UnitPixel);
    return out;
}
/** A picture as a file of the game: 32 bits for a pixel, blue first. */
std::vector<char> sheet(Bitmap& b){
    const int w=int(b.GetWidth()),h=int(b.GetHeight());
    const unsigned head[32]={0x20534444,124,0x81007,unsigned(h),unsigned(w),unsigned(w*h*4),0,0,0,0,0,0,0,0,0,0,0,0,0,32,0x41,0,32,0xFF0000,0xFF00,0xFF,0xFF000000,0x1000,0,0,0,0};
    std::vector<char> out(sizeof head+size_t(w*h)*4);
    memcpy(out.data(),head,sizeof head);
    BitmapData d;
    Rect r(0,0,w,h);
    if(b.LockBits(&r,ImageLockModeRead,PixelFormat32bppARGB,&d)!=Ok)return {};
    for(int y=0;y<h;++y)memcpy(&out[sizeof head+size_t(y*w)*4],static_cast<char*>(d.Scan0)+y*d.Stride,size_t(w)*4);
    b.UnlockBits(&d);
    return out;
}
/** Writes a line, smaller when it would not fit. Returns its height. */
float line(Graphics& g,const std::wstring& text,const wchar_t* font,int style,float size,RectF box,Ink color,Ink edge,float thick,bool middle){
    FontFamily wished(font),usual(L"Segoe UI");
    const auto& family=wished.IsAvailable()?wished:usual;
    GraphicsPath path(FillModeWinding);                                // letters of this font are made of strokes that lie over each other
    StringFormat form(StringFormat::GenericTypographic());
    form.SetFormatFlags(form.GetFormatFlags()|StringFormatFlagsNoWrap);
    path.AddString(text.c_str(),-1,&family,style,size,PointF(0,0),&form);
    RectF b;
    path.GetBounds(&b);
    if(b.Width<=0)return 0;
    const float by=std::min(1.f,std::min((box.Width-2*thick)/b.Width,(box.Height-2*thick)/b.Height));
    Gdiplus::Matrix m;
    m.Translate(middle?box.X+(box.Width-b.Width*by)/2:box.X+thick,box.Y+(box.Height-b.Height*by)/2);
    m.Scale(by,by);m.Translate(-b.X,-b.Y);
    path.Transform(&m);
    if(thick>0){Pen pen(edge,thick*2);pen.SetLineJoin(LineJoinRound);g.DrawPath(&pen,&path);}
    SolidBrush brush(color);
    g.FillPath(&brush,&path);
    return b.Height*by;
}
/** Prepares a picture for drawing. */
void good(Graphics& g){g.SetSmoothingMode(SmoothingModeAntiAlias);g.SetInterpolationMode(InterpolationModeHighQualityBicubic);g.SetPixelOffsetMode(PixelOffsetModeHalf);}
/** The sheet for the song list, see `songParts` in `decomp/src/selectmusic.cpp`: the cover in three sizes, title and artist. */
std::vector<char> menuSheet(const Song& s){
    needPaint();
    std::unique_ptr<Bitmap> cover;
    if(!s.cover.empty())try{cover=picture(custom::Package(s.file).read(s.cover,12u<<20));}catch(const custom::Refused&){}
    Bitmap out(512,256,PixelFormat32bppARGB);
    Graphics g(&out);
    good(g);
    g.Clear(Ink(0,255,255,255));
    for(const auto& [size,x,y]:{std::array{196,1,1},{48,416,200},{32,376,208}}){
        const Rect to(x,y,size,size);
        if(cover){
            const int w=int(cover->GetWidth()),h=int(cover->GetHeight()),n=std::min(w,h);
            ImageAttributes edge;
            edge.SetWrapMode(WrapModeTileFlipXY);
            g.DrawImage(cover.get(),to,(w-n)/2,(h-n)/2,n,n,UnitPixel,&edge);
        }else{
            LinearGradientBrush b(to,Ink(255,60,30,110),Ink(255,200,60,140),LinearGradientModeForwardDiagonal);
            g.FillRectangle(&b,to);
            if(size>100)line(g,wide(s.about.title),L"Segoe UI",FontStyleBold,40,RectF(float(x+12),float(y+60),float(size-24),70),Ink(255,255,255,255),Ink(0,0,0,0),0,true);
        }
    }
    const auto title=wide(s.about.title),artist=wide(s.about.artist);
    const Ink pink(255,255,90,160),white(255,255,255,255),dark(255,53,43,43);
    line(g,title,L"Bahnschrift",FontStyleBold,23,RectF(4,197,366,34),pink,white,2,false);
    line(g,title,L"Bahnschrift",FontStyleBold,23,RectF(198,0,314,34),pink,white,2,true);
    line(g,artist,L"Bahnschrift",FontStyleRegular,16,RectF(4,232,366,24),dark,white,1,false);
    return sheet(out);
}
/** Draws the cover of a song, or its title on colors when it has none. */
void drawCover(Graphics& g,const Song& s,Rect to){
    std::unique_ptr<Bitmap> cover;
    if(!s.cover.empty())try{cover=picture(custom::Package(s.file).read(s.cover,12u<<20));}catch(const custom::Refused&){}
    if(cover){
        const int w=int(cover->GetWidth()),h=int(cover->GetHeight()),n=std::min(w,h);
        ImageAttributes edge;
        edge.SetWrapMode(WrapModeTileFlipXY);
        g.DrawImage(cover.get(),to,(w-n)/2,(h-n)/2,n,n,UnitPixel,&edge);
        return;
    }
    LinearGradientBrush b(to,Ink(255,60,30,110),Ink(255,200,60,140),LinearGradientModeForwardDiagonal);
    g.FillRectangle(&b,to);
    line(g,wide(s.about.title),L"Segoe UI",FontStyleBold,40,RectF(to.X+to.Width*.06f,to.Y+to.Height*.3f,to.Width*.88f,to.Height*.36f),Ink(255,255,255,255),Ink(0,0,0,0),0,true);
}
/** The sheet for the beginning of the song: the title in large letters, and the artist. */
std::vector<char> startSheet(const Song& s){
    needPaint();
    if(s.title)try{
        if(const auto own=picture(custom::Package(s.file).read("title.png",4u<<20));own&&own->GetWidth()==1024&&own->GetHeight()==256)return sheet(*own);
    }catch(const custom::Refused&){}
    Bitmap out(1024,256,PixelFormat32bppARGB);
    Graphics g(&out);
    good(g);
    g.Clear(Ink(0,255,255,255));
    const Ink white(255,255,255,255);
    line(g,wide(s.about.title),L"Bahnschrift Light",FontStyleRegular,84,RectF(20,62,600,86),white,white,0,true);
    SolidBrush half(Ink(150,255,255,255));
    g.FillRectangle(&half,20,160,600,2);
    line(g,wide(s.about.artist),L"Bahnschrift Light",FontStyleRegular,34,RectF(20,172,600,40),white,white,0,true);
    return sheet(out);
}
/** The name of the folder in the song list, like those of the game: white letters with serifs and a dark edge below. */
std::vector<char> folderSheet(){
    needPaint();
    Bitmap out(256,32,PixelFormat32bppARGB);
    Graphics g(&out);
    good(g);
    g.Clear(Ink(0,255,255,255));
    const FontFamily wished(L"Century");
    const wchar_t* font=wished.IsAvailable()?L"Century":L"Cambria";
    for(const float by:{1.5f,.8f})line(g,L"Custom songs",font,FontStyleBold,22,RectF(8+by,4+by,240,24),Ink(110,60,50,70),Ink(0,0,0,0),0,true);
    line(g,L"Custom songs",font,FontStyleBold,22,RectF(8,4,240,24),Ink(255,255,255,255),Ink(0,0,0,0),0,true);
    return sheet(out);
}
// ---- The list of songs
/** Adds numbers, the higher byte first. */
void number(std::vector<char>& out,unsigned v,int bytes=4){for(;bytes--;)out.push_back(char(v>>(8*bytes)));}
/** Adds a text with its length in front, cut between two letters when it is too long. */
void text(std::vector<char>& out,std::string s){
    size_t n=std::min<size_t>(s.size(),250);
    while(n<s.size()&&n&&(s[n]&0xC0)==0x80)--n;
    out.push_back(char(n));
    out.insert(out.end(),s.begin(),s.begin()+ptrdiff_t(n));
}
/** The fields of a row in `stage_param.dat`: `i` 4 bytes, `b` 1 byte, `s` a text with its length in one byte. */
constexpr char kRow[]="i" "sssss" "b" "s" "bbbb" "s" "bbbb" "bbbb" "iii" "bb" "s" "ssss" "ssss" "ssss" "s" "i" "bb" "s" "b";
/** The row of a song. */
void addRow(std::vector<char>& out,const Song& s,size_t n){
    char name[16];
    sprintf_s(name,"%s%04u",kOwnMark,unsigned(n));
    const auto& a=s.about;
    const auto bytes=[&](auto f){for(int i=0;i<4;++i)out.push_back(char(f(i)));};
    std::string sort;                                                  // the list is sorted by small letters and digits
    for(unsigned char c:a.title)if(std::isalnum(c)&&c<128)sort+=char(std::tolower(c));
    if(sort.empty())sort="z";
    char time[16];
    sprintf_s(time,"%d:%02d",int(s.length+.5)/60,int(s.length+.5)%60);
    number(out,unsigned(first)+unsigned(n));
    text(out,a.title);text(out,name);text(out,a.artist);text(out,"");text(out,sort);
    out.push_back(char(a.genre));text(out,time);
    bytes([&](int i){return s.there[i]?a.levels[i]:0;});
    text(out,a.tempo);
    bytes([&](int){return a.volume;});bytes([&](int){return a.volume;});
    number(out,0);number(out,unsigned(a.previewFrom));number(out,unsigned(a.previewTo));
    out.push_back(11);out.push_back(0);                                // the look of the notes that most songs of the game have
    text(out,std::string(name)+"_");
    for(int k=0;k<2;++k)for(int i=0;i<4;++i)text(out,std::to_string(s.there[i]?i:2));
    for(int i=0;i<4;++i)text(out,s.there[i]?std::string(name)+"_"+std::to_string(i):"");
    text(out,"");number(out,0);out.push_back(1);out.push_back(1);text(out,"");out.push_back(0);
}

// ---- Scores
constexpr char kMark[8]={'G','C','C','U','S','0','0','1'}; ///< Mark at both ends of `custom.sav`.
/** A record of a custom song. */
struct Line {
    std::string id;                    ///< Id of the song.
    int kind=0,                        ///< #REC_SONG, #REC_CHART or #REC_BEST.
        difficulty=0;                  ///< Difficulty, 0 for #REC_SONG.
    unsigned sum=0;                    ///< Chart::sum of the chart that was played, 0 for #REC_SONG.
    RecordRow row;                     ///< The record.
};
/** What a song adds to the card beside its own score, as it was before a custom song began. */
struct Before {
    bool on=false;                     ///< A custom song runs, or its result is shown.
    CoinRow coins;                     ///< The coins.
    std::vector<std::vector<RecordRow>> streak, ///< Songs in a row without a MISS.
        goods,                         ///< Songs cleared with items.
        event;                         ///< The running event.
    unsigned hits[17]{};               ///< Notes that were ever hit.
    int recent[40]{};                  ///< The last songs.
} before;
/** Puts that into a card. */
void restore(Records& records,CardExtra& extra,CoinRow& coins){
    coins=before.coins;records[REC_STREAK]=before.streak;records[REC_GOODS]=before.goods;records[REC_EVENT]=before.event;
    memcpy(extra.hits,before.hits,sizeof before.hits);memcpy(extra.recent,before.recent,sizeof before.recent);
}
std::vector<Line> spare;               ///< Records of songs and charts that are not there now. They are kept.
/** The file beside the card. */
fs::path fileOf(const fs::path& card){return card.parent_path()/L"custom.sav";}
/** Whether a record says anything beside which song it belongs to. */
bool says(const RecordRow& r){
    const auto* b=reinterpret_cast<const char*>(&r.entry);
    return std::any_of(b+offsetof(RecordEntry,choice),b+sizeof(RecordEntry),[](char c){return c!=0;});
}
/** Reads `custom.sav`. False when it is damaged. */
bool parse(const std::vector<char>& in,std::vector<Line>& out){
    size_t at=0;
    const auto take=[&](void* to,size_t n){if(in.size()-at<n)return false;memcpy(to,in.data()+at,n);at+=n;return true;};
    char mark[8]{};
    unsigned size=0,n=0;
    if(!take(mark,8)||memcmp(mark,kMark,8)||!take(&size,4)||size!=sizeof(RecordRow)||!take(&n,4)||n>1000000)return false;
    for(;n--;){
        Line l;
        unsigned char length=0;
        if(!take(&length,1)||length>64)return false;
        l.id.resize(length);
        if(!take(l.id.data(),length)||!take(&l.kind,4)||!take(&l.difficulty,4)||!take(&l.sum,4)||!take(&l.row,sizeof l.row))return false;
        if(l.kind<REC_SONG||l.kind>REC_BEST||l.difficulty<0||l.difficulty>(l.kind==REC_SONG?0:3))return false;
        out.push_back(std::move(l));
    }
    return take(mark,8)&&!memcmp(mark,kMark,8)&&at==in.size();
}
/** Writes `custom.sav` into a new file first, so that a write that breaks off does no harm. */
bool write(const fs::path& file,const std::vector<Line>& lines){
    std::vector<char> out;
    const auto put=[&](const void* p,size_t n){out.insert(out.end(),static_cast<const char*>(p),static_cast<const char*>(p)+n);};
    const unsigned size=sizeof(RecordRow),n=unsigned(lines.size());
    put(kMark,8);put(&size,4);put(&n,4);
    for(auto& l:lines){const auto length=static_cast<unsigned char>(l.id.size());put(&length,1);put(l.id.data(),length);put(&l.kind,4);put(&l.difficulty,4);put(&l.sum,4);put(&l.row,sizeof l.row);}
    put(kMark,8);
    const auto part=fs::path(file).concat(L".new");
    {
        std::ofstream f(part,std::ios::binary);
        f.write(out.data(),std::streamsize(out.size()));
        f.close();
        if(!f){flow::note("Cannot write custom.sav");return false;}
    }
    std::error_code e;
    fs::rename(part,file,e);
    if(e)flow::note("Cannot replace custom.sav: %d",e.value());
    return !e;
}
}
void paintOwnCover(size_t n,unsigned char* bgra,int width,int height){
    if(n>=all().songs.size())return;
    needPaint();
    Bitmap out(width,height,width*4,PixelFormat32bppARGB,bgra);
    Graphics g(&out);
    good(g);
    drawCover(g,all().songs[n],Rect(0,0,width,height));
}
bool hasOwnSongs(){return first&&!all().songs.empty();}
bool isOwn(int song){return first&&song>=first&&song<first+int(all().songs.size());}
bool ownFile(const char* name){
    if(!strstr(name,kOwnMark)||all().songs.empty())return false;
    const auto w=wantedBy(name);
    if(w.kind!=Wanted::MORE)return w.kind!=Wanted::NONE;
    try{return custom::Package(all().songs[w.song].file).has(std::string(custom::kLevels[w.level])+"_ext.dat");}catch(const custom::Refused&){return false;}
}
bool readOwnFile(const char* name,std::vector<char>& out){
    if(!ownFile(name))return false;
    const auto w=wantedBy(name);
    if(w.kind==Wanted::FOLDER){out=folderSheet();return !out.empty();}
    const auto& s=all().songs[w.song];
    try{
        if(w.kind==Wanted::CHART||w.kind==Wanted::MORE){
            custom::Package p(s.file);
            const auto l=custom::level(p,w.level,hasModel);            // again: the game only ever gets bytes that were checked just now
            const auto& bytes=w.kind==Wanted::CHART?l.chart:l.more;
            out.assign(bytes.begin(),bytes.end());
        }else out=w.kind==Wanted::MENU?menuSheet(s):w.kind==Wanted::START?startSheet(s):track(s,w.level,w.kind==Wanted::HITS);
        return !out.empty();
    }catch(const custom::Refused& r){flow::note("Cannot read %s: %s",name,r.why.c_str());}
    catch(const std::exception& e){flow::note("Cannot read %s: %s",name,e.what());}
    if(w.kind!=Wanted::MUSIC&&w.kind!=Wanted::HITS)return false;
    // Music that cannot be played is silence. The game would end without the file, and the other songs have done nothing wrong. Play.exe says what it is.
    try{out=custom::waveFile(custom::Samples(size_t(s.length*custom::kRate+1)*2,0));}catch(const std::exception&){return false;}
    return true;
}
void addOwnSongs(const char* name,std::vector<char>& data){
    if(strcmp(name,"data/boot/stage_param.dat")||all().songs.empty()||data.size()<2)return;
    const auto byte=[&](size_t i){return unsigned(static_cast<unsigned char>(data[i]));};
    const unsigned count=byte(0)<<8|byte(1);
    size_t at=2;
    unsigned last=0;
    for(unsigned n=0;n<count;++n)for(const char* f=kRow;*f;++f){
        const size_t size=*f=='i'?4:*f=='b'?1:at<data.size()?1+byte(at):1;
        if(size>data.size()-std::min(at,data.size())){flow::note("The custom songs do not fit to %s, which stays as it is",name);return;}
        if(f==kRow)last=std::max(last,byte(at)<<24|byte(at+1)<<16|byte(at+2)<<8|byte(at+3));
        at+=size;
    }
    const auto& songs=all().songs;
    if(last>40000||count+songs.size()>32767){flow::note("The custom songs do not fit to %s, which stays as it is",name);return;}
    gameLast=int(last);
    first=std::max(kFirst,gameLast+1);
    data.resize(at);                                                   // what follows the last row is never read
    for(size_t i=0;i<songs.size();++i)addRow(data,songs[i],i);
    const size_t sum=count+songs.size();
    data[0]=char(sum>>8);data[1]=char(sum);
}
OwnCard takeOwnOut(const fs::path& card,const Records& allRecords,const CardExtra& allExtra,const CoinRow& allCoins){
    if(!first)return {allRecords,allExtra,allCoins,true};
    static Records records;
    static CardExtra extra;
    static CoinRow coins;
    static SongPlace place{0,65535,0};                                 // where the song list was left among the game's own songs
    records=allRecords;extra=allExtra;coins=allCoins;
    if(before.on)restore(records,extra,coins);
    if(isOwn(extra.place.song))extra.place=place;
    else place=extra.place;
    for(int& id:extra.recent)if(isOwn(id))id=0;
    auto lines=spare;
    for(int kind=REC_SONG;kind<=REC_BEST;++kind){
        auto& songs=records[size_t(kind)];
        for(size_t i=0;i<all().songs.size();++i){
            const size_t song=size_t(first)+i;
            const auto& s=all().songs[i];
            if(song<songs.size())for(size_t d=0;d<songs[song].size();++d)
                if(says(songs[song][d]))lines.push_back({s.about.id,kind,int(d),kind==REC_SONG||d>3?0:s.sums[d],songs[song][d]});
        }
        songs.resize(std::min(songs.size(),size_t(gameLast)+1));
    }
    return {records,extra,coins,write(fileOf(card),lines)};
}
void putOwnIn(const fs::path& card,Records& records){
    if(!first)return;
    spare.clear();
    const auto file=fileOf(card);
    std::error_code e;
    if(!fs::exists(file,e))return;
    std::vector<Line> lines;
    std::ifstream in(file,std::ios::binary);
    const std::vector<char> bytes{std::istreambuf_iterator<char>(in),{}};
    in.close();
    if(!parse(bytes,lines)){
        // Keep what cannot be read. Nothing may write over it.
        fs::rename(file,fs::path(file).concat(L".unreadable"),e);
        flow::note("custom.sav cannot be read and was set aside");
        return;
    }
    for(auto& l:lines){
        size_t i=0;
        while(i<all().songs.size()&&all().songs[i].about.id!=l.id)++i;
        auto& songs=records[size_t(l.kind)];
        const size_t song=size_t(first)+i;
        if(i==all().songs.size()||(l.sum&&l.sum!=all().songs[i].sums[l.difficulty])||song>=songs.size()||size_t(l.difficulty)>=songs[song].size()){spare.push_back(l);continue;}
        l.row.entry.song=int(song);                                    // the number is another one at every start
        songs[song][size_t(l.difficulty)]=l.row;
    }
}
void watchOwnSong(){
    if(!first)return;
    // The arcade makes room for 48 models before it loads a song. Stages of custom songs may have more, so they get a larger store while it is still empty.
    if(auto* m=Models();m->modelCount==48&&isOwn(Options()->stageId)&&std::none_of(m->models,m->models+m->modelCount,[](const Model& x){return x.name!=nullptr;})){m->Free();m->Create(custom::kModels,48);}
    auto* s=CurrentSession();
    const bool song=flow::hasTask("CGameMainTask"),result=flow::hasTask("CResultTask");
    static int away=0;                                                 // frames since the song and its result are gone. Between both there are some without either
    away=song||result?0:away+1;
    if(song&&!before.on&&s&&isOwn(Options()->stageId)){
        before.coins=s->coins;before.streak=s->records[REC_STREAK];before.goods=s->records[REC_GOODS];before.event=s->records[REC_EVENT];
        memcpy(before.hits,s->extra.hits,sizeof before.hits);memcpy(before.recent,s->extra.recent,sizeof before.recent);
        before.on=true;
    }else if(before.on&&away>20){
        if(s)restore(s->records,s->extra,s->coins);
        before.on=false;
    }
}
void beginOwnCard(const fs::path& card){
    if(!first)return;
    spare.clear();
    const auto file=fileOf(card);
    std::error_code e;
    if(fs::exists(file,e))MoveFileExW(file.c_str(),fs::path(file).concat(L".old").c_str(),MOVEFILE_REPLACE_EXISTING);
}
}
