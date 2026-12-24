/**
 * @file
 * The records page, see `records.hpp`.
 */
#include "../flow/flow.hpp"
#include "../../decomp/src/flow.h"
#include "../../decomp/src/selectmusic.h"
#include "favorites.hpp"
#include "finder.hpp"
#include "pages.hpp"
#include "records.hpp"
#include <ctime>
#include <iterator>

namespace pc {
namespace {
constexpr int kDifficulties=4,     ///< Simple, Normal, Hard, Extra.
    kLevels=15,                    ///< The highest level that is shown, as in the song list.
    kRanks=8,                      ///< S++ to E.
    kNoRank=kRanks,                ///< Chart::rank without a play.
    kShown=9;                      ///< Charts on the page at once.
const wchar_t* const kNames[]={L"Simple",L"Normal",L"Hard",L"Extra"}; ///< The difficulties.
constexpr unsigned kColors[]={0xff6fd3ff,0xffffe27a,0xffff7a6b,0xffc08bff}; ///< Their colors, as in the finder.
const wchar_t* const kRankNames[]={L"S++",L"S+",L"S",L"A",L"B",L"C",L"D",L"E",L"–"}; ///< The ranks, then none.

/** What the card says about a chart. */
struct Chart {
    int song,                      ///< Song id.
        difficulty,                ///< 0 to 3.
        level,                     ///< 1 to #kLevels.
        rank;                      ///< Index of #kRankNames.
    unsigned plays,                ///< Times played.
        clears,                    ///< Times cleared.
        noMisses,                  ///< Times with NO MISS.
        fullChains,                ///< Times with FULL CHAIN.
        perfects,                  ///< Times with PERFECT.
        score,                     ///< Best score.
        chain,                     ///< Longest chain.
        adlibs;                    ///< Most AD-LIBs.
    int when;                      ///< When the best score was set, in seconds since 1970. 0 for unknown.
};
/** A song of the page. */
struct Song {
    std::wstring title,            ///< Its title.
        artist,                    ///< Its artist.
        order;                     ///< What it is sorted by.
};
/** Reads a chart from the card. */
Chart readChart(int song,int d){
    auto* card=CurrentSession();
    Chart c{song,d,std::clamp(Avatars()->Song(song)->level[d],1,kLevels),kNoRank};
    if(auto* row=card->ChartRecord(song,d)){
        const auto& r=row->entry.chart;
        c.plays=r.plays;c.clears=r.clears;c.noMisses=r.noMisses;c.fullChains=r.fullChains;c.perfects=r.perfects;
        if(c.plays)c.rank=r.medal==2?0:r.medal==1?1:2+std::clamp(r.rank,0,5);
    }
    if(auto* row=card->BestRecord(song,d)){
        const auto& r=row->entry.best;
        c.score=r.score;c.chain=r.chain;c.adlibs=r.adlibs;c.when=r.scoreTime;
    }
    return c;
}
/** A number with a comma after every third digit. */
std::wstring number(unsigned long long n){
    auto s=std::to_wstring(n);
    for(int i=int(s.size())-3;i>0;i-=3)s.insert(size_t(i),1,L',');
    return s;
}
/** A day as 2026-12-31, by the clock of this computer. Empty when it is not known. */
std::wstring day(int when){
    const time_t t=unsigned(when);
    tm at{};
    wchar_t out[16]{};
    if(!when||localtime_s(&at,&t)||!wcsftime(out,std::size(out),L"%Y-%m-%d",&at))return {};
    return out;
}
/** Everything about one song. */
class SongPage:public Page {
    Song song;                     ///< Its texts.
    std::vector<Chart> charts;     ///< Its charts.
    int at=0;                      ///< The chosen one.
public:
    /** Shows a song. `chosen` is the chart to begin with. */
    SongPage(Song s,std::vector<Chart> all,int chosen):song(std::move(s)),charts(std::move(all)){
        for(size_t i=0;i<charts.size();++i)if(charts[i].difficulty==chosen)at=int(i);
    }
    bool update(const Moves& m)override{
        const int many=int(charts.size());
        if(m.back){beep("SE_CANCEL");closePage();return true;}
        if(m.up||m.down){at=(at+(m.up?many-1:1))%many;beep("SE_MOVE");return true;}
        if(!m.button)return false;
        const auto& c=charts[size_t(at)];
        if(goToSong(c.song,c.difficulty))beep("SE_KETTEI");
        else{beep("SE_CANCEL");closePage();}
        return true;
    }
    void draw(Sheet& s)override{
        s.box(30,50,660,1180,PAINT_BACK,24,PAINT_PINK);
        s.write(song.title,360,70,34,PAINT_PINK,SIDE_MIDDLE,true,600);
        s.write(song.artist,360,120,22,PAINT_SOFT,SIDE_MIDDLE,false,600);
        for(size_t i=0;i<charts.size();++i){
            const auto& c=charts[i];
            const float y=170.f+float(i)*236;
            const bool on=int(i)==at;
            s.box(60,y,600,224,on?PAINT_ROW:PAINT_FIELD,14,on?PAINT_PINK:0);
            s.write(std::wstring(kNames[c.difficulty])+L"  "+std::to_wstring(c.level),84,y+12,28,kColors[c.difficulty],SIDE_LEFT,true);
            if(!c.plays){s.write(L"Not played yet",360,y+100,24,PAINT_SOFT,SIDE_MIDDLE);continue;}
            s.write(day(c.when),636,y+18,20,PAINT_SOFT,SIDE_RIGHT);
            s.write(number(c.score),84,y+52,40,PAINT_WHITE,SIDE_LEFT,true);
            s.write(kRankNames[c.rank],636,y+52,40,PAINT_YELLOW,SIDE_RIGHT,true);
            const std::pair<const wchar_t*,unsigned> parts[]={{L"Played",c.plays},{L"Cleared",c.clears},{L"No miss",c.noMisses},{L"Full chain",c.fullChains},
                {L"Perfect",c.perfects},{L"Longest chain",c.chain},{L"AD-LIBs",c.adlibs}};
            for(int k=0;k<int(std::size(parts));++k){
                const float x=k<4?84.f+float(k)*140:84.f+float(k-4)*187;
                const float row=y+(k<4?112.f:166.f);
                s.write(parts[k].first,x,row,17,PAINT_SOFT);
                s.write(number(parts[k].second),x,row+20,24,PAINT_WHITE);
            }
        }
        s.write(canFind()?L"Button: go to this song.":L"Button: back.",360,1190,19,PAINT_SOFT,SIDE_MIDDLE);
    }
};
/** The page. Its choices stay for the next time. */
class Records:public Page {
    /** The views. */
    enum View {VIEW_NUMBERS,VIEW_LEVELS,VIEW_CHARTS,VIEW_COUNT};
    /** Which charts the list shows. */
    enum Show {SHOW_PLAYED,SHOW_NOT_PLAYED,SHOW_NOT_CLEARED,SHOW_NO_CHAIN,SHOW_CHAIN,SHOW_FAVORITE,SHOW_ALL,SHOW_COUNT};
    /** What the list is sorted by. */
    enum Sort {SORT_NEW,SORT_BEST,SORT_WORST,SORT_PLAYS,SORT_LEVEL,SORT_TITLE,SORT_KINDS};
    static inline int view=VIEW_NUMBERS, ///< The #View.
        show=SHOW_PLAYED,          ///< The #Show.
        difficulty=-1,             ///< 0 to 3, or -1 for any.
        level=0,                   ///< The level, 0 for any.
        sort=SORT_NEW;             ///< The #Sort.
    std::vector<Chart> all;        ///< Every chart that there is to play.
    std::map<int,Song> songs;      ///< Their songs, by id.
    std::vector<const Chart*> list; ///< Those that the list shows.
    int at=0;                      ///< The chosen line: 0 the view, then its choices, then the charts.
    /** Lines above the charts in this view. */
    static int choices(){return view==VIEW_NUMBERS?1:view==VIEW_LEVELS?2:5;}
    /** Whether the list shows a chart. */
    static bool fits(const Chart& c){
        if((difficulty>=0&&c.difficulty!=difficulty)||(level&&c.level!=level))return false;
        switch(show){
        case SHOW_PLAYED:return c.plays>0;
        case SHOW_NOT_PLAYED:return !c.plays;
        case SHOW_NOT_CLEARED:return !c.clears;
        case SHOW_NO_CHAIN:return !c.fullChains;
        case SHOW_CHAIN:return c.fullChains>0;
        case SHOW_FAVORITE:return isFavorite(c.song);
        }
        return true;
    }
    /** Makes the list again. */
    void find(){
        list.clear();
        for(auto& c:all)if(fits(c))list.push_back(&c);
        // `all` is in the order of titles, and stays so among equals.
        std::stable_sort(list.begin(),list.end(),[](const Chart* a,const Chart* b){
            switch(sort){
            case SORT_NEW:return unsigned(a->when)>unsigned(b->when);
            case SORT_BEST:return a->score>b->score;
            case SORT_WORST:return a->score<b->score;
            case SORT_PLAYS:return a->plays>b->plays;
            case SORT_LEVEL:return a->level>b->level;
            }
            return false;
        });
        at=std::min(at,choices()-1+(view==VIEW_CHARTS?int(list.size()):0));
        if(view==VIEW_CHARTS)flow::note("Records: view %d %d %d %d, %d charts, first %d %d",show,difficulty,level,sort,int(list.size()),
                                        list.empty()?-1:list[0]->song,list.empty()?-1:list[0]->difficulty);
    }
    /** Changes a number in a ring. */
    static void turn(int& value,int by,int least,int most){value+=by;if(value<least)value=most;if(value>most)value=least;}
    /** Writes a line with a choice. */
    void choice(Sheet& s,int line,float y,const wchar_t* name,const std::wstring& value){
        const bool on=at==line;
        if(on)s.box(60,y,600,42,PAINT_ROW,10,PAINT_PINK);
        s.write(name,80,y+5,23,on?PAINT_WHITE:PAINT_SOFT);
        s.write(on?L"‹  "+value+L"  ›":value,640,y+5,23,PAINT_YELLOW,SIDE_RIGHT);
    }
    /** The view with numbers by difficulty. */
    void drawNumbers(Sheet& s){
        /** The sums of a column. */
        struct Sum {unsigned long long parts[6]{},ranks[kRanks]{},score=0,plays=0;} sums[kDifficulties+1];
        const Chart *most=nullptr,*newest=nullptr;
        for(auto& c:all){
            for(auto* t:{&sums[c.difficulty],&sums[kDifficulties]}){
                const bool parts[]={true,c.plays>0,c.clears>0,c.noMisses>0,c.fullChains>0,c.perfects>0};
                for(int i=0;i<6;++i)t->parts[i]+=parts[i];
                if(c.rank<kRanks)++t->ranks[c.rank];
                t->score+=c.score;
                t->plays+=c.plays;
            }
            if(c.plays&&(!most||c.plays>most->plays))most=&c;
            if(c.when&&(!newest||unsigned(c.when)>unsigned(newest->when)))newest=&c;
        }
        const auto x=[](int d){return 290.f+float(d)*89;};
        float y=205;
        for(int d=0;d<=kDifficulties;++d)s.write(d<kDifficulties?kNames[d]:L"All",x(d),y,20,d<kDifficulties?kColors[d]:PAINT_WHITE,SIDE_RIGHT,true);
        y+=36;
        const auto row=[&](const wchar_t* name,auto value,bool strong=false){
            s.write(name,70,y,22,strong?PAINT_WHITE:PAINT_SOFT);
            for(int d=0;d<=kDifficulties;++d)s.write(value(sums[d]),x(d),y,22,PAINT_WHITE,SIDE_RIGHT,strong);
            y+=38;
        };
        static const wchar_t* const names[]={L"Charts",L"Played",L"Cleared",L"No miss",L"Full chain",L"Perfect"};
        for(int i=0;i<6;++i)row(names[i],[i](const Sum& t){return number(t.parts[i]);},i==2);
        row(L"Cleared in %",[](const Sum& t){return t.parts[0]?std::to_wstring(t.parts[2]*100/t.parts[0]):L"–";});
        y+=14;
        for(int i=0;i<kRanks;++i)row((std::wstring(L"Rank ")+kRankNames[i]).c_str(),[i](const Sum& t){return number(t.ranks[i]);});
        y+=14;
        row(L"Average score",[](const Sum& t){return t.parts[1]?std::to_wstring(t.score/t.parts[1]/1000)+L"k":L"–";});
        row(L"Times played",[](const Sum& t){return t.plays<100000?number(t.plays):number(t.plays/1000)+L"k";});
        y+=24;
        const auto name=[&](const Chart& c){return songs[c.song].title+L"  ("+kNames[c.difficulty]+L")";};
        if(most){
            s.write(L"Played most, "+number(most->plays)+(most->plays==1?L" time":L" times"),70,y,19,PAINT_SOFT);
            s.write(name(*most),70,y+26,25,PAINT_YELLOW,SIDE_LEFT,true,580);
            y+=76;
        }
        if(newest){
            s.write(L"Newest best score, "+number(newest->score)+L" on "+day(newest->when),70,y,19,PAINT_SOFT);
            s.write(name(*newest),70,y+26,25,PAINT_YELLOW,SIDE_LEFT,true,580);
        }
        if(!most)s.write(L"Finish a song, and your records begin here.",360,y,22,PAINT_YELLOW,SIDE_MIDDLE);
    }
    /** The view with a bar for each level. */
    void drawLevels(Sheet& s){
        choice(s,1,185,L"Difficulty",difficulty<0?L"Any":kNames[difficulty]);
        float y=262;
        s.write(L"Level",112,y-22,17,PAINT_FAINT,SIDE_RIGHT);
        s.write(L"cleared",640,y-22,17,PAINT_FAINT,SIDE_RIGHT);
        for(int l=1;l<=kLevels;++l,y+=56){
            int charts=0,played=0,cleared=0,chains=0;
            for(auto& c:all)if(c.level==l&&(difficulty<0||c.difficulty==difficulty)){++charts;played+=c.plays>0;cleared+=c.clears>0;chains+=c.fullChains>0;}
            s.write(std::to_wstring(l),112,y+4,26,charts?PAINT_WHITE:PAINT_FAINT,SIDE_RIGHT,true);
            s.box(136,y+8,370,26,PAINT_FIELD);
            if(!charts)continue;
            const auto bar=[&](int n,unsigned color){if(n)s.box(136,y+8,370*float(n)/float(charts),26,color);};
            bar(played,0xff5b4a86);
            bar(cleared,0xff6fd3ff);
            bar(chains,PAINT_YELLOW);
            s.write(std::to_wstring(cleared)+L" / "+std::to_wstring(charts),640,y+6,22,cleared==charts?PAINT_YELLOW:PAINT_WHITE,SIDE_RIGHT,cleared==charts);
        }
        const std::pair<const wchar_t*,unsigned> keys[]={{L"full chain",PAINT_YELLOW},{L"cleared",0xff6fd3ff},{L"played",0xff5b4a86}};
        for(int i=0;i<3;++i){
            s.box(140.f+float(i)*160,1120,18,18,keys[i].second);
            s.write(keys[i].first,166.f+float(i)*160,1116,19,PAINT_SOFT);
        }
    }
    /** The view with the list of charts. */
    void drawCharts(Sheet& s){
        static const wchar_t* const shows[]={L"Played",L"Not played",L"Not cleared",L"No full chain",L"Full chain",L"Favorites",L"All"};
        static const wchar_t* const sorts[]={L"Newest best score",L"Highest score",L"Lowest score",L"Played most",L"Level",L"Title"};
        choice(s,1,180,L"Show",shows[show]);
        choice(s,2,224,L"Difficulty",difficulty<0?L"Any":kNames[difficulty]);
        choice(s,3,268,L"Level",level?std::to_wstring(level):L"Any");
        choice(s,4,312,L"Sort by",sorts[sort]);
        const int many=int(list.size());
        s.write(number(unsigned(many))+(many==1?L" chart":L" charts"),360,364,20,PAINT_SOFT,SIDE_MIDDLE);
        const int top=std::clamp(at-choices()-kShown/2,0,std::max(0,many-kShown));
        for(int i=0;i<kShown&&top+i<many;++i){
            const auto& c=*list[size_t(top+i)];
            const float y=398.f+float(i)*84;
            const bool on=at-choices()==top+i;
            if(on)s.box(60,y,600,80,PAINT_ROW,10,PAINT_PINK);
            s.write(songs[c.song].title,80,y+6,26,on?PAINT_WHITE:PAINT_SOFT,SIDE_LEFT,on,350);
            const auto kind=std::wstring(kNames[c.difficulty])+L" "+std::to_wstring(c.level);
            s.write(kind,80,y+45,19,kColors[c.difficulty],SIDE_LEFT,true);
            if(!c.plays){s.write(L"Not played",640,y+26,20,PAINT_FAINT,SIDE_RIGHT);continue;}
            s.write(number(c.plays)+(c.plays==1?L" play":L" plays")+L"   "+(c.perfects?L"Perfect":c.fullChains?L"Full chain":c.noMisses?L"No miss":c.clears?L"Cleared":L"Not cleared"),
                    180,y+46,18,PAINT_SOFT,SIDE_LEFT,false,260);
            s.write(number(c.score),568,y+8,26,PAINT_WHITE,SIDE_RIGHT,true);
            s.write(kRankNames[c.rank],640,y+8,26,PAINT_YELLOW,SIDE_RIGHT,true);
            s.write(day(c.when),640,y+46,18,PAINT_SOFT,SIDE_RIGHT);
        }
        s.write(L"Left and right: nine charts further. Button: more about the song.",360,1180,19,PAINT_SOFT,SIDE_MIDDLE);
    }
public:
    /** Reads the card. */
    Records(){
        std::vector<std::pair<std::wstring,int>> ids;
        // Not the session's list of songs: the game only makes that when the player has chosen a kind of game.
        for(int id=0;id<=Avatars()->lastSong;++id){
            const auto* s=Avatars()->Song(id);
            if(!s||s->kind==3||!flow::playableCharts(id))continue;
            songs[id]={gameText(s->title),gameText(s->artist),plainText(gameText(s->sortKey))};
            ids.push_back({songs[id].order,id});
        }
        std::sort(ids.begin(),ids.end());
        for(auto& [order,id]:ids)for(int d=0;d<kDifficulties;++d){
            const auto* name=Avatars()->Song(id)->chart[d];
            if(name&&*name&&(d<3||flow::playableCharts(id)==2))all.push_back(readChart(id,d));
        }
        unsigned long long plays=0,score=0;
        int played=0,cleared=0,chains=0;
        for(auto& c:all){plays+=c.plays;score+=c.score;played+=c.plays>0;cleared+=c.clears>0;chains+=c.fullChains>0;}
        flow::note("Records: %d songs, %d charts, %d played, %d cleared, %d full chains, %llu plays, %llu points",int(songs.size()),int(all.size()),
                   played,cleared,chains,plays,score);
        find();
    }
    bool update(const Moves& m)override{
        if(m.back){beep("SE_CANCEL");closePage();return true;}
        const int first=choices(),last=first-1+(view==VIEW_CHARTS?int(list.size()):0);
        if(m.up||m.down){at=m.up?(at?at-1:last):(at<last?at+1:0);beep("SE_MOVE");return true;}
        if(m.left||m.right){
            const int by=m.left?-1:1;
            beep("SE_MOVE");
            if(at>=first){at=std::clamp(at+by*kShown,first,last);return true;}
            if(at==0)turn(view,by,0,VIEW_COUNT-1);
            else if(view==VIEW_LEVELS||at==2)turn(difficulty,by,-1,kDifficulties-1);
            else if(at==1)turn(show,by,0,SHOW_COUNT-1);
            else if(at==3)turn(level,by,0,kLevels);
            else turn(sort,by,0,SORT_KINDS-1);
            find();
            return true;
        }
        if(!m.button||view!=VIEW_CHARTS||list.empty())return false;
        if(at<first){at=first;beep("SE_MOVE");return true;}
        beep("SE_KETTEI");
        const auto chosen=*list[size_t(at-first)];
        std::vector<Chart> same;
        for(auto& c:all)if(c.song==chosen.song)same.push_back(c);
        openPage(std::make_unique<SongPage>(songs[chosen.song],std::move(same),chosen.difficulty));
        return true;
    }
    void draw(Sheet& s)override{
        s.box(30,50,660,1180,PAINT_BACK,24,PAINT_PINK);
        s.write(L"Records",360,66,34,PAINT_PINK,SIDE_MIDDLE,true);
        static const wchar_t* const names[]={L"Overview",L"By level",L"Charts"};
        choice(s,0,124,L"View",names[view]);
        if(view==VIEW_NUMBERS)drawNumbers(s);
        else if(view==VIEW_LEVELS)drawLevels(s);
        else drawCharts(s);
    }
};
}
bool hasRecords(){return canMark()&&!flow::hasTask("CGameMainTask");}
void openRecords(){if(hasRecords())openPage(std::make_unique<Records>());}
}
