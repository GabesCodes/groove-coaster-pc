/**
 * @file
 * Finds, reads and keeps the HD pictures, see `hd.hpp`.
 */
#include "hd.hpp"
#include "pack.hpp"
#include "song.hpp"
#include "store.hpp"
#include "tape.hpp"
#include "../../decomp/src/catalog.h"
#include "../../decomp/src/selectgame.h"
#include <array>
#include <atomic>
#include <charconv>
#include <condition_variable>
#include <deque>
#include <fstream>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <thread>
#include <unordered_map>
#include <wrl/client.h>
#undef timeGetTime
#undef GetTickCount
using Microsoft::WRL::ComPtr;

namespace pc {
namespace {
namespace fs=std::filesystem;
constexpr int kVersion=1;          ///< The version of the index that is understood.
/** A category. */
struct Kind {
    const char* name;              ///< Its folder in the pack, and its name in `pc.ini` after `hd.`.
    const char* originals;         ///< Folder of the game whose files it may replace. Nothing else is taken from its index.
};
constexpr Kind kKinds[HD_CATEGORIES]={{"jackets","data/stage/2d/"},{"typography","data/stage/2d/"},{"navigators","data/2d_boost/navigator/"},
    {"avatars","data/2d_boost/avatar/"},{"menus","data/2d_boost/"},{"titles","data/2d_boost/title/"}};
/** What #HD_MENUS may be about, below its folder: whole files in these folders, and pictures of movies in the folder itself. */
constexpr const char* kMenuFolders[]={"menu/","item/","skin/","se/","navigator/"};
constexpr size_t kPieces=96;       ///< Rectangles of one sheet that get textures of their own, at most.
constexpr size_t kMega=1024*1024;
constexpr int kTile=512,           ///< Width and height of a piece that is uploaded at once.
    kTiles=8,                      ///< Pieces that wait for the graphics card, at most.
    kTilesAFrame=4,                ///< Pieces that go up in a frame, 1 MB each.
    kStale=2,                      ///< Frames after which a picture counts as no longer seen.
    kRecent=600,                   ///< Frames for which pictures are kept from those that are only expected.
    kBorder=16;                    ///< Pixels around a face that come with it, so that its edge cannot be seen.

/** A line of an index: a picture and what it replaces. */
struct Entry {
    HdCategory category;           ///< Its category.
    std::string source;            ///< The file of the game.
    std::string mark;              ///< What hdMark() says about it.
    HdRect place;                  ///< The rectangle in it.
    std::string file;              ///< The picture, below the category's folder.
    unsigned width=0,              ///< Its width.
        height=0;                  ///< Its height.
    bool nearest=false;            ///< Pixel art.
    std::string name;              ///< A navigator's face, `e0m1`, or empty. In #HD_MENUS a group, whose pictures are seen together.
    bool own=false,                ///< A cover that the Switch songs brought, not one of the pack.
        behind=false;              ///< And the pack has one for the same place.
};
/** All indexes. Never changed once it is made, so every thread may read it. */
struct Table {
    int pack=0;                    ///< Which reading of the pack it is, see #packs. No two have the same.
    fs::path folder,               ///< The folder of the pack.
        covers;                    ///< That of the covers that the Switch songs brought. Empty without them.
    std::vector<Entry> entries;    ///< The lines.
    std::unordered_map<std::string,std::vector<int>> bySource; ///< Places in #entries for each file of the game.
    std::unordered_map<std::string,std::string> byMark; ///< The files of the game by their marks.
    std::set<std::pair<unsigned,unsigned>> sizes; ///< Width and height of them. No other texture has to be compared.
    std::unordered_map<std::string,std::vector<int>> groups; ///< Lines of #HD_MENUS by file and group.
    std::set<std::string> movies;  ///< Movies that #HD_MENUS has pictures for, such as `common_eng`.
    int count[HD_CATEGORIES]{},    ///< Pictures of each category in the pack.
        own=0;                     ///< Covers that the Switch songs brought.
};
/** A picture. */
struct Image {
    enum State {NONE,              ///< Not there.
        READY,                     ///< There.
        FAILED                     ///< It cannot be used. Not tried again until rescanHd().
    } state=NONE;                  ///< How far it is.
    int entry=0;                   ///< Its line, one of them if several have the same file.
    ComPtr<IDirect3DTexture9> texture; ///< The texture. Empty before.
    size_t bytes=0;                ///< What it takes.
    int first=0,                   ///< How many of its largest levels were left out.
        wanted=-1000,              ///< Frame in which it was last asked for.
        urgency=0,                 ///< The least urgency of that frame.
        refused=0,                 ///< How often the graphics card had no room for it.
        later=0;                   ///< It is not read before this frame, because there was no room.
    float scale=0;                 ///< The largest scale of that frame.
    HdRect part;                   ///< The part of the picture that the texture has, for a face: of the figure. Empty for all.
};
/** Something to read. */
struct Job {
    std::string key;               ///< The picture, see #images.
    int entry=0,                   ///< Its line.
        body=-1,                   ///< For a face: the line of the figure.
        first=0,                   ///< Levels to leave out.
        urgency=0;                 ///< Its urgency.
    HdRect part;                   ///< What to read of the picture, for a face: of the figure. Empty for all.
    std::shared_ptr<const Table> table; ///< The lines.
};
/** Something that was read. */
struct Result {
    Job job;                       ///< What was asked for.
    std::vector<HdPixels> levels;  ///< The pixels. Empty when it failed.
    std::string why;               ///< Why it failed.
    double took=0;                 ///< Milliseconds that it took.
};
/** What the cache has done. */
struct Counts {
    long long hits=0,              ///< Better pictures drawn.
        misses=0;                  ///< The game's own drawn, because the better one was not there yet.
    int read=0,                    ///< Pictures read.
        failed=0,                  ///< Of them those that cannot be used.
        dropped=0,                 ///< Read in vain, because nobody needed them any longer.
        evicted=0,                 ///< Textures freed for others.
        made=0,                    ///< Textures made.
        early=0,                   ///< Of them those that were only expected.
        disturbed=0;               ///< Pictures that were still read while a song was played already.
    size_t most=0,                 ///< Most bytes of textures at a time.
        flight=0;                  ///< Most bytes in memory on their way to the graphics card.
    double reading=0,              ///< Milliseconds of reading in all.
        slowest=0,                 ///< The slowest picture.
        upload=0,                  ///< Longest that hdFrame() took, in milliseconds.
        index=0;                   ///< Milliseconds for the indexes.
} counts;

std::shared_ptr<const Table> table;///< The indexes. Empty before the first look.
std::unordered_map<std::string,Image> images; ///< The pictures by category and file.
size_t used=0;                     ///< Bytes of all textures.
int frame=0;                       ///< Counts hdFrame().
bool told=false,                   ///< Failures of the graphics card were noted.
    resting=true;                  ///< See hdRest().
int notes=0;                       ///< Failures that were noted.
double compared=0;                 ///< Milliseconds in this frame for comparing textures.
int packs=0;                       ///< Counts how often the indexes were read.
float jacketScale=0;               ///< Scale of the last jacket that was drawn.

std::mutex lock;                   ///< Protects the next four, and #ending.
std::condition_variable wake;      ///< Wakes the thread.
std::vector<Job> queue;            ///< What to read, the most urgent last.
std::deque<Result> done;           ///< What was read.
std::string reading;               ///< What is being read.
bool ending=false;                 ///< The thread has to end.
std::atomic<bool> playing=false;   ///< A song is played. For #Counts::disturbed.
std::thread reader;                ///< Runs readLoop().

/** What is being uploaded. */
struct Coming {
    Result from;                   ///< The pixels.
    ComPtr<IDirect3DTexture9> texture; ///< Where they go.
    size_t bytes=0;                ///< What it takes.
    size_t level=0;                ///< The level that is next.
    int x=0,                       ///< The piece that is next in it.
        y=0;                       ///< See #x.
};
std::unique_ptr<Coming> coming;    ///< One at a time.
ComPtr<IDirect3DSurface9> tiles[kTiles]; ///< Pieces on their way. The oldest is used next.
int tile=0;                        ///< That one.

/** Milliseconds since a moment. */
double since(const LARGE_INTEGER& from){
    LARGE_INTEGER now,rate;
    QueryPerformanceCounter(&now);QueryPerformanceFrequency(&rate);
    return double(now.QuadPart-from.QuadPart)*1000/double(rate.QuadPart);
}
/** The moment. */
LARGE_INTEGER moment(){LARGE_INTEGER t;QueryPerformanceCounter(&t);return t;}

// ---- the index
int reloads=0;                     ///< How often rescanHd() was called.
/** The folder with the pack. */
fs::path folder(){
    auto other=settingText("hd.folder","");                            // for tests, and to share one among several builds
    if(const auto all=settingText("hd.swap","");reloads&&!all.empty()){ // for tests: another one each time, with | between them
        std::vector<std::string> each(1);
        for(const char c:all){if(c=='|')each.emplace_back();else each.back()+=c;}
        other=each[size_t(reloads-1)%each.size()];
    }
    if(!other.empty()){
        std::wstring wide(size_t(MultiByteToWideChar(CP_UTF8,0,other.data(),int(other.size()),nullptr,0)),0);
        MultiByteToWideChar(CP_UTF8,0,other.data(),int(other.size()),wide.data(),int(wide.size()));
        return wide;
    }
    wchar_t path[MAX_PATH]{};
    GetModuleFileNameW(nullptr,path,MAX_PATH);
    return fs::path(path).parent_path()/L"HD";
}
/** A path from an index that stays inside its folder. */
bool harmless(std::string_view path){
    if(path.empty()||path.size()>200||path[0]=='/'||!path.ends_with(".png"))return false;
    for(const char c:path)if(static_cast<unsigned char>(c)<32||strchr("\\:*?\"<>|",c))return false;
    for(size_t at=0;at<=path.size();){
        const size_t to=std::min(path.find('/',at),path.size());
        const auto part=path.substr(at,to-at);
        if(part.empty()||part=="."||part==".."||part.back()==' '||(part.back()=='.'))return false;
        at=to+1;
    }
    return true;
}
/** The name of a file of the game as it is compared. */
std::string plain(std::string name){
    for(char& c:name){if(c=='\\')c='/';if(c>='A'&&c<='Z')c+=32;}
    return name;
}
/** The movie that a file of an index is, such as `common_eng` for `data/2d_boost/common_eng.mtx#7`. Empty for others. */
std::string movieOf(const std::string& source){
    const size_t from=strlen(kKinds[HD_MENUS].originals),to=source.rfind(".mtx#");
    return to==source.npos||to<=from||source.find('/',from)!=source.npos?std::string():source.substr(from,to-from);
}
/** The key of the group of a line of #HD_MENUS. */
std::string groupOf(const Entry& e){return movieOf(e.source)+" "+e.name;}
/**
 * Reads the index of a category. Throws when it is none, or a line of it makes no sense: then the whole category is not used.
 * @param at        The category.
 * @param[out] out  Gets the lines.
 * @param own       Of the covers that the Switch songs brought. Read them after the pack.
 */
void readIndex(HdCategory at,Table& out,bool own=false){
    const auto file=(own?out.covers:out.folder)/kKinds[at].name/L"index.tsv";
    std::ifstream in(file,std::ios::binary);
    if(!in)return;                                                     // the category is not there
    std::error_code e;
    if(fs::file_size(file,e)>16*kMega)throw std::runtime_error("the index is too large");
    std::string line;
    std::vector<Entry> lines;
    std::set<std::pair<unsigned,unsigned>> sizes;
    for(int number=1;std::getline(in,line);++number){
        if(line.ends_with('\r'))line.pop_back();
        std::vector<std::string> f(1);
        for(const char c:line){if(c=='\t')f.emplace_back();else f.back()+=c;}
        const auto bad=[&](const char* why){throw std::runtime_error("line "+std::to_string(number)+" of the index: "+why);};
        const auto count=[&](const std::string& s,int least,int most,int base=10){
            unsigned long v=0;
            const auto [end,error]=std::from_chars(s.data(),s.data()+s.size(),v,base);
            if(error!=std::errc()||end!=s.data()+s.size()||(base==10&&(v<unsigned(least)||v>unsigned(most))))bad("a number makes no sense");
            return v;
        };
        if(number==1){
            if(f.size()!=3||f[0]!="gc-hd")bad("it is no index of a pack");
            if(count(f[1],0,1000000)!=kVersion)throw std::runtime_error("the pack has version "+f[1]+", this game knows "+std::to_string(kVersion));
            if(f[2]!=kKinds[at].name)bad("it belongs to another category");
            continue;
        }
        if(line.empty())continue;
        if(f.size()!=11)bad("it has not 11 fields");
        Entry n{at,plain(f[0])};
        if(!n.source.starts_with(kKinds[at].originals)||n.source.find("..")!=n.source.npos)bad("this category has nothing to do with that file");
        n.mark=f[1];
        const size_t by=n.mark.find('x'),end=n.mark.find('-');
        if(by==n.mark.npos||end==n.mark.npos||by>end||n.mark.size()!=end+9)bad("the mark makes no sense");
        const auto across=unsigned(count(n.mark.substr(0,by),1,4096)),down=unsigned(count(n.mark.substr(by+1,end-by-1),1,4096));
        n.place={int(count(f[2],0,4096)),int(count(f[3],0,4096)),int(count(f[4],1,4096)),int(count(f[5],1,4096))};
        n.file=f[6];
        if(n.place.x+n.place.width>int(across)||n.place.y+n.place.height>int(down))bad("the rectangle lies outside of the file");
        if(at==HD_MENUS){
            const auto rest=n.source.substr(strlen(kKinds[at].originals));
            if(!movieOf(n.source).empty()){
                count(n.source.substr(n.source.rfind('#')+1),0,4095);
                if(!(n.place==HdRect{0,0,int(across),int(down)}))bad("a picture of a movie is replaced as a whole");
            }else if(!rest.ends_with(".dds")||std::none_of(std::begin(kMenuFolders),std::end(kMenuFolders),[&](const char* f){
                    return rest.starts_with(f)&&rest.find('/',strlen(f))==rest.npos;}))bad("this category has nothing to do with that file");
        }
        if(at==HD_TITLES&&(!n.source.ends_with(".dds")||n.source.find('/',strlen(kKinds[at].originals))!=n.source.npos||!(n.place==HdRect{0,0,int(across),int(down)})))
            bad("a title is a sheet of its own, which is replaced as a whole");
        if(movieOf(n.source).empty())sizes.insert({across,down});
        if(!harmless(n.file))bad("the path of the picture is not allowed");
        n.width=unsigned(count(f[7],1,int(kHdLargest)));n.height=unsigned(count(f[8],1,int(kHdLargest)));
        if(f[9]!="smooth"&&f[9]!="nearest")bad("neither smooth nor nearest");
        n.nearest=f[9]=="nearest";
        n.name=f[10];
        n.own=own;
        if(const auto lines=out.bySource.find(n.source);own&&lines!=out.bySource.end())
            n.behind=std::any_of(lines->second.begin(),lines->second.end(),[&](int i){return out.entries[size_t(i)].category==at&&out.entries[size_t(i)].place==n.place;});
        lines.push_back(std::move(n));
        if(lines.size()>100000)throw std::runtime_error("the index has too many lines");
    }
    for(auto& n:lines){
        const auto movie=movieOf(n.source);
        if(!movie.empty())out.movies.insert(movie);
        else out.byMark.try_emplace(n.mark,n.source);                  // a few files have the same content: then either will do
        if(at==HD_MENUS&&!n.name.empty())out.groups[groupOf(n)].push_back(int(out.entries.size()));
        out.bySource[n.source].push_back(int(out.entries.size()));
        out.entries.push_back(std::move(n));
    }
    out.sizes.merge(sizes);
    (own?out.own:out.count[at])=int(lines.size());
}
/** The indexes, read when they are first needed. */
std::shared_ptr<const Table> tables(){
    if(table)return table;
    const auto begun=moment();
    auto t=std::make_shared<Table>();
    t->folder=folder();
    for(int i=0;i<HD_CATEGORIES;++i)try{readIndex(HdCategory(i),*t);}
        catch(const std::exception& e){flow::note("HD %s cannot be used: %s",kKinds[i].name,e.what());}
    if(!packFolder().empty()){
        t->covers=packFolder()/L"HD";
        try{readIndex(HD_JACKETS,*t,true);}catch(const std::exception& e){flow::note("The covers of the Switch songs cannot be used: %s",e.what());}
    }
    counts.index=since(begun);
    if(t->own)flow::note("Covers of the Switch songs in full size: %d",t->own);
    if(t->entries.size()>size_t(t->own))flow::note("HD pictures: %d jackets, %d letterings, %d of navigators, %d of avatars, %d of menus, %d titles, read in %.0f ms",
                                      t->count[0],t->count[1],t->count[2],t->count[3],t->count[4],t->count[5],counts.index);
    t->pack=++packs;
    return table=std::move(t);
}
/** Whether a category is switched on, there or not. */
bool chosen(HdCategory c){return hdMode()==HD_ENHANCED||(hdMode()==HD_CUSTOM&&hdChosen(c));}
/** Whether a line is used now. */
bool inUse(const Entry& e){return e.own?!e.behind||!chosen(e.category):chosen(e.category);}

// ---- reading
/** The key of a line's picture. */
std::string keyOf(const Entry& e){return std::string(e.own?"switch/":"")+kKinds[e.category].name+"/"+e.file;}
/** Whether a category has smaller levels for pixel art too, because much of it is seen smaller than it is, or moves. */
bool shrinks(HdCategory c){return c==HD_MENUS||c==HD_TITLES;}
/** Whether a line's picture has smaller levels. */
bool hasLevels(const Entry& e){return !e.nearest||shrinks(e.category);}
/** Path of a line's picture. */
fs::path fileOf(const Table& t,const Entry& e){return (e.own?t.covers:t.folder)/kKinds[e.category].name/fs::path(std::u8string(e.file.begin(),e.file.end()));}
/** A piece of a figure, kept for the next face of the same one. */
struct Around {
    int pack=0,                    ///< Table::pack. A new pack may have another figure in a file of the same name.
        body=-1;                   ///< The line of the figure. -1 for nothing.
    HdRect part;                   ///< Which piece it is.
    HdPixels pixels;               ///< It.
};
/** Reads what a job asks for. Throws when that is impossible. `last` keeps the piece of the figure around the last face. */
std::vector<HdPixels> readJob(HdReader& from,const Job& job,Around& last){
    const auto& e=job.table->entries[size_t(job.entry)];
    auto picture=from.read(fileOf(*job.table,e),e.width,e.height,job.body<0?job.part:HdRect{});
    if(job.body<0)return levelsOf(std::move(picture),job.first,hasLevels(e));
    // A face: it takes the place of a rectangle of the figure, with its alpha, and brings some of the figure around it.
    const auto& body=job.table->entries[size_t(job.body)];
    if(last.pack!=job.table->pack||last.body!=job.body||!(last.part==job.part)){
        last={};                   // also when reading fails
        last.pixels=from.read(fileOf(*job.table,body),body.width,body.height,job.part);
        last.pack=job.table->pack;last.body=job.body;last.part=job.part;
    }
    auto out=last.pixels;
    const int by=int(body.width)/body.place.width,left=e.place.x*by-job.part.x,top=e.place.y*by-job.part.y;
    if(left<0||top<0||left+int(e.width)>int(out.width)||top+int(e.height)>int(out.height))throw std::runtime_error("the face lies outside of the figure");
    for(unsigned y=0;y<e.height;++y)std::copy_n(&picture.dots[size_t(y)*e.width],e.width,&out.dots[(size_t(top)+y)*out.width+size_t(left)]);
    return levelsOf(std::move(out),job.first,!e.nearest);
}
/** The thread: reads the most urgent picture, and waits while two are not fetched yet. */
void readLoop(){
    SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_BELOW_NORMAL);
    HdReader from;
    Around last;
    std::unique_lock l(lock);
    for(;;){
        wake.wait(l,[]{return ending||(!queue.empty()&&done.size()<2);});
        if(ending)return;
        Result r;
        r.job=std::move(queue.back());
        queue.pop_back();
        reading=r.job.key;
        l.unlock();
        const auto begun=moment();
        try{
            r.levels=readJob(from,r.job,last);
        }catch(const std::exception& e){r.levels.clear();r.why=e.what();}
        r.took=since(begun);
        l.lock();
        reading.clear();
        if(playing)++counts.disturbed;
        done.push_back(std::move(r));
    }
}

// ---- textures
/** What the player allows, in bytes. Automatic: less if the program itself has little room left. */
size_t budget(){
    if(const int m=hdBudget())return size_t(m)*kMega;
    MEMORYSTATUSEX m{sizeof m};
    static const size_t automatic=GlobalMemoryStatusEx(&m)&&m.ullAvailVirtual<900*kMega?128*kMega:192*kMega;
    return automatic;
}
/** Frees a texture. */
void release(Image& i){
    if(i.texture){used-=i.bytes;i.texture.Reset();}
    i.bytes=0;
    if(i.state==Image::READY)i.state=Image::NONE;
}
/**
 * Frees textures until there is room, the ones first that were not needed for the longest time. What is seen stays.
 * @param bytes    Room that is needed.
 * @param urgency  Of the picture that needs it. One that is only expected leaves a quarter free and does not drive out what
 *                 was seen a short time ago.
 * @return Whether there is enough room now.
 */
bool makeRoom(size_t bytes,int urgency){
    const size_t all=urgency?budget()/4*3:budget();
    while(used+bytes>all){
        Image* oldest=nullptr;
        for(auto& [key,i]:images)
            if(i.texture&&i.state==Image::READY&&frame-i.wanted>(urgency?kRecent:kStale)&&(!oldest||i.wanted<oldest->wanted))oldest=&i;
        if(!oldest)return false;
        release(*oldest);
        ++counts.evicted;
    }
    return true;
}
/** Begins the upload of a picture that was read. */
void begin(Result r){
    if(r.job.table!=table)return;                                      // the pack was changed meanwhile
    auto& i=images[r.job.key];
    ++counts.read;counts.reading+=r.took;counts.slowest=std::max(counts.slowest,r.took);
    if(r.levels.empty()){
        release(i);
        i.state=Image::FAILED;++counts.failed;
        if(++notes<=20)flow::note("HD picture %s is not used: %s",r.job.key.c_str(),r.why.c_str());
        return;
    }
    if(r.job.body>=0&&setting("hd.tell",0))                            // for tests: what the thread has made of a face and its figure
        flow::note("HD face %s after %d reloads: %d levels less, part %d %d %d %d, %08x",r.job.key.c_str(),reloads,r.job.first,r.job.part.x,r.job.part.y,r.job.part.width,
                   r.job.part.height,crc32({reinterpret_cast<const char*>(r.levels[0].dots.data()),r.levels[0].bytes()}));
    if(frame-i.wanted>kStale){++counts.dropped;return;}                // the player has gone on
    size_t bytes=0;
    for(auto& level:r.levels)bytes+=level.bytes();
    counts.flight=std::max(counts.flight,bytes);
    if(!makeRoom(bytes,i.urgency)){++counts.dropped;i.later=frame+(i.urgency>=10?300:60);return;}
    auto c=std::make_unique<Coming>();
    const auto& top=r.levels[0];
    const HRESULT made=realDevice()->CreateTexture(top.width,top.height,UINT(r.levels.size()),0,D3DFMT_A8R8G8B8,D3DPOOL_DEFAULT,&c->texture,nullptr);
    if(FAILED(made)){
        if(!std::exchange(told,true))flow::note("The graphics card has no room for an HD picture: %08x",unsigned(made));
        makeRoom(budget()/2,0);
        if(++i.refused>3&&i.state==Image::NONE)i.state=Image::FAILED;
        return;
    }
    c->bytes=bytes;
    used+=bytes;counts.most=std::max(counts.most,used);
    c->from=std::move(r);
    coming=std::move(c);
}
/** Uploads the next pieces. Returns false when one could not be. */
bool upload(int& left){
    auto* d=realDevice();
    auto& c=*coming;
    while(left>0&&c.level<c.from.levels.size()){
        const auto& p=c.from.levels[c.level];
        const int w=std::min(kTile,int(p.width)-c.x),h=std::min(kTile,int(p.height)-c.y);
        auto& piece=tiles[tile];
        if(!piece&&FAILED(d->CreateOffscreenPlainSurface(kTile,kTile,D3DFMT_A8R8G8B8,D3DPOOL_SYSTEMMEM,&piece,nullptr)))return false;
        D3DLOCKED_RECT room{};
        const RECT part{0,0,w,h};
        const POINT to{c.x,c.y};
        ComPtr<IDirect3DSurface9> level;
        if(FAILED(piece->LockRect(&room,&part,0)))return false;
        for(int y=0;y<h;++y)memcpy(static_cast<char*>(room.pBits)+y*room.Pitch,&p.dots[size_t(c.y+y)*p.width+size_t(c.x)],size_t(w)*4);
        piece->UnlockRect();
        if(FAILED(c.texture->GetSurfaceLevel(UINT(c.level),&level))||FAILED(d->UpdateSurface(piece.Get(),&part,level.Get(),&to)))return false;
        tile=(tile+1)%kTiles;
        if((c.x+=w)>=int(p.width)){c.x=0;c.y+=h;}
        if(c.y>=int(p.height)){c.y=0;++c.level;}
        if(w*h>kTile*kTile/8)--left;
    }
    return true;
}
/** How many of the largest levels are not needed at a scale. There is never less detail than in the game's own picture. */
int spare(const Entry& e,float scale){
    if(!hasLevels(e)||scale<=0)return 0;
    int first=0;
    for(float by=float(e.width)/float(e.place.width);by/2>=std::max(scale,1.f)*.98f&&first<3;by/=2)++first;
    return first;
}
/** What has to be read for a picture that is wanted. */
Job jobOf(const std::shared_ptr<const Table>& t,const std::string& key,const Image& i){
    const auto& e=t->entries[size_t(i.entry)];
    int body=-1;
    if(!e.name.empty()&&e.category==HD_NAVIGATORS)for(const int n:t->bySource.at(e.source))if(t->entries[size_t(n)].name.empty())body=n;
    return {key,i.entry,body,spare(body>=0?t->entries[size_t(body)]:e,i.scale),i.urgency+(i.state==Image::READY?5:0),i.part,t};
}
/** All of #coming is on the graphics card: from now on it is drawn. */
void arrived(){
    auto& i=images[coming->from.job.key];
    release(i);                    // a smaller one, which was seen until now
    i.texture=coming->texture;i.bytes=coming->bytes;i.first=coming->from.job.first;
    i.state=Image::READY;i.refused=0;
    ++counts.made;
    counts.early+=i.urgency>=10;
    coming.reset();
}
std::unique_ptr<HdReader> atOnce;  ///< For readNow(). Freed by closeHd(), while the libraries of Windows are still there.
/** For tests, `hd.now`: reads a picture at once and waits for it, so that every run shows the same in the same frame. */
void readNow(const std::shared_ptr<const Table>& t,const std::string& key,Image& i){
    if(coming||i.state==Image::FAILED)return;
    Result r;
    r.job=jobOf(t,key,i);
    if(i.state==Image::READY&&i.first<=r.job.first)return;
    if(!atOnce)atOnce=std::make_unique<HdReader>();
    Around last;
    try{r.levels=readJob(*atOnce,r.job,last);}catch(const std::exception& e){r.levels.clear();r.why=e.what();}
    begin(std::move(r));
    while(coming){
        int left=1000;
        if(!upload(left)){used-=coming->bytes;coming.reset();}
        else if(coming->level>=coming->from.levels.size())arrived();
    }
}
/**
 * Asks for a picture in this frame.
 * @param entry    Its line.
 * @param scale    Pixels of the window for one of the original.
 * @param urgency  See findHd().
 * @param body     For a face: the line of the figure.
 * @param piece    The part of the original that is needed, as a texture of its own. All when empty.
 * @return The picture if it is there.
 */
Image* want(const Table& t,int entry,float scale,int urgency,int body=-1,HdRect piece={}){
    const auto& e=t.entries[size_t(entry)];
    auto key=keyOf(e);
    if(piece.width)key+="@"+std::to_string(piece.x)+","+std::to_string(piece.y)+","+std::to_string(piece.width)+","+std::to_string(piece.height);
    auto& i=images[key];
    if(piece.width){
        const int by=int(e.width)/e.place.width;
        i.part={(piece.x-e.place.x)*by,(piece.y-e.place.y)*by,piece.width*by,piece.height*by};
    }
    if(i.wanted!=frame){i.scale=0;i.urgency=urgency;}
    i.entry=entry;i.wanted=frame;
    i.scale=std::max(i.scale,scale);i.urgency=std::min(i.urgency,urgency);
    if(body>=0){                   // with a border, and so that the smaller levels have the same pixels as those of the figure
        const auto& b=t.entries[size_t(body)];
        const int by=int(b.width)/b.place.width,x0=std::max(0,(e.place.x*by-2*kBorder)/kBorder*kBorder),y0=std::max(0,(e.place.y*by-2*kBorder)/kBorder*kBorder);
        i.part={x0,y0,std::min(int(b.width),(e.place.x*by+int(e.width)+3*kBorder-1)/kBorder*kBorder)-x0,
                std::min(int(b.height),(e.place.y*by+int(e.height)+3*kBorder-1)/kBorder*kBorder)-y0};
    }
    if(setting("hd.now",0))readNow(table,key,i);
    return i.state==Image::READY?&i:nullptr;
}
/**
 * The part of a sheet of the menus that gets a texture of its own. So whatever is beside it in the sheet never shows at its
 * edges, however small it is drawn.
 * @param entry  The line of the sheet.
 * @param part   What is drawn of it.
 * @return The part. Empty for the whole sheet.
 */
HdRect pieceOf(int entry,const Entry& e,const HdRect& part){
    if(e.width%unsigned(e.place.width)||e.height%unsigned(e.place.height)||e.width/unsigned(e.place.width)!=e.height/unsigned(e.place.height))return {};
    const int x0=std::max(part.x,e.place.x),y0=std::max(part.y,e.place.y),x1=std::min(part.x+part.width,e.place.x+e.place.width),
        y1=std::min(part.y+part.height,e.place.y+e.place.height);
    const HdRect out{x0,y0,x1-x0,y1-y0};
    if(out.width<1||out.height<1||out==e.place)return {};
    static std::map<std::pair<int,int>,std::set<std::array<int,4>>> known; // something that slides over a sheet would need endless ones
    auto& mine=known[{packs,entry}];
    if(mine.contains({out.x,out.y,out.width,out.height}))return out;
    if(mine.size()>=kPieces)return {};
    mine.insert({out.x,out.y,out.width,out.height});
    return out;
}
/** For tests: says once for each screen which part of which file was drawn from a better picture. */
void tellDrawn(const Entry& e,float scale=0,HdRect piece={}){
    if(!setting("hd.tell",0))return;
    static std::set<std::string> told_;
    if(shrinks(e.category)){
        const char* where="another screen";
        for(auto* task:{"CDemoLoopTask","CTitleTask","CTrophyRewardTask","CStartTask","CCustomTask","CSelectGameTask","CSelectMusicTask","CDifficultyTask","CResultTask","CRewardTask","CGameOverTask"})
            if(flow::hasTask(task))where=task;
        char text[300];
        sprintf_s(text,"HD %s drawn in %s: %s %d %d %d %d",e.category==HD_TITLES?"title":"menu",where,e.source.c_str(),piece.x,piece.y,piece.width?piece.width:e.place.width,piece.height?piece.height:e.place.height);
        if(told_.insert(text).second)flow::note("%s, %.3f times, %s",text,scale,e.nearest?"pixels":"smooth");
        return;
    }
    for(auto* task:{"CStartTask","CCustomTask","CSelectGameTask","CSelectMusicTask","CDifficultyTask","CResultTask","CRewardTask","CGameOverTask"})if(flow::hasTask(task)){
        char text[120];
        sprintf_s(text,"HD drawn in %s: %s %d %d",task,kKinds[e.category].name,e.place.x,e.place.y);
        if(told_.insert(text).second)flow::note("%s",text);
    }
}
}

