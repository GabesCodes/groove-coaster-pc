/**
 * @file
 * The page that finds songs, see `finder.hpp`.
 */
#include "theme.hpp"
#include "../flow/flow.hpp"
#include "../../decomp/src/flow.h"
#include "../../decomp/src/selectmusic.h"
#include "choices.hpp"
#include "favorites.hpp"
#include "finder.hpp"
#include "pages.hpp"
#include "records.hpp"
#include "store.hpp"
#include <utility>

namespace pc {
namespace {
std::vector<int> songs;            ///< Songs of the open list. Empty without one.
int found=-1;                      ///< See foundSong().
constexpr int kShown=10;           ///< Songs on the page at once.

/** A song with what the search looks at. */
struct Entry {
    int id;                        ///< Its id.
    std::wstring title,            ///< Its title.
        artist,                    ///< Its artist.
        words,                     ///< Title, artist and reading, see plainText().
        order;                     ///< What it is sorted by.
};
/** The page. Its choices stay for the next time. */
class Finder:public Page {
    static inline std::wstring text; ///< What was typed.
    static inline int reached=REACHED_ALL, ///< Which charts are shown, a #Reached.
        difficulty=-1,             ///< 0 to 3, or -1 for any.
        level=0;                   ///< Their level, 0 for any.
    const std::function<void(int,int)> pick; ///< Gets what was chosen. Empty: the song list goes there.
    const int reachedBefore=reached; ///< #reached for the song list, while a chart is picked.
    const bool withChart;          ///< #pick wants a difficulty too.
    bool picked=false;             ///< A chart was picked, so the page closes.
    std::vector<Entry> all;        ///< All songs of the list, sorted.
    std::vector<const Entry*> shown; ///< Those that fit.
    int at=0;                      ///< The chosen line: 0 text, 1 to 3 the choices, from 4 on the songs.
    /** Whether a chart fits the choices. */
    bool fits(const Entry& e,int d)const{
        const auto* song=Avatars()->Song(e.id);
        auto* card=CurrentSession();
        if(!song->chart[d]||!*song->chart[d]||(d==3&&!card->HasExtra(unsigned(e.id))))return false;
        if(level&&std::min(song->level[d],15)!=level)return false;
        switch(reached){
        case REACHED_NOT_PLAYED:return !card->PlayCount(e.id,d);
        case REACHED_NOT_CLEARED:return !card->ClearCount(e.id,d);
        case REACHED_NO_CHAIN:return !card->FullChainCount(e.id,d);
        case REACHED_FAVORITE:return isFavorite(e.id);
        }
        return true;
    }
    /** Finds the songs again. */
    void find(){
        const auto wanted=plainText(text);
        shown.clear();
        for(auto& e:all){
            if(!wanted.empty()&&e.words.find(wanted)==e.words.npos)continue;
            int charts=0,good=0;
            for(int d=0;d<4;++d)if(difficulty<0||d==difficulty){
                const auto* name=Avatars()->Song(e.id)->chart[d];
                if(name&&*name&&(d<3||CurrentSession()->HasExtra(unsigned(e.id))))++charts;
                good+=fits(e,d);
            }
            // Without a difficulty "not played" and "not cleared" mean the whole song, unless a level is asked for.
            const bool whole=difficulty<0&&!level&&(reached==REACHED_NOT_PLAYED||reached==REACHED_NOT_CLEARED||reached==REACHED_NO_CHAIN);
            if(whole?good==charts&&charts:good>0)shown.push_back(&e);
        }
        at=std::min(at,3+int(shown.size()));
    }
    /** Changes a number in a ring. */
    static void turn(int& value,int by,int least,int most){value+=by;if(value<least)value=most;if(value>most)value=least;}
    /** Asks for the difficulty of a song, then gives both to #pick. */
    void askDifficulty(int id){
        openPage(std::make_unique<Menu>(gameText(Avatars()->Song(id)->title),[this,id]{
            std::vector<Row> rows;
            for(int d=0;d<4;++d)if(chartThere(id,d)&&(d<3||CurrentSession()->HasExtra(unsigned(id))))
                rows.push_back({difficultyName(d),L"Level "+std::to_wstring(std::min(Avatars()->Song(id)->level[d],15)),L"",[this,id,d]{pick(id,d);picked=true;closePage();},{}});
            rows.push_back({L"Back",L"",L"",[]{closePage();},{}});
            return rows;
        }));
    }
    /** All songs that can be picked: the tutorials, kinds 5 to 7, are no songs of the list. */
    static std::vector<int> everySong(){
        std::vector<int> out;
        for(int id=0;id<=Avatars()->lastSong;++id)if(const auto* s=Avatars()->Song(id);s&&(s->kind<5||s->kind>7)&&chartThere(id,0))out.push_back(id);
        return out;
    }
public:
    /** Collects the songs of the list, or every song when `p` wants one. */
    explicit Finder(std::function<void(int,int)> p={},bool wantsChart=true):pick(std::move(p)),withChart(wantsChart){
        for(int id:pick?everySong():songs){
            const auto* s=Avatars()->Song(id);
            if(!s||s->kind==3)continue;
            Entry e{id,gameText(s->title),gameText(s->artist),{},{}};
            e.words=plainText(e.title)+L"\n"+plainText(e.artist)+L"\n"+plainText(gameText(s->sortKey));
            e.order=plainText(gameText(s->sortKey));
            all.push_back(std::move(e));
        }
        std::stable_sort(all.begin(),all.end(),[](auto& a,auto& b){return a.order<b.order;});
        if(pick){
            text.clear();
            reached=std::any_of(all.begin(),all.end(),[](auto& e){return isFavorite(e.id);})?REACHED_FAVORITE:REACHED_ALL;
        }
        find();
    }
    ~Finder()override{if(pick)reached=reachedBefore;}
    bool types()const override{return true;}
    bool update(const Moves& m)override{
        if(picked){closePage();return true;}
        if(m.back){beep("SE_CANCEL");closePage();return true;}
        if(!m.typed.empty()){
            for(wchar_t c:m.typed){
                if(c==8){if(!text.empty())text.pop_back();}
                else if(text.size()<40)text+=c;
            }
            at=0;
            find();
            return true;
        }
        const int last=3+int(shown.size());
        if(m.up||m.down){at=m.up?(at?at-1:last):(at<last?at+1:0);beep("SE_MOVE");return true;}
        if(m.left||m.right){
            const int by=m.left?-1:1;
            switch(at){
            case 0:text.clear();break;
            case 1:turn(reached,by,0,REACHED_COUNT-1);if(reached==REACHED_FAVORITE&&!canMark())turn(reached,by,0,REACHED_COUNT-1);break;
            case 2:turn(difficulty,by,-1,3);break;
            case 3:turn(level,by,0,15);break;
            default:at=std::clamp(at+by*kShown,4,last);beep("SE_MOVE");return true;
            }
            beep("SE_MOVE");
            find();
            return true;
        }
        if(!m.button)return false;
        if(at<4){if(!shown.empty()){at=4;beep("SE_MOVE");}return true;}
        const int id=shown[size_t(at-4)]->id;
        beep("SE_KETTEI");
        if(pick){
            if(!withChart){pick(id,-1);closePage();}
            else if(difficulty<0||!chartThere(id,difficulty))askDifficulty(id);
            else{pick(id,difficulty);closePage();}
            return true;
        }
        flow::note("Found: song %d, one of %d",id,int(shown.size()));
        return goToSong(id,difficulty);
    }
    void draw(Sheet& s)override{
        theme::page(s,pick?L"Choose a song":L"Find a song");
        static const wchar_t* const kinds[]={L"All songs",L"Not played",L"Not cleared",L"No full chain",L"Favorites"};
        static const wchar_t* const names[]={L"Any",L"Simple",L"Normal",L"Hard",L"Extra"};
        theme::strip(s,135,54,at==0);
        s.write(text.empty()?L"Type a title or artist":text+(at==0?L"|":L""),80,145,26,text.empty()?PAINT_FAINT:PAINT_WHITE,SIDE_LEFT,false,560);
        const std::pair<const wchar_t*,std::wstring> choices[]={{L"Show",kinds[reached]},{L"Difficulty",names[difficulty+1]},
            {L"Level",level?std::to_wstring(level):L"Any"}};
        for(int i=0;i<3;++i){
            const float y=205.f+float(i)*50;
            const bool on=at==i+1;
            theme::strip(s,y,46,on);
            s.write(choices[i].first,80,y+6,24,on?PAINT_WHITE:PAINT_SOFT);
            s.write(on?L"‹  "+choices[i].second+L"  ›":choices[i].second,640,y+6,24,PAINT_YELLOW,SIDE_RIGHT);
        }
        s.write(std::to_wstring(shown.size())+(shown.size()==1?L" song":L" songs"),360,364,22,PAINT_SOFT,SIDE_MIDDLE);
        const int top=std::clamp(at-4-kShown/2,0,std::max(0,int(shown.size())-kShown));
        for(int i=0;i<kShown&&top+i<int(shown.size());++i){
            const auto& e=*shown[size_t(top+i)];
            const auto* song=Avatars()->Song(e.id);
            const float y=400.f+float(i)*74;
            const bool on=at-4==top+i;
            theme::strip(s,y,70,on);
            s.write(e.title,80,y+4,26,on?PAINT_WHITE:PAINT_SOFT,SIDE_LEFT,on,410);
            s.write(e.artist,80,y+40,18,PAINT_FAINT,SIDE_LEFT,false,410);
            // The levels, and what the player has reached on each chart.
            static const unsigned colors[]={0xff6fd3ff,0xffffe27a,0xffff7a6b,0xffc08bff};
            for(int d=0;d<4;++d){
                if(!song->chart[d]||!*song->chart[d]||(d==3&&!CurrentSession()->HasExtra(unsigned(e.id))))continue;
                const float x=522.f+float(d)*38;
                const bool faded=difficulty>=0&&d!=difficulty;
                s.write(std::to_wstring(std::min(song->level[d],15)),x,y+8,22,faded?PAINT_FAINT:colors[d],SIDE_MIDDLE,!faded);
                auto* card=CurrentSession();
                s.write(card->FullChainCount(e.id,d)?L"FC":card->ClearCount(e.id,d)?L"●":card->PlayCount(e.id,d)?L"○":L"·",x,y+38,16,PAINT_SOFT,SIDE_MIDDLE);
            }
        }
        s.write(L"●  cleared    FC  full chain    ○  played\nLeft and right: ten songs further. Button: "+std::wstring(pick?L"take it.":L"go there."),360,1184,19,PAINT_SOFT,SIDE_MIDDLE);
    }
};
}
std::wstring gameText(const char* s){
    if(!s||!*s)return {};
    std::wstring out(size_t(MultiByteToWideChar(932,0,s,-1,nullptr,0)),0);
    MultiByteToWideChar(932,0,s,-1,out.data(),int(out.size()));
    out.resize(wcslen(out.c_str()));
    return out;
}
std::wstring plainText(const std::wstring& s){
    if(s.empty())return {};
    const auto map=[](const std::wstring& in,DWORD how){
        std::wstring out(size_t(LCMapStringEx(LOCALE_NAME_INVARIANT,how,in.data(),int(in.size()),nullptr,0,nullptr,nullptr,0)),0);
        LCMapStringEx(LOCALE_NAME_INVARIANT,how,in.data(),int(in.size()),out.data(),int(out.size()),nullptr,nullptr,0);
        return out;
    };
    auto out=map(map(s,LCMAP_FULLWIDTH),LCMAP_HIRAGANA);
    out=map(map(out,LCMAP_HALFWIDTH),LCMAP_LOWERCASE);
    std::wstring apart(size_t(std::max(1,FoldStringW(MAP_COMPOSITE,out.data(),int(out.size()),nullptr,0))),0);
    apart.resize(size_t(FoldStringW(MAP_COMPOSITE,out.data(),int(out.size()),apart.data(),int(apart.size()))));
    std::erase_if(apart,[](wchar_t c){return iswspace(c)||(c>=0x300&&c<0x370);});
    return apart;
}
void listOpened(const std::vector<int>& ids){songs=ids;found=-1;}
void listClosed(){songs.clear();found=-1;}
bool canFind(){return !songs.empty()&&flow::hasTask("CSelectMusicTask");}
void openFinder(){if(canFind())openPage(std::make_unique<Finder>());}
void openPicker(std::function<void(int,int)> pick,bool charts){openPage(std::make_unique<Finder>(std::move(pick),charts));}
void rememberPlace(int tab,int song,int difficulty){
    if(canMark())set("list.place",std::to_string(tab)+" "+std::to_string(song)+" "+std::to_string(difficulty));
}
void lastPlace(unsigned short* tab,unsigned short* song,unsigned short* difficulty){
    int t=0,s=0,d=0;
    if(!canMark()||!opensLastFolder()||sscanf_s(settingText("list.place","").c_str(),"%d %d %d",&t,&s,&d)!=3)return;
    if(t<0||t>=SORT_COUNT||d<0||d>3||s<0||s>Avatars()->lastSong||!Avatars()->Song(s))return;
    *tab=static_cast<unsigned short>(t==SORT_RANDOM?SORT_GENRE:t);
    *song=static_cast<unsigned short>(s);
    *difficulty=static_cast<unsigned short>(d);
}
bool goToSong(int id,int difficulty){
    if(!canFind()||std::find(songs.begin(),songs.end(),id)==songs.end())return false;
    if(difficulty>=0)Options()->difficulty=difficulty;
    found=id;
    closePanel();
    return true;
}
int foundSong(){return std::exchange(found,-1);}
}
