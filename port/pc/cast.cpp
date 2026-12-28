/**
 * @file
 * Pictures of players and songs, see `cast.hpp`.
 */
#include "../flow/flow.hpp"
#include "../../decomp/src/catalog.h"
#include "cast.hpp"
#include "finder.hpp"
#include "lobby.hpp"
#include <objidl.h>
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
void dropCast(){sprites.clear();titles.clear();stickers.clear();avatars.clear();jackets.clear();}
}