/** For tests: `hd.faces` shows one navigator after the other with every face, `hd.faces` frames each. */
static void showFaces(){
    const int each=setting("hd.faces",0);
    auto* t=each?Talker():nullptr;
    if(!t||!t->IsShown())return;
    static int count=0;
    const int at=count++;
    const int id=setting("hd.navigator",0)+at/each,face=at%each/6;     // six frames for each face: normal, eyes closed, mouth open
    if(!Avatars()->Navigator(id))return;
    if(at%each==0)t->Load(id);
    t->Choose(id,true);
    t->talking=face/6;
    t->SetFace(face%6);
    t->blinking=at%6/2==1;t->blinkWait=60;
    t->mouthClosed=at%6/2!=2;t->mouthWait=60;
}

HdMode hdMode(){return HdMode(std::clamp(setting("hd.mode",0),0,2));}
void setHdMode(HdMode mode){if(mode==hdMode())return;set("hd.mode",mode);if(!hdOn())dropHd();}
bool hdChosen(HdCategory c){return setting((std::string("hd.")+kKinds[c].name).c_str(),0)!=0;}
void chooseHd(HdCategory c,bool on){set((std::string("hd.")+kKinds[c].name).c_str(),on);if(!hdOn())dropHd();}
int hdInstalled(HdCategory c){return tables()->count[c];}
bool hdUses(HdCategory c){return chosen(c)&&hdInstalled(c)>0;}
bool hdOn(){
    if(hdMode()==HD_ORIGINAL)return false;
    for(int i=0;i<HD_CATEGORIES;++i)if(hdUses(HdCategory(i)))return true;
    return false;
}
bool hdThere(){return hdOn()||tables()->own>0;}
int hdBudget(){const int m=setting("hd.cache",0);return m>=16&&m<=512?m:0;}
void setHdBudget(int megabytes){set("hd.cache",megabytes);makeRoom(0,0);}
void rescanHd(){
    ++reloads;
    dropHd();
    images.clear();
    notes=0;told=false;
    table.reset();
}

