/**
 * @file
 * Pictures of players and songs, see `cast.hpp`.
 */
#include "../flow/flow.hpp"
#include "../../decomp/src/catalog.h"
#include "cast.hpp"
#include "finder.hpp"
#include "hd.hpp"
#include "lobby.hpp"
#include "theme.hpp"
#include <condition_variable>
#include <deque>
#include <mutex>
#include <objidl.h>
#include <thread>
namespace Gdiplus{using std::max;using std::min;}
#include <gdiplus.h>
#include <algorithm>
#include <map>
#include <memory>

namespace pc {
namespace {
using Picture=std::unique_ptr<Gdiplus::Bitmap>;
std::map<int,Picture> titles,      ///< By title.
    stickers,                      ///< By message.
    avatars,                       ///< By avatar.
    jackets;                       ///< By song.
std::map<const Gdiplus::Bitmap*,std::unique_ptr<Sprite>> sprites; ///< See spriteOf().
/**
 * Reads a part of one of the game's pictures. These files have 32 bits for a pixel and are not compressed.
 * @param path  The file.
 * @param x     Left edge of the part.
 * @param y     Upper edge.
 * @param w     Width, 0 for all.
 * @param h     Height.
 */
Picture read(const std::string& path,unsigned x=0,unsigned y=0,unsigned w=0,unsigned h=0){
    std::vector<char> file;
    unsigned head[32]{};
    if(!flow::hasFile(path.c_str())||!flow::readFile(path.c_str(),file)||file.size()<sizeof head)return {};
    memcpy(head,file.data(),sizeof head);
    const unsigned high=head[3],wide=head[4];
    if(!w){w=wide;h=high;}
    if(memcmp(file.data(),"DDS ",4)||head[22]!=32||head[23]!=0xff0000||wide>4096||high>4096||x+w>wide||y+h>high||file.size()<sizeof head+size_t(wide)*high*4)return {};
    auto out=std::make_unique<Gdiplus::Bitmap>(INT(w),INT(h),PixelFormat32bppARGB);
    Gdiplus::BitmapData to{};
    const Gdiplus::Rect all(0,0,INT(w),INT(h));
    if(out->LockBits(&all,Gdiplus::ImageLockModeWrite,PixelFormat32bppARGB,&to)!=Gdiplus::Ok)return {};
    for(unsigned row=0;row<h;++row)memcpy(static_cast<char*>(to.Scan0)+ptrdiff_t(row)*to.Stride,file.data()+sizeof head+(size_t(row+y)*wide+x)*4,size_t(w)*4);
    out->UnlockBits(&to);
    return out;
}
/** The part of a picture that is not empty. */
Picture trimmed(Picture from){
    if(!from)return from;
    const int w=int(from->GetWidth()),h=int(from->GetHeight());
    int left=w,right=-1,top=h,bottom=-1;
    for(int y=0;y<h;++y)for(int x=0;x<w;++x){
        Gdiplus::Color c;
        from->GetPixel(x,y,&c);
        if(c.GetA()>8){left=std::min(left,x);right=std::max(right,x);top=std::min(top,y);bottom=std::max(bottom,y);}
    }
    return right<left?Picture{}:Picture(from->Clone(left,top,right-left+1,bottom-top+1,PixelFormat32bppARGB));
}
/** Looks into a map, and reads what is not there yet. */
template<class F> Gdiplus::Bitmap* keep(std::map<int,Picture>& all,int id,F make){
    const auto at=all.find(id);
    return (at!=all.end()?at:all.emplace(id,make()).first)->second.get();
}
// ---- Jackets that another thread reads
constexpr int kThumb=88,           ///< Pixels of a small jacket.
    kArt=196;                      ///< Pixels of a jacket in the game's files, from (1, 1) on.
constexpr size_t kThumbs=420,      ///< Small ones that are kept, about 13 MB.
    kLarge=10,                     ///< Large ones that are kept.
    kAsked=40;                     ///< Jobs that wait at most. Older ones are forgotten, and asked for again if they are still seen.
/** What the thread has to read. */
struct Job {
    int song;                      ///< The song.
    bool large;                    ///< For jacketLarge().
    std::string file;              ///< The game's file.
    std::filesystem::path better;  ///< That of the HD pack. Empty for none.
    unsigned size;                 ///< Width and height of that.
    std::string mark;              ///< What the game's file has to be for that, see hdMark().
};
/** A picture that is kept. */
struct Kept {
    Picture picture;               ///< It. Empty when there is none.
    unsigned long long used=0;     ///< When it was asked for the last time.
};
std::map<int,Kept> thumbs,         ///< Small jackets by song.
    larges;                        ///< Large ones.
unsigned long long uses=0;         ///< Counts the questions for them.
unsigned came=0;                   ///< See castCount().
int packOf=-1;                     ///< The HD pack that #larges is from, see hdPack(), and whether it was used.
std::mutex lock;                   ///< For everything down to #ending.
std::condition_variable wake;      ///< There is something to do.
std::deque<Job> jobs;              ///< What is to be read, the newest first.
std::vector<std::pair<Job,Picture>> ready; ///< What was read.
int busy=-1;                       ///< The song that is read just now, -1 for none.
bool busyLarge=false,              ///< See Job::large, for #busy.
    ending=false;                  ///< The thread shall end.
std::thread reader;                ///< It.
/** A picture in another size. */
Picture resized(Gdiplus::Bitmap& from,int size){
    auto out=std::make_unique<Gdiplus::Bitmap>(size,size,PixelFormat32bppPARGB);
    Gdiplus::Graphics g(out.get());
    g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
    g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
    Gdiplus::ImageAttributes how;
    how.SetWrapMode(Gdiplus::WrapModeTileFlipXY);
    g.DrawImage(&from,Gdiplus::Rect(0,0,size,size),0,0,INT(from.GetWidth()),INT(from.GetHeight()),Gdiplus::UnitPixel,&how);
    return out;
}
/** Does a job. On the thread. */
Picture fetch(const Job& job){
    if(job.large&&!job.better.empty())try{
        std::vector<char> sheet;
        unsigned head[32]{};
        if(flow::readFile(job.file.c_str(),sheet)&&sheet.size()>=sizeof head){
            memcpy(head,sheet.data(),sizeof head);
            if(head[4]<=4096&&head[3]<=4096&&sheet.size()>=sizeof head+size_t(head[4])*head[3]*4&&hdMark(sheet.data()+sizeof head,int(head[4]*4),head[4],head[3])==job.mark){
                const auto dots=HdReader().read(job.better,job.size,job.size);
                Gdiplus::Bitmap all(INT(dots.width),INT(dots.height),INT(dots.width*4),PixelFormat32bppRGB,reinterpret_cast<BYTE*>(const_cast<std::uint32_t*>(dots.dots.data())));
                return resized(all,int(std::min(dots.width,768u)));
            }
        }
    }catch(const std::exception&){}    // then the game's own
    auto own=read(job.file,1,1,kArt,kArt);
    return own&&!job.large?resized(*own,kThumb):std::move(own);
}
/** The thread. */
void readLoop(){
    for(;;){
        Job job;
        {
            std::unique_lock l(lock);
            wake.wait(l,[]{return ending||!jobs.empty();});
            if(ending)return;
            job=std::move(jobs.front());
            jobs.pop_front();
            busy=job.song;busyLarge=job.large;
        }
        auto picture=fetch(job);
        std::lock_guard l(lock);
        ready.emplace_back(std::move(job),std::move(picture));
        busy=-1;
    }
}
/** Has the thread read a jacket, if it does not do so already. */
void ask(int song,bool large){
    const auto* s=song>=0&&song<=Avatars()->lastSong?Avatars()->Song(song):nullptr;
    if(!s||!s->art)return;
    std::lock_guard l(lock);
    if(busy==song&&busyLarge==large)return;
    const auto same=[&](const Job& j){return j.song==song&&j.large==large;};
    if(const auto at=std::find_if(jobs.begin(),jobs.end(),same);at!=jobs.end()){std::rotate(jobs.begin(),at,at+1);return;}
    if(std::any_of(ready.begin(),ready.end(),[&](auto& r){return same(r.first);}))return;
    Job job{song,large,std::string("data/stage/2d/")+s->art+"_menu.dds",{},0,{}};
    if(large){
        unsigned width=0,height=0;
        job.better=hdFile(job.file,{1,1,kArt,kArt},width,height,job.mark);
        job.size=width;
        if(width!=height)job.better.clear();
    }
    jobs.push_front(std::move(job));
    if(jobs.size()>kAsked)jobs.pop_back();
    if(!reader.joinable())reader=std::thread(readLoop);
    wake.notify_one();
}
/** Forgets what was not asked for the longest time. */
void forget(std::map<int,Kept>& all,size_t most){
    while(all.size()>most)all.erase(std::min_element(all.begin(),all.end(),[](auto& a,auto& b){return a.second.used<b.second.used;}));
}
/** Looks into a map, and asks the thread for what is not there. */
Kept* find(std::map<int,Kept>& all,int song,bool large){
    if(const auto at=all.find(song);at!=all.end()){at->second.used=++uses;return &at->second;}
    ask(song,large);
    return nullptr;
}
/** The message with an id. NULL for none, and for the first one, which is only there for tests. */
const MessageData* message(int id){const auto* m=id>0&&id<=0xffff?Avatars()->Message(id):nullptr;return m&&m->name&&*m->name&&m->enabled?m:nullptr;}
}
Gdiplus::Bitmap* titlePlate(int title){
    return keep(titles,title,[&]()->Picture{
        const auto* t=Avatars()->Title(title);
        if(!t||!t->name||!*t->name)return {};
        const std::string base="data/2d_boost/title/";
        auto out=read(base+t->name+(t->text08?t->text08:"")+".dds");
        return trimmed(out?std::move(out):read(base+t->name+".dds"));
    });
}
Gdiplus::Bitmap* stickerPicture(int id){
    return keep(stickers,id,[&]()->Picture{
        const auto* m=message(id);
        if(!m)return {};
        const std::string base="data/2d_boost/message/";
        auto out=read(base+m->name+(m->text08?m->text08:"")+".dds");
        return out?std::move(out):read(base+m->name+".dds");
    });
}
Gdiplus::Bitmap* avatarPicture(int avatar){return keep(avatars,avatar,[&]{return avatarIcon(avatar);});}
Gdiplus::Bitmap* jacketPicture(int song){
    return keep(jackets,song,[&]()->Picture{
        const auto* s=song>=0&&song<=Avatars()->lastSong?Avatars()->Song(song):nullptr;
        return s&&s->art?read(std::string("data/stage/2d/")+s->art+"_menu.dds",1,1,196,196):Picture{};
    });
}
Gdiplus::Bitmap* jacketThumb(int song,bool* none){
    const auto* k=find(thumbs,song,false);
    if(none)*none=k&&!k->picture;
    return k?k->picture.get():nullptr;
}
Gdiplus::Bitmap* jacketLarge(int song){
    if(const int pack=hdUses(HD_JACKETS)?hdPack():-1;pack!=packOf){packOf=pack;larges.clear();} // the player has another pack now, or none
    const auto* k=find(larges,song,true);
    return k?k->picture.get():nullptr;
}
unsigned castCount(){
    std::vector<std::pair<Job,Picture>> now;
    {std::lock_guard l(lock);now.swap(ready);}
    for(auto& [job,picture]:now){
        (job.large?larges:thumbs)[job.song]={std::move(picture),++uses};
        ++came;
    }
    if(!now.empty()){forget(thumbs,kThumbs);forget(larges,kLarge);}
    return came;
}
void placeThumb(Sheet& s,int song,float x,float y,float size){
    if(auto* p=jacketThumb(song)){place(s,p,x,y,size,size);return;}
    s.box(x,y,size,size,0x66000020);
    theme::icon(s,L"Music",x+size/2,y+size/2,size*.45f);
}
bool stickerThere(int id){return message(id)!=nullptr;}
const std::vector<int>& allStickers(){
    static const auto all=[]{
        std::vector<int> words,signs,rest;
        for(int i=0;i<Avatars()->messageCount;++i){
            const auto& m=Avatars()->messages[i];
            if(!stickerThere(m.id))continue;
            // The ones that everybody understands on top: English words, then others in Latin letters.
            const std::string text=m.text?m.text:"";
            const bool plain=std::all_of(text.begin(),text.end(),[](char c){return c>=32;}),
                low=std::any_of(text.begin(),text.end(),[](char c){return c>='a'&&c<='z';}),
                word=plain&&!text.empty()&&std::all_of(text.begin(),text.end(),[](char c){return isalpha(static_cast<unsigned char>(c))||c==' '||c=='!';});
            (word&&low?words:word?signs:rest).push_back(m.id);
        }
        words.insert(words.end(),signs.begin(),signs.end());
        words.insert(words.end(),rest.begin(),rest.end());
        return words;
    }();
    return all;
}
std::wstring stickerText(int id){const auto* m=message(id);return m?gameText(m->text):L"";}
void place(Sheet& s,Gdiplus::Bitmap* picture,float x,float y,float w,float h,float alpha){
    if(!picture)return;
    auto& g=s.graphics();
    const auto state=g.Save();
    g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
    Gdiplus::ImageAttributes how;
    // Without this the edges are mixed with nothing.
    how.SetWrapMode(Gdiplus::WrapModeTileFlipXY);
    if(alpha<1){
        const Gdiplus::ColorMatrix m={{{1,0,0,0,0},{0,1,0,0,0},{0,0,1,0,0},{0,0,0,alpha,0},{0,0,0,0,1}}};
        how.SetColorMatrix(&m);
    }
    g.DrawImage(picture,Gdiplus::RectF(x,y,w,h),0,0,Gdiplus::REAL(picture->GetWidth()),Gdiplus::REAL(picture->GetHeight()),Gdiplus::UnitPixel,&how);
    g.Restore(state);
}
void placeTitle(Sheet& s,int title,float x,float y,float w,float h,Side side){
    auto* p=titlePlate(title);
    if(!p)return;
    const float by=std::min(w/float(p->GetWidth()),h/float(p->GetHeight())),across=float(p->GetWidth())*by,high=float(p->GetHeight())*by;
    place(s,p,side==SIDE_LEFT?x:side==SIDE_RIGHT?x+w-across:x+(w-across)/2,y+(h-high)/2,across,high);
}
const Sprite* spriteOf(Gdiplus::Bitmap* picture){
    if(!picture)return nullptr;
    auto& s=sprites[picture];
    if(!s){
        s=std::make_unique<Sprite>();
        s->width=int(picture->GetWidth());s->height=int(picture->GetHeight());
        s->dots.resize(size_t(s->width)*size_t(s->height));
        Gdiplus::BitmapData from{};
        const Gdiplus::Rect all(0,0,s->width,s->height);
        if(picture->LockBits(&all,Gdiplus::ImageLockModeRead,PixelFormat32bppARGB,&from)==Gdiplus::Ok){
            for(int y=0;y<s->height;++y)memcpy(&s->dots[size_t(y)*size_t(s->width)],static_cast<const char*>(from.Scan0)+ptrdiff_t(y)*from.Stride,size_t(s->width)*4);
            picture->UnlockBits(&from);
        }
    }
    return s.get();
}
void dropCast(){
    {std::lock_guard l(lock);ending=true;jobs.clear();}
    wake.notify_all();
    if(reader.joinable())reader.join();
    ready.clear();thumbs.clear();larges.clear();
    sprites.clear();titles.clear();stickers.clear();avatars.clear();jackets.clear();}
}
