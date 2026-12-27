/**
 * @file
 * Exchanges the pictures of the menus' movies, see `hd_movies.hpp`.
 */
#include "hd_movies.hpp"
#include "hd.hpp"
#include "store.hpp"
#include "tape.hpp"
#include <cmath>
#include <cstring>
#include <map>
#include <memory>
#include <vector>
#undef timeGetTime
#undef GetTickCount
using Microsoft::WRL::ComPtr;

namespace pc {
namespace {
/** What is known about the pictures of a movie file. */
struct Pictures {
    std::weak_ptr<const anim::MovieData> owner; ///< The file. All of this goes when it is gone.
    int pack=0;                    ///< hdPack() when #lines were found.
    /** Values of #lines that are no line. */
    enum {UNKNOWN=-2,              ///< Not compared yet.
        NONE=-1                    ///< The pack is not about it.
    };
    std::vector<int> lines;        ///< For each picture its line in the pack, see hdMovieLine().
    std::vector<ComPtr<IDirect3DTexture9>> textures; ///< The renderer's textures. Empty for those that were not asked for.
    std::map<const IDirect3DBaseTexture9*,int> numbers; ///< The picture that a texture shows.
};
std::map<const anim::MovieData*,Pictures> files; ///< By movie file.
Pictures* current=nullptr;         ///< Those of the movie that is being drawn, or NULL.
const anim::MovieData* drawing=nullptr; ///< That file.
std::vector<IDirect3DBaseTexture9*>* asked=nullptr; ///< Takes the textures while the renderer is asked for them.
constexpr size_t kAFrame=1536*1024; ///< Bytes of pictures that are compared before a movie is drawn. The rest waits for the next time.

/** Pixels of the target for one of the picture: the most of any triangle, in either direction. */
float scaleOf(const char* data,UINT shapes,UINT stride,const anim::Bitmap& picture){
    float most=0;
    for(UINT n=0;n<shapes;++n){
        float v[3][4];             // x, y, and the place in the picture
        for(int i=0;i<3;++i)memcpy(v[i],data+(size_t(n)*3+size_t(i))*stride,16);
        const float x1=v[1][0]-v[0][0],y1=v[1][1]-v[0][1],x2=v[2][0]-v[0][0],y2=v[2][1]-v[0][1],
            s1=(v[1][2]-v[0][2])*float(picture.width),t1=(v[1][3]-v[0][3])*float(picture.height),
            s2=(v[2][2]-v[0][2])*float(picture.width),t2=(v[2][3]-v[0][3])*float(picture.height),area=s1*t2-s2*t1;
        if(std::abs(area)<1e-4f)continue;
        most=std::max({most,std::hypot(x1*t2-x2*t1,y1*t2-y2*t1)/std::abs(area),std::hypot(x2*s1-x1*s2,y2*s1-y1*s2)/std::abs(area)});
    }
    return most;
}
/** Draws triangles with the better picture. For quietDevice(). */
bool instead(IDirect3DDevice9* d,IDirect3DBaseTexture9* picture,D3DPRIMITIVETYPE type,UINT shapes,const void* data,UINT stride){
    if(asked){asked->push_back(picture);return true;}
    if(!current||type!=D3DPT_TRIANGLELIST||stride<16)return false;
    const auto at=current->numbers.find(picture);
    if(at==current->numbers.end())return false;
    // The textures belong to the movie and stay known when the pack is read again. Its lines do not: until a picture was compared
    // with the new pack, and when that has nothing about it, the game's own is drawn.
    const int line=current->pack==hdPack()?current->lines[size_t(at->second)]:int(Pictures::UNKNOWN);
    if(line<0)return false;
    const float scale=scaleOf(static_cast<const char*>(data),shapes,stride,drawing->images[size_t(at->second)]);
    HdPart better;
    if(scale<=0||!findHdLine(line,scale,better))return false;
    static constexpr D3DSAMPLERSTATETYPE changed[]={D3DSAMP_MAGFILTER,D3DSAMP_MINFILTER,D3DSAMP_MIPFILTER,D3DSAMP_ADDRESSU,D3DSAMP_ADDRESSV,D3DSAMP_MIPMAPLODBIAS};
    DWORD before[std::size(changed)];
    for(size_t i=0;i<std::size(changed);++i)d->GetSamplerState(0,changed[i],&before[i]);
    d->SetTexture(0,better.texture);
    setHdSampling(better.nearest,better.levels);
    d->DrawPrimitiveUP(type,shapes,data,stride);
    for(size_t i=0;i<std::size(changed);++i)d->SetSamplerState(0,changed[i],before[i]);
    d->SetTexture(0,picture);
    return true;
}
/** Has the renderer name its textures for some pictures: it draws a triangle without a size with each, which instead() takes. */
void ask(anim::Renderer& renderer,anim::Movie& movie,const std::vector<int>& wanted){
    std::vector<anim::ShapeDef> shapes(wanted.size());
    std::vector<anim::DrawItem> items(wanted.size());
    for(size_t n=0;n<wanted.size();++n){
        shapes[n].parts.push_back({wanted[n],0xffffffff,0,3,false});
        shapes[n].triangles.resize(3);
        items[n].kind=anim::DrawItem::Shape;
        items[n].shape=&shapes[n];
    }
    std::vector<IDirect3DBaseTexture9*> found;
    /** Puts everything back, whatever happens. */
    struct Back {
        anim::Movie& movie;        ///< The movie.
        std::vector<anim::DrawItem>& items; ///< Its recording.
        ~Back(){asked=nullptr;std::swap(movie.arrangement(),items);}
    };
    {
        std::swap(movie.arrangement(),items);
        const Back back{movie,items};
        asked=&found;
        renderer.Draw(movie,{});
    }
    if(found.size()!=wanted.size())return;                             // then the game's own are drawn
    for(size_t n=0;n<wanted.size();++n)if(found[n]&&SUCCEEDED(found[n]->QueryInterface(IID_PPV_ARGS(&current->textures[size_t(wanted[n])]))))
        current->numbers[found[n]]=wanted[n];
}
}
ComPtr<IDirect3DDevice9> movieDevice(){return quietDevice(instead);}
void movieBegins(anim::Renderer& renderer,anim::Movie& movie,const std::string& name){
    current=nullptr;
    std::erase_if(files,[](auto& f){return f.second.owner.expired();});
    if(!hdMovie(name))return;
    const auto& data=movie.data();
    auto& f=files[&data];
    if(f.lines.empty()){f.owner=data.weak_from_this();f.textures.resize(data.images.size());}
    if(f.pack!=hdPack()||f.lines.empty()){f.pack=hdPack();f.lines.assign(data.images.size(),Pictures::UNKNOWN);}
    current=&f;drawing=&data;
    size_t compared=0;
    std::vector<int> wanted;
    for(auto& item:movie.drawList())if(item.kind==anim::DrawItem::Shape)for(auto& part:item.shape->parts){
        if(part.image<0)continue;
        auto& line=f.lines[size_t(part.image)];
        if(line==Pictures::UNKNOWN&&compared<kAFrame){
            const auto& b=data.images[size_t(part.image)];
            compared+=b.bgra.size();
            line=hdMovieLine(name,part.image,b.width,b.height,b.bgra.data());
        }
        if(line>=0&&!f.textures[size_t(part.image)]&&std::find(wanted.begin(),wanted.end(),part.image)==wanted.end())wanted.push_back(part.image);
    }
    if(!wanted.empty())ask(renderer,movie,wanted);
}
void movieParade(anim::Renderer& renderer,anim::Movie& movie,const std::string& name,SIZE window){
    const int each=setting("hd.parade",0);
    if(!each||settingText("hd.movie","")!=name)return;
    const auto& images=movie.data().images;
    std::vector<anim::ShapeDef> shapes(images.size());
    std::vector<anim::DrawItem> items;
    int page=0;
    float x=0,y=0,row=0;
    static int count=0;
    const int now=count++/each;
    for(size_t n=0;n<images.size();++n){
        const float w=float(images[n].width),h=float(images[n].height);
        if(x+w>720){x=0;y+=row+4;row=0;}
        if(y+h>1280){x=y=row=0;++page;}
        if(page==now){
            auto& s=shapes[n];
            s.triangles={{0,0,0,0},{w,0,1,0},{0,h,0,1},{w,0,1,0},{w,h,1,1},{0,h,0,1}};
            s.parts.push_back({int(n),0xffffffff,0,6,false});
            anim::DrawItem i{.kind=anim::DrawItem::Shape};
            i.shape=&s;i.matrix.tx=x;i.matrix.ty=y;
            items.push_back(std::move(i));
            if(count%each==1%each)flow::note("Parade: page %d, picture %d of %s at %.0f %.0f %.0f %.0f",page,int(n),name.c_str(),x,y,w,h);
        }
        x+=w+4;row=std::max(row,h);
    }
    anim::Matrix fit;
    fit.a=float(window.cx)/anim::canvasWidth;fit.d=float(window.cy)/anim::canvasHeight;
    realDevice()->Clear(0,nullptr,D3DCLEAR_TARGET,0xff607080,1,0);
    std::swap(movie.arrangement(),items);
    movieBegins(renderer,movie,name);
    renderer.Draw(movie,fit);
    movieEnds();
    std::swap(movie.arrangement(),items);
}
void movieEnds(){current=nullptr;drawing=nullptr;}
void dropMovies(){current=nullptr;drawing=nullptr;files.clear();}
}