/** What is kept with a texture of the game. It goes with the texture, so no other one can be taken for it. */
struct Known {
    int pack=0,                    ///< #packs at that time.
        number=0;                  ///< Place in #names. 0 for none.
};
static const GUID kKnown={0x9b1f7a52,0x5b0e,0x4b7c,{0x9d,0x33,0x47,0x43,0x48,0x44,0x30,0x31}}; ///< Tells it from what others keep.
static std::vector<std::string> names(1); ///< Files of the game by number. The first one is none.
std::string hdMark(const void* dots,int pitch,unsigned width,unsigned height){
    std::uint32_t sum=0;
    for(unsigned y=1;y<height;y+=4)sum=crc32({static_cast<const char*>(dots)+ptrdiff_t(pitch)*y,size_t(width)*4},sum);
    char text[40];
    sprintf_s(text,"%ux%u-%08x",width,height,sum);
    return text;
}
const std::string& hdSourceOf(IDirect3DBaseTexture9* texture){
    const auto& none=names[0];
    if(!texture)return none;
    const auto t=tables();
    Known known;
    DWORD size=sizeof known;
    if(SUCCEEDED(texture->GetPrivateData(kKnown,&known,&size))&&known.pack==packs)return names[size_t(known.number)];
    ComPtr<IDirect3DTexture9> flat;
    D3DSURFACE_DESC d{};
    if(texture->GetType()!=D3DRTYPE_TEXTURE||FAILED(texture->QueryInterface(IID_PPV_ARGS(&flat)))||FAILED(flat->GetLevelDesc(0,&d)))return none;
    known={packs,0};
    if((d.Format==D3DFMT_A8R8G8B8||d.Format==D3DFMT_X8R8G8B8)&&t->sizes.contains({d.Width,d.Height})){
        if(compared>1.5)return none;                                   // enough for this frame
        const auto begun=moment();
        D3DLOCKED_RECT r{};
        if(FAILED(flat->LockRect(0,&r,nullptr,D3DLOCK_READONLY)))return none;
        const auto mark=hdMark(r.pBits,r.Pitch,d.Width,d.Height);
        flat->UnlockRect(0);
        compared+=since(begun);
        const auto at=t->byMark.find(mark);
        if(setting("hd.tell",0))flow::note("HD: a picture of the game %s %s",mark.c_str(),at==t->byMark.end()?"":at->second.c_str()); // for tests
        if(at!=t->byMark.end()){
            static std::unordered_map<std::string,int> numbers;
            const auto [number,fresh]=numbers.try_emplace(at->second,int(names.size()));
            if(fresh)names.push_back(at->second);
            known.number=number->second;
        }
    }
    texture->SetPrivateData(kKnown,&known,sizeof known,0);
    return names[size_t(known.number)];
}

