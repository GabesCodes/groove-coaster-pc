/**
 * @file
 * The arrangement of the menus, see `layout.hpp`.
 *
 * Numbers of the game's screen, such as the 53 pixels from line to line, are from `selectmusic.cpp` of the game and from
 * its movies.
 */
#include "cards.hpp"
#include "layout.hpp"
#include "jacket.hpp"
#include "ribbons.hpp"
#include "wide.hpp"
#include <array>
#include <cmath>
#include <set>
#include <wrl/client.h>
using Microsoft::WRL::ComPtr;

namespace pc {
namespace {
constexpr float kLeast=1600,       ///< Width in units from which the song list gets its own arrangement.
    kFull=3058,                    ///< Width for which it was designed: 3440 x 1440.
    kMost=3500,                    ///< The content does not become wider than this.
    kHeader=118,                   ///< Height of the header.
    kFooter=1127,                  ///< Where the footer begins.
    kTabs=180,                     ///< Middle of the tabs.
    kFirstLine=284,                ///< Middle of the first line of the list.
    kLineStep=93;                  ///< From one line to the next.
constexpr float kFocusLine=4;      ///< The line with the focus, from 0.
/** A part of a song's sheet: where it is and how large, in pixels. See `songParts` in `selectmusic.cpp`. */
struct Part {
    int x,                         ///< Left edge.
        y,                         ///< Upper edge.
        width,                     ///< Width.
        height;                    ///< Height.
};
constexpr Part kTitle{0,197,374,34}, ///< The title.
    kArtist{0,232,374,24},         ///< The artist.
    kSource{198,180,314,16};       ///< Where it comes from.
/** Which part of a line of text can be seen, in pixels from its left edge. */
struct Extent {
    float from=0,                  ///< Where it begins.
        to=0;                      ///< Where it ends. Not beyond #from when there is nothing.
};
/** A sheet that was looked at. */
struct Sheet_ {
    ComPtr<IDirect3DBaseTexture9> picture; ///< The sheet. Held, so that no other one can get its address.
    Extent title,                  ///< Its title.
        artist,                    ///< Its artist.
        source;                    ///< Where it comes from.
};
std::vector<Sheet_> sheets;        ///< The last ones.
/** Looks which columns of a part have anything. */
Extent look(const D3DLOCKED_RECT& r,const Part& p){
    int from=p.width,to=0;
    for(int y=p.y;y<p.y+p.height;++y){
        const auto* row=reinterpret_cast<const unsigned*>(static_cast<const char*>(r.pBits)+y*r.Pitch)+p.x;
        for(int x=0;x<p.width;++x)if(row[x]>>24>40){from=std::min(from,x);to=std::max(to,x+1);}
    }
    return {float(from),float(to)};
}
/** The lines of text on a song's sheet. */
const Sheet_& sheetOf(IDirect3DBaseTexture9* picture){
    for(auto& s:sheets)if(s.picture.Get()==picture)return s;
    Sheet_ s;
    s.picture=picture;
    ComPtr<IDirect3DTexture9> t;
    D3DLOCKED_RECT r{};
    D3DSURFACE_DESC size{};
    s.title.to=s.artist.to=374;s.source.to=314;
    if(picture&&SUCCEEDED(s.picture.As(&t))&&SUCCEEDED(t->GetLevelDesc(0,&size))&&size.Width==512&&size.Height==256&&size.Format==D3DFMT_A8R8G8B8&&
       SUCCEEDED(t->LockRect(0,&r,nullptr,D3DLOCK_READONLY))){
        s.title=look(r,kTitle);s.artist=look(r,kArtist);s.source=look(r,kSource);
        t->UnlockRect(0);
    }
    if(sheets.size()>=24)sheets.erase(sheets.begin());
    sheets.push_back(std::move(s));
    return sheets.back();
}
/** Notes in the log, once for each kind, a picture of a screen with an arrangement of its own that has no place there. */
void tellStray(const FlatCall& call){
    static std::set<std::array<int,6>> told;
    if(!told.insert({int(call.width),int(call.height),int(call.quads.size()),int(call.left)/8,int(call.top)/8,call.flat}).second||told.size()>40)return;
    flow::note("Menus: no place for a picture: %u x %u, %d rectangles, %.0f %.0f to %.0f %.0f, %s %d",call.width,call.height,int(call.quads.size()),
               double(call.left),double(call.top),double(call.right),double(call.bottom),call.flat?"flat":"mesh",int(call.shapes));
}
/** From one value to another. */
float between(float a,float b,float part){return a+(b-a)*part;}
}
void dropLayout(){sheets.clear();}

Layout::Layout(SIZE size):window(size),unit(float(size.cy)/1280),wide(float(size.cx)/float(size.cy)*1280){
    const float content=std::min(wide,kMost);
    left=(wide-content)/2;right=left+content;
    const float room=std::clamp((content-kLeast)/(kFull-kLeast),0.f,1.f);
    listScale=between(1.36f,1.9f,room);
    listLeft=left+between(44,176,room);
    panelScale=between(1.2f,1.92f,room);
    figure=between(1.08f,1.95f,room);
    jacket=between(290,392,room);
    const float listRight=listLeft+520*listScale+30,figureLeft=right-300*figure;
    panel=(listRight+figureLeft)/2;
    free=(left+figureLeft)/2;
}
Placement Layout::at(float fromX,float fromY,float toX,float toY,float scale,float alpha)const{
    return {scale*unit,scale*unit,(toX-fromX*scale)*unit,(toY-fromY*scale)*unit,alpha};
}
Placement Layout::middle()const{return at(360,0,wide/2,0,1);}
float Layout::line(float row)const{
    // Six lines above the focus and six below. Of each half one is invisible until it moves, and the innermost ones lie
    // where the game has its large panel. Here that is a line like the others.
    const float place=row<570?(row-175)/53-1:(row-701)/53+4;
    return kFirstLine+place*kLineStep;
}
float Layout::focusLine()const{return kFirstLine+kFocusLine*kLineStep;}
Placement Layout::row(float r,float x)const{
    // A change of the tab blows the lines away to the side. They must not cross the panel.
    const float away=std::abs(x-8);
    return at(8,r+33,listLeft,line(r),listScale,std::clamp(1-away/180,0.f,1.f));
}
Placement Layout::content()const{
    const float middle_=(kHeader+kFooter)/2+4;
    auto p=kind==GAME?at(280,552,free,middle_,1.55f):kind==CUSTOM?at(360,580,free,middle_,1.26f):kind==START?at(360,620,wide/2,middle_,1.5f):
        at(360,580,navigator<0?wide/2:free,middle_,1.14f);
    p.cut=true;                    // what slides in comes from the edge of the game's screen
    return p;
}
Placement Layout::folderPanel()const{
    const float from=listLeft+520*listScale+44,to=right-270*figure,scale=std::min(1.5f,(to-from)/706);
    return at(367,595,(from+to)/2,focusLine(),scale);
}
Placement Layout::modeTabs()const{return at(20,340,listLeft,206,std::min(1.46f,520*listScale/690));}
Placement Layout::modeContent()const{auto p=at(20,431,listLeft,314,std::min(1.46f,520*listScale/690));p.cut=true;return p;}
void Layout::learn(const std::string& movie,const std::string& path){
    if(wide<kLeast)return;         // no room: as in the game, only its bands and colors go across the window
    if(path.starts_with("imc_title"))framed=true;
    back=back||path.starts_with("imc_ctrl_anim/imc_ctrl/imc_ctrl_label4");
    numbered=numbered||path.starts_with("imc_tune");
    if(movie.starts_with("selectgame"))kind=GAME;
    if(movie.starts_with("custom"))kind=CUSTOM;
    if(movie.starts_with("start"))kind=START;
    framed=framed||movie.starts_with("selectmusic2")||movie.starts_with("selectmode2");
    if(movie.starts_with("selectmusic2")){
        kind=MUSIC;
        folder=folder||path.starts_with("imc_focus/UNIQUE_225")||path.starts_with("imc_focus/UNIQUE_234");
        listed=listed||path.starts_with("imc_focus");
        extra=extra||path.starts_with("imc_focus/imc_diff/imc_n_extra");
    }
    if(movie.starts_with("result")){
        kind=RESULT;
        listed=listed||path.starts_with("imc_music_info");
    }
    if(movie.starts_with("selectmode2")){
        kind=MODE;
        listed=listed||path.starts_with("imc_tab");
    }
}
void Layout::learn(int index,const FlatCall& call){
    if(wide>=kLeast&&!call.flat&&call.shapes==40)framed=true;          // the stripes of all menus, also between two of them
    if(index<8&&call.flat&&!call.picture&&call.quads.size()==1&&call.right-call.left>700)light=std::min(light,call.quads[0].alpha);
    if(call.width==512&&call.height==512&&call.shapes==2&&call.right-call.left>500)navigator=index;
    if(call.width==512&&call.height==256&&call.quads.size()>=4&&std::abs(call.quads[0].right-call.quads[0].left-196)<1&&std::abs(call.quads[0].left-39)<2)focusCall=index;
}
Places Layout::frame(const std::string& path,const Area& area)const{
    const auto is=[&](const char* begin){return path.starts_with(begin);};
    if(is("imc_title")&&area.bottom<146){ // the dark band goes across the window, the words stay at the right
        if(area.right-area.left>600)return {{float(window.cx)/720,kHeader*.62f/54*unit,0,(kHeader*.19f-85*kHeader*.62f/54)*unit,1}};
        return {at(696,112,right-52,kHeader/2,1.42f)};
    }
    if(is("imc_tune"))return {at(12,112,listLeft,kHeader/2,1.42f)};
    if(is("imc_foot"))return {};                                       // the version of the arcade's program, on a black bar
    if(is("imc_navi")||is("imc_ope_all"))return {at(12,1054,left+52,(kFooter+1280)/2,std::clamp((right-left)/1950,.9f,1.5f))};
    return {};
}
Places Layout::common(const std::string& path,const Area& area)const{
    // The three hints about stick and button: beside each other in the footer, each with its text on the right.
    if(path.starts_with("imc_ctrl_anim/imc_ctrl/imc_ctrl_label")){
        const int n=path[37]-'1'; // the digit after "label"
        if(back&&n<4){             // four of them, closer together
            const float line=(kFooter+1280)/2,each=std::min(460.f,(right-left)*.165f),from=(left+right)/2-each*1.5f+float(n)*each,fit=std::min(1.f,each/345),size=1.32f*fit/guide::kScale;
            if(path.size()>38)return {at(guide::kFour[n],guide::kLine,from-(n==3?78.f:70.f)*fit,line,size)};
            return {at(guide::kFour[n]-71*guide::kScale,guide::kLine+62*guide::kScale,from+4*fit,line,size)};
        }
        const float middle=(kFooter+1280)/2,step=std::min(560.f,(right-left)*.2f),x=(left+right)/2-step*1.05f+float(n)*step;
        if(path.size()>38)return {at(97+float(n)*151,1137,x-70,middle,1.32f)};     // the booster itself
        return {at(26+float(n)*151,1199,x+4,middle,1.32f)};
    }
    if(path.starts_with("imc_ctrl_anim"))return {};                    // the box around the hints
    return {middle()};
}
Places Layout::music(const std::string& path,const Area& area)const{
    const auto is=[&](const char* begin){return path.starts_with(begin);};
    if(area.row>=0){               // a line of the list
        return {row(area.row,area.shift)};
    }
    if(is("imc_sort"))return {at(178,168,listLeft-8*listScale,kTabs,std::min(1.72f,(panel-jacket*.72f-listLeft+8*listScale)/552))};
    if(is("imc_focus/imc_focus_base"))return {}; // see beneath()
    if(is("imc_focus/UNIQUE_")||is("imc_focus/imc_fd_jacket"))return {folderPanel()};
    if(is("imc_focus/imc_tri_top"))return {at(136,450,listLeft+130*listScale,focusLine()-kLineStep*.58f,1.05f)};
    if(is("imc_focus/imc_tri_btm"))return {at(136,740,listLeft+130*listScale,focusLine()+kLineStep*.58f,1.05f)};
    const float size=panelScale*(extra?.9f:1);
    if(is("imc_focus/imc_diff/")){
        const float step=48*size*(extra?.93f:1);
        const int n=is("imc_focus/imc_diff/imc_n_smpl")?0:is("imc_focus/imc_diff/imc_n_nrml")?1:is("imc_focus/imc_diff/imc_n_hard")?2:3;
        const float y=(extra?784.f:800.f)+float(n)*step+20*size;
        Places p{at(482,570+float(n)*48,panel,y,size)};
        if(path.ends_with("/imc_rs"))p.push_back(at(652,570+float(n)*48,listLeft+(396+float(n)*35)*listScale,focusLine(),listScale*.78f)); // also in the line
        return p;
    }
    if(is("imc_focus/imc_focus_bpm_text")){auto p=at(198,706,panel,176+jacket+(extra?166.f:172.f),1.6f);p.paint=0xffffe27a;return {p};}
    if(is("imc_focus/imc_pc_favorite"))                                // the star, at the end of the line like those of the others
        return {at((area.left+area.right)/2,(area.top+area.bottom)/2,listLeft+520*listScale,focusLine()-4,listScale)};
    if(is("imc_focus/imc_music_")||is("imc_focus/imc_tag")||is("imc_focus/imc_unlock"))return {at(258,458,panel-jacket/2-7,152,1.5f)}; // signs: EXTRA, NEW, a place in the ranking, keys
    if(is("imc_focus"))return {at(137,595,panel,176+jacket/2,jacket/196)}; // signs around the jacket
    if(is("imc_scroll/")||path=="imc_scroll")return {at(area.left,175,listLeft-30,kFirstLine-30,1.1f)};
    return {middle()};
}
Placement Layout::shout(const Area& area)const{
    if(area.right-area.left>700&&area.plain)return {float(window.cx)/720,1.3f*unit,0,(560-612*1.3f)*unit,1};
    return at(360,612,wide/2,560,1.5f);
}
Places Layout::result(const std::string& path,const Area& area)const{
    const auto is=[&](const char* begin){return path.starts_with(begin);};
    const float scale=std::min(1.5f,520*listScale/600),middle_=listLeft+260*listScale;
    if(is("imc_playresult"))return {at(310,620,middle_,700,scale)};
    if(is("imc_music_info")){      // the band behind the song goes, the ribbon with the difficulty lies under its title
        if(area.right-area.left>700)return {};
        return {at(500,280,panel,176+jacket+192,std::min(1.6f,panelScale))};
    }
    if(is("imc_play"))return {at(364,347,middle_,232,scale*1.15f)};
    if(is("UNIQUE_")||is("imc_next"))return {shout(area)};
    return {at(360,580,middle_,(kHeader+kFooter)/2,1.2f)};
}
Places Layout::mode(const std::string& path,const Area& area)const{
    if(path.starts_with("imc_tab"))return {modeTabs()};
    if(path.starts_with("imc_slmode")||path.starts_with("imc_scroll_dds"))return {modeContent()};
    if(area.right-area.left>700&&area.bottom<300)return {};            // the band behind the song: here it has the panel
    return {shout(area)};                                              // "Let's groove"
}
Places Layout::clip(const std::string& movie,const std::string& path,const Area& area)const{
    if(arcade())return {middle()};
    if(!framed){
        auto p=middle();
        if(path.starts_with("imc_foot"))p.hidden=true;
        // What covers the whole screen or lies across it goes on to the edges of the window.
        if((area.right-area.left>700&&area.plain)||path.starts_with("imc_insert/imc_insert_base")||(path.starts_with("imc_title")&&area.right-area.left>600)){p.scaleX=float(window.cx)/720;p.x=0;}
        return {p};
    }
    if(movie.starts_with("common")&&!path.starts_with("imc_foot"))return common(path,area);
    if(auto places=frame(path,area);!places.empty())return places;
    if(kind==MUSIC)return music(path,area);
    if(kind==MODE)return mode(path,area);
    if(kind==RESULT)return result(path,area);
    if(area.right-area.left>700&&(area.plain||area.bottom-area.top<100)){ // a band across the whole screen
        auto p=content();
        p.scaleX=float(window.cx)/720;p.x=0;p.cut=false;
        return {p};
    }
    return {content()};
}
bool Layout::above(const std::string& movie,const std::string& path)const{return kind==RESULT&&movie.starts_with("result")&&path.starts_with("UNIQUE_");}
bool Layout::playNavigator(int index)const{
    if(navigator<0||(index!=navigator&&index!=navigator+1&&index!=navigator-1))return false;
    if(index==navigator-1)return tapeCall(index).width==1024;         // the band for the navigator's words: beneath() has another
    playAt(index,at(720,1280,right+between(16,0,(figure-1.08f)/.87f),1280,figure),window);
    return true;
}
void Layout::playText(int index,int quad,const FlatCall& call,int line)const{
    if(size_t(quad)>=call.quads.size())return;
    const auto& q=call.quads[size_t(quad)];
    const auto& s=sheetOf(call.picture);
    const auto& e=line==0?s.title:line==1?s.artist:s.source;
    if(e.to<=e.from)return;
    const float y[]={56,103,138},by=std::min(panelScale,1.8f);
    playAt(index,at(q.left+(e.from+e.to)/2,(q.top+q.bottom)/2,panel,176+jacket+y[line],line==2?by*.95f:by),window,{quad*2,quad*2+2});
}
void Layout::playJacket(const FlatCall& call,int quad)const{
    drawJacket(jacketFor(call.picture,jacket*unit),panel*unit,(176+jacket/2)*unit,jacket*unit,call.quads[size_t(quad)].alpha);
}
bool Layout::playMusic(int index,const FlatCall& call)const{
    if(!call.flat){                // stripes, and the globe of lines
        if(call.shapes>100){
            playAt(index,at(360,640,panel,176+jacket/2,1.18f),window);
            playAt(index,at(360,640,listLeft+430*listScale,focusLine(),1.25f,.6f),window);
        }
        return true;
    }
    if(playNavigator(index))return true;
    if(index==focusCall){
        playJacket(call,0);
        for(int n=1;n<4;++n)playText(index,n,call,n-1);
        if(call.quads.size()>4)playAt(index,at(482,642,panel,890,panelScale),window,{8,10});
        playAt(index,at(251,484,listLeft+16*listScale,focusLine(),listScale),window,{2,4}); // the title in its line
        return true;
    }
    if(call.quads.size()==1&&std::abs(call.left-20)<2&&std::abs(call.top-438)<2&&std::abs(call.bottom-550)<2){
        playAt(index,at(68,494,panel-jacket/2-52,between(200,290,(392-jacket)/102),1.35f),window); // "recommended" or "level 15", at the jacket and clear of the tabs
        return true;
    }
    if(call.width>=256&&!call.quads.empty()){ // titles of songs and names of folders, a rectangle for each line
        for(int n=0;n<int(call.quads.size());++n){
            const auto& q=call.quads[size_t(n)];
            const float h=q.bottom-q.top;
            const std::pair one{n*2,n*2+2};
            if(h>40||h<30){tellStray(call);playAt(index,middle(),window,one);}
            else if(q.right-q.left>300)playAt(index,row(q.top-17,q.left+2),window,one);
            else if(std::abs(q.top-536)<1&&std::abs(q.left-330)<1){    // the folder in the focus
                playAt(index,folderPanel(),window,one);
                playAt(index,at(q.left+128,q.top+16,listLeft+260*listScale,focusLine(),listScale),window,one);
            }else playAt(index,row(q.top-16,q.left-133),window,one);   // names of folders begin 133 pixels from the line
        }
        return true;
    }
    return false;
}
bool Layout::playMode(int index,const FlatCall& call)const{
    if(!call.flat){
        if(call.shapes>100)playAt(index,at(360,640,panel,176+jacket/2,1.18f),window);
        if(call.shapes>100)playAt(index,at(360,640,listLeft+330*listScale,focusLine(),1.25f,.6f),window);
        if(call.shapes<=2)playAt(index,kind==RESULT?at(500,280,panel,176+jacket+192,std::min(1.6f,panelScale)):call.top>400?modeContent():modeTabs(),window); // pictures of items, skins and sounds
        return true;
    }
    if(playNavigator(index))return true;
    if(call.width!=512||call.height!=256||call.quads.size()!=1)return false;
    const auto& q=call.quads[0];
    const float w=q.right-q.left,h=q.bottom-q.top;
    if(std::abs(w-98)<1&&std::abs(h-98)<1)playJacket(call,0);
    else if(std::abs(w-374)<1)playText(index,0,call,h>30?0:1);
    else if(std::abs(w-314)<1)playText(index,0,call,2);
    else return false;
    return true;
}
void Layout::play(int index,const FlatCall& call)const{
    if(arcade()){playAt(index,middle(),window);return;}
    if(call.flat&&!call.picture&&call.quads.size()==1&&call.right-call.left>700&&call.bottom-call.top>1200){ // a color over the whole screen
        playAt(index,{float(window.cx+8)/720,unit*1.01f,-4,-4},window);
        return;
    }
    if(call.flat&&call.picture&&call.quads.size()==1&&call.right-call.left>700&&call.bottom-call.top>1200){ // a picture over it
        playEdges(index,middle(),window);
        playAt(index,middle(),window);
        return;
    }
    // The sign of a new tab, over the list.
    if(kind==MUSIC&&index!=navigator&&call.flat&&call.width>=256&&call.quads.size()==1&&call.bottom-call.top>60&&call.top>150&&call.bottom<460){
        playAt(index,at(call.left,(call.top+call.bottom)/2,listLeft-26,kFirstLine+30,1.2f),window);
        return;
    }
    if(kind==MUSIC&&playMusic(index,call))return;
    if((kind==MODE||kind==RESULT)&&playMode(index,call))return;
    if(!call.flat&&call.shapes==40){                                   // the stripes go across the whole window
        if(!framed)playAt(index,{unit*wide/720*3,unit,(wide/2-360*wide/720*3)*unit,0},window);
        return;
    }
    if(framed&&playNavigator(index))return;
    if(listed)tellStray(call);
    playAt(index,!call.flat&&call.shapes>100?at(360,640,wide/2,600,1.1f):framed?content():middle(),window);
}
void Layout::beneath()const{
    if(!framed)return;
    const Ribbons draw(realDevice(),unit);
    draw.header(wide,kHeader,light);
    // The box around the number of the song begins at the edge of the window.
    if(numbered)draw.band(0,kHeader/2-24*1.42f,listLeft-12*1.42f+.5f,48*1.42f,0xff1a0f5e,0xff1a0f5e);
    draw.footer(wide,kFooter,light);
    if((kind!=MUSIC&&kind!=MODE&&kind!=RESULT)||!listed)return;
    if(kind==MUSIC){
        draw.focus(listLeft,focusLine(),520*listScale,kLineStep*.92f,light,folder);
        if(folder)return;
    }
    const float middle_=176+jacket/2,r=jacket*.70f;
    std::vector<Ribbons::Point> hexagon;
    for(int i=0;i<6;++i){const float a=float(i)*1.04719755f-1.5707963f;hexagon.push_back({panel+std::cos(a)*r,middle_+std::sin(a)*r,0xffffa63a});}
    draw.line(hexagon,5,true);
    const float half=jacket/2+7;
    draw.band(panel-half,middle_-half,half*2,half*2,0xfffff8e4,0xffffe8d0);
    draw.band(panel-jacket/2,176,jacket,jacket,0xff090213,0xff090213); // as in the game, which takes the jacket away before the rest
}
}
