/**
 * @file
 * Notes the menus and draws them again, see `menus.hpp`.
 */
#include "menus.hpp"
#include "display.hpp"
#include "hd_movies.hpp"
#include "layout.hpp"
#include "store.hpp"
#include "wide.hpp"
#include <map>
#include <memory>
#include <optional>
#include <tuple>
#include <unordered_map>
#include <wrl/client.h>
using Microsoft::WRL::ComPtr;

namespace pc {
namespace {
/** What an entry of a recording belongs to. */
struct Part {
    std::string path;              ///< The clip around it, such as `imc_focus/imc_diff`.
    const anim::EditDef* field=nullptr; ///< For a text: its field. It belongs to the movie's file.
    std::string text;              ///< What the field says.
    float row=-1,                  ///< Where the line of the list begins that it belongs to, or a number below 0.
        shift=0;                   ///< Where that line is from side to side. 8 when it is at its place.
};
/** A movie as the game drew it. */
struct Shown {
    anim::Ref<anim::Movie> movie;  ///< The movie.
    std::string name;              ///< Its name, such as `selectmusic2_eng`.
    std::vector<anim::DrawItem> items; ///< Its recording.
    std::vector<Part> parts;       ///< The same for each entry of #items.
    std::vector<std::pair<int,int>> hooks; ///< Calls that the game drew into its clips, by HookEnd entries.
    int from=0,                    ///< First of its draw calls.
        to=0;                      ///< The one after its last.
};
std::vector<Shown> writing,        ///< Movies of the frame that is being drawn.
    now;                           ///< Those of the last complete one.
std::vector<std::pair<int,int>> hooks; ///< Those of the movie that is being drawn.
std::vector<Part> noted;           ///< Entries of the recording that is being made.
std::unordered_map<const anim::Movie*,std::string> names; ///< The names of all movies.
std::unique_ptr<anim::Renderer> renderer; ///< Draws movies here. Not the game's, whose mask has another size.
/** A text in the size in which it is seen. */
struct Sized {
    std::unique_ptr<anim::EditDef> def; ///< The field, made larger.
    std::shared_ptr<anim::TextRun> run; ///< Its letters.
    int used=0;                    ///< Frame in which it was last needed.
};
std::map<std::tuple<const anim::EditDef*,std::string,int>,Sized> texts; ///< By field, text and size in 1/16.
int frames=0;                      ///< Frames so far.
std::map<std::string,int> lost;    ///< What the game shows and this arrangement does not, with the number of frames.
int painted=0;                     ///< Frames that were drawn here.

/** Path of an instance in its movie. */
std::string pathOf(const anim::Instance* i){
    std::string path;
    for(;i&&i->parent;i=i->parent)path=path.empty()?std::string(i->Name()):std::string(i->Name())+"/"+path;
    return path;
}
/** Notes an entry of a recording, for `anim::recorder`. */
void note(const anim::Instance* i){
    auto& part=noted.emplace_back();
    if(!i)return;
    const bool inner=i->symbol&&i->symbol->kind!=anim::Symbol::ClipKind; // a shape or a text, else a clip with a hook
    part.path=pathOf(inner?static_cast<const anim::Instance*>(i->parent):i);
    if(inner&&i->symbol->kind==anim::Symbol::EditKind){
        const auto* field=static_cast<const anim::EditField*>(i);
        part.field=&field->symbol->edit;part.text=field->Text();
    }
    if(!part.path.starts_with("imc_scroll_dds/"))return;
    const auto& exports=i->Root()->data().exports;
    for(auto* row=i;row->parent;row=row->parent)if(!strcmp(row->parent->Name(),"imc_scroll_dds")){
        const auto index_=exports.find("mc_index_link");               // a folder, which the game puts 14 pixels lower
        const auto place=row->WorldMatrix();
        part.row=place.ty-(index_!=exports.end()&&row->symbol&&row->symbol->id==index_->second?14:0);
        part.shift=place.tx-(place.tx>40&&part.row!=place.ty?80:0);
    }
}
/** A text made larger by a factor, so that its letters are drawn in the size of the window's pixels. */
std::shared_ptr<anim::TextRun> sized(const Part& part,float scale){
    const auto& def=*part.field;
    const int step=int(std::lround(scale*16));
    auto& t=texts[{&def,part.text,step}];
    t.used=frames;
    if(!t.run){
        const float by=float(step)/16;
        const auto whole=[&](int v){return int(std::lround(float(v)*by));};
        t.def=std::make_unique<anim::EditDef>(def);
        auto& d=*t.def;
        // The text begins 2 pixels inside, whatever its size. A line may become a little longer by rounding.
        d.left=(def.left+2)*by-2;d.top=(def.top+2)*by-2;d.right=(def.right-2)*by+2;d.bottom=def.bottom*by;
        const float room=step==16?0:(d.right-d.left)*.03f+2;
        if(def.align==0)d.right+=room;
        else if(def.align==1)d.left-=room;
        else{d.left-=room;d.right+=room;}
        d.size=whole(def.size);d.spacing=whole(def.spacing);d.leading=whole(def.leading);
        for(auto& l:d.layers){l.width=l.width?std::max(1,whole(l.width)):0;l.blur=l.blur?std::max(1,whole(l.blur)):0;l.x=whole(l.x);l.y=whole(l.y);}
        t.run=anim::makeRun(d,part.text);
    }
    return t.run;
}
/** What a placement does to a place, as the movies have it. */
anim::Matrix matrixOf(const Placement& p){
    anim::Matrix m;
    m.a=p.scaleX;m.d=p.scaleY;m.tx=p.x;m.ty=p.y;
    return m;
}
/** A color with its alpha changed by a factor. */
std::uint32_t faded(std::uint32_t c,float by){return (c&0xffffff)|std::uint32_t(float(c>>24)*by+.5f)<<24;}
/** What an entry covers on the game's screen. */
Area areaOf(const anim::DrawItem& i){
    Area a;
    if(i.kind!=anim::DrawItem::Shape)return a;
    a.plain=true;
    for(auto& part:i.shape->parts)a.plain=a.plain&&part.image<0;
    for(auto& v:i.shape->triangles){
        const float x=v.x*i.matrix.a+v.y*i.matrix.c+i.matrix.tx,y=v.x*i.matrix.b+v.y*i.matrix.d+i.matrix.ty;
        a.left=std::min(a.left,x);a.right=std::max(a.right,x);a.top=std::min(a.top,y);a.bottom=std::max(a.bottom,y);
    }
    return a;
}
/** Draws a movie: its usual parts, or those that Layout::above() names. */
void paint(Shown& s,const Layout& layout,SIZE window,bool above){
    // The renderer knows one clip rectangle, the movie's area. Here that is the whole window.
    anim::Matrix fit;
    fit.a=float(window.cx)/anim::canvasWidth;fit.d=float(window.cy)/anim::canvasHeight;
    anim::Matrix back;
    back.a=1/fit.a;back.d=1/fit.d;
    std::vector<anim::DrawItem> part;
    std::optional<Placement> cut;  // of what is in `part`, if its placement is cut: then the rectangle is the game's screen
    const auto flush=[&]{
        if(part.empty())return;
        std::swap(part,s.movie->arrangement());
        renderer->Draw(*s.movie.get(),cut?matrixOf(*cut):fit);
        std::swap(part,s.movie->arrangement());
        part.clear();
    };
    movieBegins(*renderer,*s.movie.get(),s.name);
    size_t hook=0;
    for(size_t n=0;n<s.items.size();++n){
        const auto& item=s.items[n];
        if(item.kind==anim::DrawItem::HookBegin)continue;
        if(item.kind==anim::DrawItem::ClearMask){part.push_back(item);continue;}
        if(layout.above(s.name,s.parts[n].path)!=above)continue;
        Area area=areaOf(item);
        area.row=s.parts[n].row;area.shift=s.parts[n].shift;
        if(item.kind==anim::DrawItem::Text){area.left=item.matrix.tx;area.top=item.matrix.ty;}
        const auto places=layout.clip(s.name,s.parts[n].path,area);
        if(item.kind==anim::DrawItem::Shape&&area.right>0&&area.left<720&&area.bottom>0&&area.top<1280&&((item.mul|item.add)>>24)>8&&
           std::none_of(places.begin(),places.end(),[&](const Placement& p){
               return !p.hidden&&area.right*p.scaleX+p.x>0&&area.left*p.scaleX+p.x<float(window.cx)&&area.bottom*p.scaleY+p.y>0&&area.top*p.scaleY+p.y<float(window.cy);}))
            ++lost[s.name+" "+s.parts[n].path];
        for(const Placement& p:places){
        if(item.kind==anim::DrawItem::HookEnd){
            const auto calls=hook<s.hooks.size()?s.hooks[hook++]:std::pair{0,0};
            if(p.hidden)continue;
            flush();
            for(int c=calls.first;c<calls.second;++c)playAt(c,p,window);
            break;
        }
        if(p.hidden)continue;
        auto i=item;
        if(i.kind==anim::DrawItem::Text&&s.parts[n].field){
            const float grown=std::max(std::hypot(i.matrix.a,i.matrix.b),std::hypot(i.matrix.c,i.matrix.d))*std::max(p.scaleX,p.scaleY),
                // Always anew, because letters belong to a renderer. In the arcade's arrangement the game's size is the smallest.
                size=std::clamp(std::round(grown*16)/16,layout.arcade()?1.f:.25f,4.f);
            i.text=sized(s.parts[n],size);
            anim::Matrix less;
            less.a=less.d=1/size;
            i.matrix=less*i.matrix;
        }
        const bool other=p.cut!=cut.has_value()||(cut&&(cut->x!=p.x||cut->y!=p.y||cut->scaleX!=p.scaleX||cut->scaleY!=p.scaleY));
        if(other){
            // A mask that has just begun belongs to what follows.
            const bool mask=!part.empty()&&part.back().kind==anim::DrawItem::ClearMask;
            if(mask)part.pop_back();
            flush();
            if(p.cut)cut=p;else cut.reset();
            if(mask)part.push_back({.kind=anim::DrawItem::ClearMask});
        }
        if(!p.cut)i.matrix=i.matrix*matrixOf(p)*back;
        if(p.paint){i.mul=(i.mul&0xff000000)|0;i.add=(p.paint&0xffffff);}
        if(p.alpha<1){i.mul=faded(i.mul,p.alpha);i.add=faded(i.add,p.alpha);}
        part.push_back(std::move(i));
        }
    }
    flush();
    movieEnds();
}
/** For the design: writes to the log what the frame consists of. */
void tell(){
    for(size_t k=0;k<now.size();++k){
        auto& s=now[k];
        flow::note("Menu: movie %s, calls %d to %d of %d",s.name.c_str(),s.from,s.to,tapeCalls());
        std::string last;
        Area all;
        const auto line=[&]{if(!last.empty())flow::note("  %-70s %.0f %.0f to %.0f %.0f",last.c_str(),all.left,all.top,all.right,all.bottom);};
        for(size_t n=0;n<s.items.size();++n){
            const auto& i=s.items[n];
            auto path=s.parts[n].path;
            if(i.mode!=anim::DrawItem::Normal)path+=i.mode==anim::DrawItem::IntoMask?" [mask]":" [masked]";
            if(i.kind==anim::DrawItem::ClearMask)path="-- mask";
            if(i.kind==anim::DrawItem::HookBegin)continue;
            if(i.kind==anim::DrawItem::HookEnd)path+=" [hook]";
            if(i.kind==anim::DrawItem::Text)path+=" \""+s.parts[n].text+"\"";
            if(path!=last){line();last=path;all=Area();}
            const Area a=areaOf(i);
            if(i.kind==anim::DrawItem::Text||i.kind==anim::DrawItem::HookEnd){all.left=i.matrix.tx;all.top=i.matrix.ty;all.right=i.matrix.a;all.bottom=i.matrix.d;}
            else{all.left=std::min(all.left,a.left);all.right=std::max(all.right,a.right);all.top=std::min(all.top,a.top);all.bottom=std::max(all.bottom,a.bottom);}
        }
        line();
    }
    for(int i=0;i<tapeCalls();++i){
        bool inside=false;
        for(auto& s:now)inside=inside||(i>=s.from&&i<s.to);
        const auto c=tapeCall(i);
        if(!inside)flow::note("  call %d: %s picture %ux%u from %.3f %.3f, %d shapes, %.0f %.0f to %.0f %.0f",i,c.clears?"clear":c.flat?"flat":"scene",c.width,c.height,c.u,c.v,c.shapes,c.left,c.top,c.right,c.bottom);
    }
}
}
void menuMovieNamed(const anim::Movie* movie,const char* name){
    std::string n=name;
    n=n.substr(n.find_last_of('/')+1);
    names[movie]=n.substr(0,n.find('.'));
}
int menuMovieBegins(){
    hooks.clear();
    noted.clear();
    const bool wanted=(wideNow()||menusNow())&&setting("wide.menus",1)&&!flow::hasTask("CGameMainTask")&&!flow::hasTask("CDemoPlayTask");
    anim::recorder=wanted?note:nullptr;
    return wanted?tapeLength():-1;
}
void menuMovieDrawn(anim::Movie& movie,int first){
    if(first<0)return;
    Shown s;
    s.movie=anim::Ref<anim::Movie>(&movie);
    s.name=names[&movie];
    s.items=movie.drawList();
    s.from=first;s.to=tapeLength();
    s.hooks=std::move(hooks);
    s.parts=std::move(noted);
    s.parts.resize(s.items.size());
    writing.push_back(std::move(s));
}
void menuHook(bool begins){
    if(begins)hooks.push_back({tapeLength(),tapeLength()});
    else if(!hooks.empty())hooks.back().second=tapeLength();
}
void menusDone(){
    ++frames;
    now=std::move(writing);
    writing.clear();
    if(frames%600==0)std::erase_if(texts,[](auto& t){return frames-t.second.used>1200;});
    if(const int every=setting("menu.tell",0);every&&frames%every==0)tell();
}
void menusForget(){writing.clear();}
bool hasMenus(){return !now.empty();}
int menuFrame(){return frames;}
bool paintMenus(SIZE window){
    if(!hasMenus())return false;
    ++painted;
    auto* d=realDevice();
    try{
        if(!renderer)renderer=std::make_unique<anim::Renderer>(movieDevice().Get());
        Layout layout(window);
        for(auto& s:now)for(size_t n=0;n<s.items.size();++n)if(s.items[n].kind!=anim::DrawItem::ClearMask)layout.learn(s.name,s.parts[n].path);
        for(int i=0;i<tapeCalls();++i)layout.learn(i,tapeCall(i));
        int at=0;
        bool begun=false;          // what lies beneath the menus is drawn
        const auto beneath=[&]{if(!std::exchange(begun,true))layout.beneath();};
        const auto rest=[&](int to){
            for(;at<to;++at){
                const auto call=tapeCall(at);
                if(call.clears)d->Clear(0,nullptr,D3DCLEAR_TARGET,call.color|0xff000000,1,0);
                else{
                    if(call.flat&&call.picture)beneath();
                    layout.play(at,call);
                }
            }
        };
        for(auto& s:now){
            rest(s.from);
            if(!s.items.empty())beneath();
            paint(s,layout,window,false);
            at=std::max(at,s.to);
        }
        rest(tapeCalls());
        for(auto& s:now)if(std::any_of(s.parts.begin(),s.parts.end(),[&](auto& p){return layout.above(s.name,p.path);}))paint(s,layout,window,true);
        for(auto& s:now)movieParade(*renderer,*s.movie.get(),s.name,window);
    }catch(const std::exception& e){
        flow::note("The menus cannot be arranged: %s",e.what());
        return false;
    }
    return true;
}
void menuTotals(){
    if(!painted)return;
    flow::note("Menus arranged for the window: %d frames, %d parts are not shown in it",painted,int(lost.size()));
    for(auto& [path,count]:lost)flow::note("  not shown in %d frames: %s",count,path.c_str());
}
void dropMenus(){dropLayout();dropMovies();renderer.reset();texts.clear();now.clear();writing.clear();}
}