void hdFrame(){
    if(!hdThere())return;
    const auto begun=moment();
    ++frame;
    compared=0;
    resting=false;
    playing=false;
    if(const int each=setting("hd.reload",0);each&&frame%each==0)rescanHd(); // for tests: the player reloads the pack
    if(const int each=setting("hd.drop",0);each&&frame%each==0)dropHd(); // for tests: the device was reset
    showFaces();
    if(!reader.joinable()&&!ending)reader=std::thread(readLoop);
    int left=kTilesAFrame;
    while(left>0){
        if(!coming){
            Result r;
            {
                std::lock_guard l(lock);
                if(done.empty())break;
                r=std::move(done.front());
                done.pop_front();
            }
            wake.notify_one();
            begin(std::move(r));
            if(!coming)continue;
        }
        const bool good=upload(left);
        auto& i=images[coming->from.job.key];
        if(!good){used-=coming->bytes;if(++i.refused>3&&i.state==Image::NONE)i.state=Image::FAILED;coming.reset();break;}
        if(coming->level<coming->from.levels.size())break;
        arrived();
    }
    // What the last picture needed and did not find. Whatever else was in the queue is no longer needed.
    std::vector<Job> next;
    const auto t=tables();
    int oldest=0;                  // frames since the texture that would be freed first was needed
    for(auto& [key,i]:images)if(i.texture)oldest=std::max(oldest,frame-i.wanted);
    for(auto& [key,i]:images){
        if(i.wanted!=frame-1||i.state==Image::FAILED||(coming&&coming->from.job.key==key))continue;
        if(frame<i.later)continue;
        const auto& e=t->entries[size_t(i.entry)];
        auto job=jobOf(t,key,i);
        const int first=job.first;
        if(i.state==Image::READY&&i.first<=first)continue;             // else it is too small for what it is needed now
        // Nothing is read for which there would be no room, see makeRoom().
        const size_t across=size_t(i.part.width?i.part.width:int(e.width))>>first,down=size_t(i.part.height?i.part.height:int(e.height))>>first;
        const bool soon=i.urgency>=10;
        if(used+across*down*(hasLevels(e)?16:12)/3>(soon?budget()/4*3:budget())&&oldest<=(soon?kRecent:kStale))continue;
        next.push_back(std::move(job));
    }
    // Songs and figures come first, because they change all the time. Then the menus around them, which stay, and at last
    // what is only expected.
    const auto turn=[&](const Job& j){return j.urgency>=10?2:t->entries[size_t(j.entry)].category==HD_MENUS?1:0;};
    std::sort(next.begin(),next.end(),[&](const Job& a,const Job& b){return turn(a)!=turn(b)?turn(a)>turn(b):a.urgency!=b.urgency?a.urgency>b.urgency:a.key>b.key;});
    {
        std::lock_guard l(lock);
        std::erase_if(next,[](const Job& j){return j.key==reading||std::any_of(done.begin(),done.end(),[&](auto& r){return r.job.key==j.key;});});
        queue=std::move(next);
        if(queue.empty()&&reading.empty()&&!coming&&frame%300==0)for(auto& p:tiles)p.Reset();
    }
    wake.notify_one();
    counts.upload=std::max(counts.upload,since(begun));
}
void hdRest(){
    if(!resting){
        resting=true;
        std::lock_guard l(lock);
        queue.clear();done.clear();
        return;
    }
    if(playing||!songRuns())return;
    std::lock_guard l(lock);       // the first note may come any moment
    playing=true;
    queue.clear();done.clear();
}
bool findHd(const std::string& source,const HdRect& part,float scale,HdPart& out,int urgency){
    if(source.empty())return false;
    const auto t=tables();
    const auto lines=t->bySource.find(source);
    if(lines==t->bySource.end())return false;
    for(const int n:lines->second){
        const auto& e=t->entries[size_t(n)];
        const auto& p=e.place;
        if(!e.name.empty()||!inUse(e)||part.x<p.x-1||part.y<p.y-1||part.x+part.width>p.x+p.width+1||part.y+part.height>p.y+p.height+1)continue;
        const bool menu=e.category==HD_MENUS;
        const auto piece=menu?pieceOf(n,e,part):HdRect{};
        const auto* i=want(*t,n,scale,urgency,-1,piece);
        if(!urgency)++(i?counts.hits:counts.misses);
        if(!urgency&&e.category==HD_JACKETS)jacketScale=scale;
        if(!i)return false;
        if(!urgency)tellDrawn(e,scale,piece);
        out={i->texture.Get(),piece.width?piece:p,e.nearest,shrinks(e.category)};
        return true;
    }
    return false;
}
void expectHd(const std::string& source,float scale,float distance){
    if(distance>4.5f)return;
    const auto t=tables();
    const auto lines=t->bySource.find(source);
    if(lines==t->bySource.end())return;
    static std::vector<std::pair<int,float>> soon;                     // want() may change the lists
    soon.clear();
    for(const int n:lines->second){
        const auto& e=t->entries[size_t(n)];
        const bool there=e.category==HD_JACKETS;
        if(inUse(e)&&(there||(e.category==HD_TYPOGRAPHY&&e.place.height!=34)))soon.push_back({n,there?std::max(scale,jacketScale):scale});
    }
    for(auto [n,by]:soon)want(*t,n,by,10+int(distance));
}
bool findHdFigure(const std::string& source,int eyes,int mouth,float scale,HdFigure& out){
    const auto t=tables();
    const auto lines=t->bySource.find(source);
    if(lines==t->bySource.end()||!chosen(HD_NAVIGATORS))return false;
    int body=-1,face=-1;
    const std::string name="e"+std::to_string(eyes)+"m"+std::to_string(mouth);
    bool all=true;
    for(const int n:lines->second)if(t->entries[size_t(n)].name.empty())body=n;
    if(body<0)return false;
    const auto& b=t->entries[size_t(body)];
    const auto* figure=want(*t,body,scale,0);
    if(eyes>=0)for(const int n:lines->second)if(n!=body){
        const bool now=t->entries[size_t(n)].name==name;
        if(now)face=n;
        all=want(*t,n,scale,now?0:1,body)!=nullptr&&all;
    }
    ++(figure&&all?counts.hits:counts.misses);
    if(setting("hd.tell",0)){      // for tests
        static std::string last;
        const auto text=source+" "+name+(figure&&all?face>=0?", its own face":", the normal face":", not there yet");
        if(text!=last)flow::note("HD navigator: %s",(last=text).c_str());
    }
    if(!figure||!all)return false;
    tellDrawn(b);
    out.body={figure->texture.Get(),b.place,b.nearest};
    out.face={};
    if(face>=0){
        const auto& e=t->entries[size_t(face)];
        const auto& i=images[keyOf(e)];
        const int by=int(b.width)/b.place.width;
        out.face={i.texture.Get(),{i.part.x/by,i.part.y/by,i.part.width/by,i.part.height/by},e.nearest};
        // Half of the border is drawn, the other half is there for the pixels at its edge.
        const int more=kBorder/by;
        const auto& whole=out.face.place;
        const int x0=std::max(whole.x,e.place.x-more),y0=std::max(whole.y,e.place.y-more);
        out.cut={x0,y0,std::min(whole.x+whole.width,e.place.x+e.place.width+more)-x0,std::min(whole.y+whole.height,e.place.y+e.place.height+more)-y0};
    }
    return true;
}
int hdPack(){tables();return packs;}
bool hdMovie(const std::string& movie){return hdOn()&&chosen(HD_MENUS)&&tables()->movies.contains(movie);}
int hdMovieLine(const std::string& movie,int number,unsigned width,unsigned height,const void* dots){
    const auto t=tables();
    const auto lines=t->bySource.find(kKinds[HD_MENUS].originals+movie+".mtx#"+std::to_string(number));
    if(lines==t->bySource.end())return -1;
    const auto& e=t->entries[size_t(lines->second[0])];
    if(e.place.width!=int(width)||e.place.height!=int(height))return -1;
    char mark[40];
    sprintf_s(mark,"%ux%u-%08x",width,height,crc32({static_cast<const char*>(dots),size_t(width)*height*4}));
    if(setting("hd.tell",0)&&e.mark!=mark)flow::note("HD: picture %d of %s is another one here, so it stays",number,movie.c_str()); // for tests
    return e.mark==mark?lines->second[0]:-1;
}
bool findHdLine(int line,float scale,HdPart& out){
    const auto t=tables();
    if(line<0||size_t(line)>=t->entries.size())return false;
    const auto& e=t->entries[size_t(line)];
    if(!chosen(e.category))return false;
    const auto* i=want(*t,line,scale,0);
    if(!e.name.empty())for(const int n:t->groups.at(groupOf(e)))if(n!=line&&!want(*t,n,scale,1))i=nullptr;
    ++(i?counts.hits:counts.misses);
    if(!i)return false;
    tellDrawn(e,scale);
    out={i->texture.Get(),e.place,e.nearest,true};
    return true;
}
void setHdSampling(bool nearest,bool levels){
    auto* d=realDevice();
    const bool sharp=nearest&&!levels;
    d->SetSamplerState(0,D3DSAMP_MAGFILTER,nearest?D3DTEXF_POINT:D3DTEXF_LINEAR);d->SetSamplerState(0,D3DSAMP_MINFILTER,sharp?D3DTEXF_POINT:D3DTEXF_LINEAR);
    d->SetSamplerState(0,D3DSAMP_MIPFILTER,sharp?D3DTEXF_NONE:D3DTEXF_LINEAR);
    for(const auto s:{D3DSAMP_ADDRESSU,D3DSAMP_ADDRESSV})d->SetSamplerState(0,s,D3DTADDRESS_CLAMP);
    const float sharper=-.5f;      // a texture is at most twice as large as it is seen, so half a level less blur is still calm
    DWORD bias;
    memcpy(&bias,&sharper,4);
    d->SetSamplerState(0,D3DSAMP_MIPMAPLODBIAS,sharp?0:bias);
}
fs::path hdFile(const std::string& source,const HdRect& part,unsigned& width,unsigned& height,std::string& mark){
    if(!hdThere())return {};
    const auto t=tables();
    const auto lines=t->bySource.find(plain(source));
    if(lines!=t->bySource.end())for(const int n:lines->second){
        const auto& e=t->entries[size_t(n)];
        if(e.place==part&&e.name.empty()&&inUse(e)){width=e.width;height=e.height;mark=e.mark;return fileOf(*t,e);}
    }
    return {};
}
void dropHd(){
    if(coming)used-=coming->bytes;
    coming.reset();
    for(auto& [key,i]:images)release(i);
    for(auto& p:tiles)p.Reset();
    std::lock_guard l(lock);
    queue.clear();
}
void closeHd(){
    hdTotals();
    {std::lock_guard l(lock);ending=true;queue.clear();done.clear();}
    wake.notify_all();
    if(reader.joinable())reader.join();
    atOnce.reset();
    dropHd();
}
void hdTotals(){
    if(!counts.hits&&!counts.misses)return;
    flow::note("HD pictures: drawn %lld times, the game's own %lld times meanwhile; %d read in %.1f ms each, %.0f at most, %d failed, %d in vain; %d textures, "
               "%d freed for others, %d read in a song, %d ready before they were seen; %.1f MB of %.0f, %.1f at most, %.1f on their way at most; %.1f ms in a frame at most",
               counts.hits,counts.misses,counts.read,counts.read?counts.reading/counts.read:0.,counts.slowest,counts.failed,counts.dropped,counts.made,
               counts.evicted,counts.disturbed,counts.early,double(used)/kMega,double(budget())/kMega,double(counts.most)/kMega,double(counts.flight)/kMega,counts.upload);
}
}
