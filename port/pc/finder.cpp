/**
 * @file
 * The page that finds songs, see `finder.hpp`.
 */
#include "theme.hpp"
#include "../flow/flow.hpp"
#include "../../decomp/src/flow.h"
#include "../../decomp/src/input.h"
#include "../../decomp/src/selectmusic.h"
#include "cast.hpp"
#include "choices.hpp"
#include "favorites.hpp"
#include "finder.hpp"
#include "keys.hpp"
#include "ownsongs.hpp"
#include "pages.hpp"
#include "shortcuts.hpp"
#include "panels.hpp"
#include "records.hpp"
#include "room.hpp"
#include "store.hpp"
#include <algorithm>
#include <utility>

namespace pc {
namespace {
std::vector<int> songs;            ///< Songs of the open list. Empty without one.
int found=-1;                      ///< See foundSong().

/** A song with what the search looks at. */
struct Entry {
    int id;                        ///< Its id.
    std::wstring title,            ///< Its title.
        artist,                    ///< Its artist.
        words,                     ///< Title, artist and reading, see plainText().
        order;                     ///< What it is sorted by.
};
/** What the page with the songs is for. */
enum Purpose {FOR_LIST,            ///< The song list goes there.
    FOR_ROOM,                      ///< A song for the queue of the room.
    FOR_CHART,                     ///< A song and a difficulty for somebody else.
    FOR_KEY,                       ///< A locked song, which a key opens.
    PURPOSES                       ///< Number of these.
};
/**
 * The page. One for the song list, for the queue of a room, for whoever wants a chart, and for songs that wait for a key. In a wide window the chosen song stands large
 * at the left and the list at the right, else the song is a strip above the list.
 */
class Finder:public Page {
    /** Where the cursor is. */
    enum Line {ON_TEXT,ON_CHOICES,ON_SONGS};
    /** What the page asks about a locked song. */
    enum Asking {ASK_NOTHING,      ///< Nothing, the player looks at the list.
        ASK_KEY,                   ///< Whether to use a key.
        ASK_PLAY                   ///< It is open now: whether to play it.
    };
    /** The choices above the list. */
    enum Choice {CHOICE_ALL,CHOICE_FAVORITES,CHOICE_CUSTOM,CHOICE_SHOW,CHOICE_DIFFICULTY,CHOICE_LEVEL,CHOICES};
    /** What stays for the next time. */
    struct Wish {
        std::wstring text;         ///< What was typed.
        bool favorites=false,      ///< Only favorites.
            custom=false;          ///< Only songs that players have made. Not with #favorites.
        int reached=REACHED_ALL,   ///< Which charts are shown, a #Reached.
            difficulty=-1,         ///< 0 to 3, or -1 for any.
            level=0,               ///< Their level, 0 for any.
            song=-1;               ///< The chosen song.
    };
    static inline Wish wishes[PURPOSES]; ///< One for each purpose.
    static inline unsigned wishRoom=0; ///< The room that the one for rooms is from, see roomVisit().
    const std::function<void(int,int)> pick; ///< Gets what was chosen. Empty: the song list goes there.
    const Purpose purpose;         ///< What for.
    Wish& wish;                    ///< The one for that.
    bool picked=false;             ///< Something was picked, so the page closes.
    std::vector<Entry> all;        ///< All songs, sorted.
    std::vector<const Entry*> shown; ///< Those that fit.
    bool made=false;               ///< There are songs that players have made, so there is a choice for them.
    int at=0,                      ///< The chosen one of these.
        line=ON_SONGS,             ///< A #Line.
        choice=CHOICE_ALL,         ///< The chosen one of these, a #Choice.
        open=-1,                   ///< The choice whose list is open, or -1.
        before=0,                  ///< What it was before that.
        chart=-1,                  ///< The chosen difficulty while the player chooses one, or -1.
        asking=ASK_NOTHING,        ///< An #Asking.
        turning=0,                 ///< A stick to the side waits for its partner: -1 or 1.
        waited=0,                  ///< For so many frames.
        both=0;                    ///< Frames for which both sticks are together.
    unsigned pictures=0,           ///< castCount() at that time.
        talked=0;                  ///< talkCount() at that time.
    static constexpr int kPatience=4, ///< Frames for #waited.
        kTogether=8;               ///< Frames for #both.
    static constexpr int kWide=12, ///< Songs in a wide window.
        kSlim=10;                  ///< Songs on the page alone.
    /** The name of a choice in a list. */
    static std::wstring nameOf(int which,int value){
        static const wchar_t* const kinds[]={L"Show all",L"Not played",L"Not cleared",L"No full chain"};
        static const wchar_t* const names[]={L"All charts",L"Simple",L"Normal",L"Hard",L"Extra"};
        return which==CHOICE_SHOW?kinds[value]:which==CHOICE_DIFFICULTY?names[value]:value?L"Level "+std::to_wstring(value):L"Any level";
    }
    /** How many there are in the list of a choice. */
    static int valuesOf(int which){return which==CHOICE_SHOW?4:which==CHOICE_DIFFICULTY?5:16;}
    /** The value of a choice, from 0. */
    int valueOf(int which)const{return which==CHOICE_SHOW?wish.reached:which==CHOICE_DIFFICULTY?wish.difficulty+1:wish.level;}
    /** Changes it. */
    void choose(int which,int value){
        if(which==CHOICE_SHOW)wish.reached=value;else if(which==CHOICE_DIFFICULTY)wish.difficulty=value-1;else wish.level=value;
        find();
    }
    /** Whether the list takes what the player does, and not a question about the chosen song. */
    bool browses()const{return chart<0&&asking==ASK_NOTHING;}
    /** Whether a chart is shown. Those of a locked song are all that it has. */
    bool there(int id,int d)const{return purpose==FOR_KEY?chartThere(id,d):chartOpen(id,d);}
    /** The chosen song, NULL when none fits. */
    const Entry* chosen()const{return shown.empty()?nullptr:shown[size_t(at)];}
    /** Whether a chart fits the choices. */
    bool fits(const Entry& e,int d)const{
        auto* card=CurrentSession();
        if(!there(e.id,d))return false;
        if(wish.level&&std::min(Avatars()->Song(e.id)->level[d],15)!=wish.level)return false;
        switch(wish.reached){
        case REACHED_NOT_PLAYED:return !card->PlayCount(e.id,d);
        case REACHED_NOT_CLEARED:return !card->ClearCount(e.id,d);
        case REACHED_NO_CHAIN:return !card->FullChainCount(e.id,d);
        }
        return true;
    }
    /** Whether a chart is not what the player looks for, so that it is paler. */
    bool beside(int id,int d)const{return (wish.difficulty>=0&&d!=wish.difficulty)||(wish.level&&std::min(Avatars()->Song(id)->level[d],15)!=wish.level);}
    /** Finds the songs again. The chosen one stays if it still fits. */
    void find(){
        const auto wanted=plainText(wish.text);
        const int song=chosen()?chosen()->id:wish.song;
        shown.clear();
        for(auto& e:all){
            if(!wanted.empty()&&e.words.find(wanted)==e.words.npos)continue;
            if((wish.favorites&&!isFavorite(e.id))||(wish.custom&&!isOwn(e.id)))continue;
            int charts=0,good=0;
            for(int d=0;d<4;++d)if(wish.difficulty<0||d==wish.difficulty){charts+=there(e.id,d);good+=fits(e,d);}
            // Without a difficulty "not played" and "not cleared" mean the whole song, unless a level is asked for.
            const bool whole=wish.difficulty<0&&!wish.level&&wish.reached!=REACHED_ALL;
            if(whole?good==charts&&charts:good>0)shown.push_back(&e);
        }
        const auto same=std::find_if(shown.begin(),shown.end(),[song](auto* e){return e->id==song;});
        at=same!=shown.end()?int(same-shown.begin()):0;
        keep();
    }
    /** Notes the chosen song for the next time. */
    void keep(){if(chosen())wish.song=chosen()->id;}
    /** Shows everything again. */
    void reset(){
        wish.text.clear();
        wish.favorites=wish.custom=false;wish.reached=REACHED_ALL;wish.difficulty=-1;wish.level=0;
        find();
        line=ON_SONGS;
    }
    /**
     * All songs that can be picked: the tutorials, kinds 5 to 7, are no songs of the list. Custom songs only for practice and not for courses
     * and rooms, where their numbers would mean another song tomorrow or at a friend's.
     */
    static std::vector<int> everySong(bool own){
        std::vector<int> out;
        for(int id=0;id<=Avatars()->lastSong;++id)if(const auto* s=Avatars()->Song(id);s&&(s->kind<5||s->kind>7)&&(own||!isOwn(id))&&chartThere(id,0))out.push_back(id);
        return out;
    }
    /** Makes the chosen song a favorite or takes that back. */
    void star(){
        const auto* e=chosen();
        if(!e||!canMark()){beep("SE_CANCEL");return;}
        const int row=at;
        beep(toggleFavorite(e->id)?"SE_VS_STAR":"SE_CANCEL");
        favoritesTouched(true);
        find();
        if(wish.favorites&&!shown.empty()){at=std::min(row,int(shown.size())-1);keep();} // it has left this list
    }
    /** Whether the song can be taken now. */
    bool possible()const{return chosen()&&(purpose==FOR_ROOM?canQueue():purpose!=FOR_KEY||asking==ASK_PLAY||hasKey());}
    /** What the button does with the song. */
    std::wstring action()const{
        if(chart>=0)return std::wstring(L"Take ")+difficultyName(chart);
        if(purpose==FOR_KEY)return asking==ASK_PLAY?L"Play it now":asking==ASK_KEY?L"Use a key":hasKey()?L"Unlock":L"No keys yet";
        return purpose==FOR_LIST?L"Go to song":purpose==FOR_ROOM?L"Add to queue":wish.difficulty>=0&&chosen()&&chartOpen(chosen()->id,wish.difficulty)?std::wstring(L"Take ")+difficultyName(wish.difficulty):L"Choose a difficulty";
    }
    /** Gives the song away, or asks for its difficulty first. */
    bool take(){
        if(shown.empty()){beep("SE_KETTEI");reset();return true;}
        if(!possible()){beep("SE_CANCEL");return true;}
        const int id=chosen()->id;
        beep("SE_KETTEI");
        if(purpose==FOR_LIST){
            flow::note("Found: song %d, one of %d",id,int(shown.size()));
            return goToSong(id,wish.difficulty);
        }
        if(purpose==FOR_KEY)asking=ASK_KEY;
        else if(purpose==FOR_ROOM)give(id,-1);
        else if(wish.difficulty>=0&&chartOpen(id,wish.difficulty))give(id,wish.difficulty);
        else{                      // the one that the player had last, or the next easier one
            for(chart=std::clamp<int>(Options()->difficulty,0,3);chart>0&&!chartOpen(id,chart);)--chart;
        }
        return true;
    }
    /** Calls #pick, once, and closes the page. */
    void give(int id,int d){
        if(std::exchange(picked,true))return;
        flow::note("Picked: song %d %d, one of %d",id,d,int(shown.size()));
        pick(id,d);
        closePage();
    }
    /** Reacts while the player chooses a difficulty. */
    bool updateChart(const Moves& m){
        const int id=chosen()->id;
        if(m.back){beep("SE_CANCEL");chart=-1;return true;}
        if(m.button){beep("SE_KETTEI");give(id,chart);return true;}
        const int by=m.left||m.up?-1:m.right||m.down?1:0;
        if(!by)return false;
        int d=chart+by;
        while(d>=0&&d<4&&!chartOpen(id,d))d+=by;
        if(d<0||d>3)return false;
        beep("SE_MOVE");
        chart=d;
        return true;
    }
    /** Reacts while the page asks about a locked song. */
    bool updateAsking(const Moves& m){
        const int id=chosen()->id;
        if(m.back){
            beep("SE_CANCEL");
            if(asking==ASK_PLAY){                                      // it has left the list
                const int row=at;
                collect(*CurrentSession()->LockedSongs());
                find();
                if(!shown.empty()){at=std::min(row,int(shown.size())-1);keep();}
                tellPlayer(L"Song unlocked",L"You find it in the song list after your next song.");
            }
            asking=ASK_NOTHING;
            return true;
        }
        if(!m.button)return false;
        beep("SE_KETTEI");
        if(asking==ASK_PLAY){playOpened(id);return true;}
        asking=unlockSong(id)?ASK_PLAY:ASK_NOTHING;
        return true;
    }
    /** Reacts while the list of a choice is open. */
    bool updateOpen(const Moves& m){
        const int many=valuesOf(open),now=valueOf(open);
        if(m.back){beep("SE_CANCEL");choose(open,before);open=-1;return true;}
        if(m.button||m.left||m.right){beep("SE_KETTEI");open=-1;return true;}
        if(!m.up&&!m.down)return false;
        choose(open,(now+(m.up?many-1:1))%many);
        beep("SE_MOVE");
        return true;
    }
    /** Turns a page of the list. */
    void turn(int by){at=std::clamp(at+by*(together()?kWide:kSlim),0,std::max(0,int(shown.size())-1));keep();beep("SE_MOVE");}
    /**
     * Both sticks together mark a favorite, as in the song list. One of them alone waits a moment for the other one before it turns a page.
     * @return Whether something has changed.
     */
    bool sticks(const Moves& m){
        const unsigned typing=flow::typingBits();
        const auto held=[&](int n){return SwitchDown(SWITCH_LEFT+n)&&!(typing>>n&1);};
        both=usualSign(shortcuts::FAVORITE)&&held(3)&&held(7)?both+1:0;
        if(both){
            turning=0;
            if(both!=kTogether)return false;
            star();
            return true;
        }
        const int by=m.left?-1:m.right?1:0;
        bool changed=false;
        if(turning&&(by||++waited>=kPatience)){turn(std::exchange(turning,0));changed=true;}
        if(by&&!held(3)&&!held(7)){turn(by);changed=true;}
        else if(by){turning=by;waited=0;}
        return changed;
    }
    /** Whether the wide layout is used. */
    static bool together(){return pageWidth()>=kLeast;}
    static constexpr float kLeast=1500; ///< Width of the window for it.
    /** Makes #all of these songs. find() has to follow, because #shown points into it. */
    void collect(const std::vector<int>& ids){
        shown.clear();
        all.clear();
        for(int id:ids){
            const auto* s=Avatars()->Song(id);
            if(!s||s->kind==3)continue;
            Entry e{id,gameText(s->title),gameText(s->artist),{},{}};
            e.words=plainText(e.title)+L"\n"+plainText(e.artist)+L"\n"+plainText(gameText(s->sortKey));
            e.order=plainText(gameText(s->sortKey));
            all.push_back(std::move(e));
        }
        std::stable_sort(all.begin(),all.end(),[](auto& a,auto& b){return a.order<b.order;});
    }
public:
    /**
     * Collects the songs.
     * @param what  What the page is for.
     * @param p     Gets what was chosen, for #FOR_ROOM and #FOR_CHART.
     */
    explicit Finder(Purpose what,std::function<void(int,int)> p={},bool own=true):pick(std::move(p)),purpose(what),wish(wishes[what]){
        collect(what==FOR_LIST?songs:what==FOR_KEY?*CurrentSession()->LockedSongs():everySong(own));
        // A course begins with the favorites each time, a room when the player looks for the first song there.
        const bool fresh=purpose==FOR_CHART||(purpose==FOR_ROOM&&wishRoom!=roomVisit());
        if(purpose==FOR_ROOM)wishRoom=roomVisit();
        if(fresh){
            if(purpose==FOR_ROOM)wish={};
            wish.text.clear();
            wish.reached=REACHED_ALL;
            wish.favorites=std::any_of(all.begin(),all.end(),[](auto& e){return isFavorite(e.id);});
        }
        if(!canMark())wish.favorites=false;
        made=std::any_of(all.begin(),all.end(),[](auto& e){return isOwn(e.id);});
        if(!made)wish.custom=false;
        if(fresh)wish.custom=false;
        find();
    }
    bool types()const override{return browses()&&open<0;}
    bool update(const Moves& m)override{
        if(picked){closePage();return true;}
        bool changed=castCount()!=std::exchange(pictures,castCount());
        if(purpose==FOR_ROOM)changed|=talkCount()!=std::exchange(talked,talkCount());
        if(chart>=0)return updateChart(m)|changed;
        if(asking)return updateAsking(m)|changed;
        if(open>=0)return updateOpen(m)|changed;
        if(m.back){beep("SE_CANCEL");closePage();return true;}
        if(!m.typed.empty()){
            bool typed=false;
            for(const wchar_t c:m.typed){
                if(c==L'*'){star();continue;}
                if(c==8){if(!wish.text.empty())wish.text.pop_back();}
                else if(wish.text.size()<40)wish.text+=c;
                typed=true;
            }
            if(typed){find();line=ON_SONGS;}
            return true;
        }
        const int last=int(shown.size())-1;
        if(line==ON_SONGS){
            if(favoriteShortcut()&&!shown.empty()){star();return true;}
            if(!shown.empty()&&sticks(m))return true;
            if(m.up){if(at>0){--at;keep();}else line=ON_CHOICES;beep("SE_MOVE");return true;}
            if(m.down){if(at<last){++at;keep();}else line=ON_TEXT;beep("SE_MOVE");return true;}
            if(m.button){if(turning)turn(std::exchange(turning,0));return take();}
            return changed;
        }
        turning=both=0;
        if(m.up||m.down){
            if(line==ON_TEXT){line=m.up?ON_SONGS:ON_CHOICES;if(m.up&&last>0){at=last;keep();}}
            else line=m.up?ON_TEXT:ON_SONGS;
            beep("SE_MOVE");
            return true;
        }
        if(line==ON_TEXT){
            if(!m.left&&!m.right&&!m.button)return changed;
            if(!wish.text.empty()){wish.text.clear();find();}
            else if(m.button)line=ON_SONGS;
            beep("SE_MOVE");
            return true;
        }
        if(m.left||m.right){
            do choice=(choice+(m.left?CHOICES-1:1))%CHOICES;while(choice==CHOICE_CUSTOM&&!made);
            beep("SE_MOVE");
            return true;
        }
        if(!m.button)return changed;
        if(choice>=CHOICE_SHOW){open=choice;before=valueOf(open);beep("SE_KETTEI");return true;}
        if(choice==CHOICE_FAVORITES&&!canMark()){beep("SE_CANCEL");return true;}
        wish.favorites=choice==CHOICE_FAVORITES;
        wish.custom=choice==CHOICE_CUSTOM;
        beep("SE_KETTEI");
        find();
        return true;
    }
private:
    /** What stands over the page. */
    std::wstring name()const{return purpose==FOR_KEY?asking==ASK_PLAY?L"Song unlocked":asking?L"Use a key?":L"Locked songs":chart>=0?L"Choose a difficulty":pick?L"Choose a song":L"Find a song";}
    /** The field for the text. */
    void drawText(Sheet& s,float x,float y,float w)const{
        const bool on=line==ON_TEXT;
        theme::strip(s,y,50,on,x,w);
        theme::icon(s,L"Find a song",x+34,y+25,25);
        const bool types_=types();
        if(wish.text.empty())s.write(L"Type a title or artist",x+62,y+10,23,PAINT_FAINT,SIDE_LEFT,false,w-90);
        else s.write(wish.text+(types_?L"|":L""),x+62,y+10,23,PAINT_WHITE,SIDE_LEFT,false,w-90);
        if(on&&!wish.text.empty())s.write(L"Button: clear",x+w-26,y+14,17,PAINT_SOFT,SIDE_RIGHT);
    }
    /** The row of choices. Returns the left edge of each. */
    std::vector<float> drawChoices(Sheet& s,float x,float y,float w,bool wide)const{
        const bool tight=!wide&&made;                                  // one more on the slim page, so all of them are smaller
        const float widths[]={wide?118.f:tight?80.f:104.f,wide?128.f:tight?102.f:112.f,wide?106.f:82.f,wide?142.f:tight?110.f:122.f,wide?132.f:tight?108.f:118.f,wide?126.f:tight?98.f:112.f},
            gap=wide?12.f:tight?5.f:8.f;
        std::vector<float> left;
        float from=x;
        for(int i=0;i<CHOICES;++i){
            if(i==CHOICE_SHOW)from=std::max(from,x+w-widths[3]-widths[4]-widths[5]-2*gap-14); // these stand at the right
            left.push_back(from);
            if(i==CHOICE_CUSTOM&&!made)continue;
            const bool on=line==ON_CHOICES&&choice==i;
            if(i==CHOICE_CUSTOM)theme::chip(s,from,y,widths[i],L"Custom",wish.custom,on);
            else if(i<CHOICE_SHOW)theme::chip(s,from,y,widths[i],i?L"★ Favorites":L"All songs",i==CHOICE_FAVORITES?wish.favorites:!wish.favorites&&!wish.custom,on,false,!i||canMark());
            else theme::chip(s,from,y,widths[i],nameOf(i,valueOf(i)),false,on,true);
            from+=widths[i]+gap;
        }
        return left;
    }
    /** The open list of a choice, over everything else. */
    void drawOpen(Sheet& s,float x,float y,float right)const{
        const int many=valuesOf(open),now=valueOf(open);
        const float w=184,h=float(many)*32+14;
        x=std::min(x,right-w);
        s.box(x,y,w,h,0xf5180b38,8,0xccffa3dc);
        for(int i=0;i<many;++i){
            const float top=y+7+float(i)*32;
            if(i==now)s.box(x+6,top,w-12,32,0xff8d166f,5);
            s.write(nameOf(open,i),x+20,top+4,19,i==now?PAINT_WHITE:PAINT_SOFT,SIDE_LEFT,i==now);
        }
    }
    /** Middle of the column of a difficulty in the list. */
    static float levelAt(int d,float x,float w,float apart){return x+w-46-float(3-d)*apart;}
    /** The line over the list: how many songs, and the difficulties. */
    void drawHeads(Sheet& s,float x,float y,float w,float apart)const{
        s.write(std::to_wstring(shown.size())+(shown.size()==1?L" song":L" songs"),x+4,y,18,PAINT_SOFT);
        static const wchar_t* const heads[]={L"SIM",L"NOR",L"HARD",L"EX"};
        for(int d=0;d<4;++d)s.write(heads[d],levelAt(d,x,w,apart),y+2,14,wish.difficulty<0||wish.difficulty==d?theme::difficulty(d):PAINT_FAINT,SIDE_MIDDLE,true);
    }
    /** What stands there when no song fits. */
    void drawNone(Sheet& s,float x,float y,float w)const{
        if(all.empty()&&purpose==FOR_KEY){s.write(L"You have unlocked every song.",x+w/2,y+130,25,PAINT_WHITE,SIDE_MIDDLE);return;}
        s.write(wish.favorites&&wish.text.empty()&&wish.reached==REACHED_ALL&&wish.difficulty<0&&!wish.level?L"No favorites yet.":L"No song fits.",x+w/2,y+130,25,PAINT_WHITE,SIDE_MIDDLE);
        s.write(canMark()&&wish.favorites?L"The key *"+(usualSign(shortcuts::FAVORITE)?std::wstring(L" or both sticks together mark"):
            shortcutName(shortcuts::FAVORITE).empty()?std::wstring(L" marks"):L" or "+shortcutName(shortcuts::FAVORITE)+L" mark")+L" a song.":L"Try fewer letters, or another choice above.",x+w/2,y+172,19,PAINT_SOFT,SIDE_MIDDLE);
        theme::button(s,x+w/2-170,y+222,340,L"Show all songs",L"",line==ON_SONGS,true,L"Restart");
    }
    /** What a song is in the room, or NULL. */
    const wchar_t* placeOf(int id)const{
        if(purpose!=FOR_ROOM)return nullptr;
        if(std::any_of(roomQueue().begin(),roomQueue().end(),[&](auto& q){return q.song==id;}))return L"In the queue";
        return roomSong()!=id?nullptr:roomSongPlayed()?L"Played last":L"Up next";
    }
    /** First song that is seen. The chosen one stays in the middle. */
    int topOf(int many)const{return std::clamp(at-many/2,0,std::max(0,int(shown.size())-many));}
    /** Everything that a line shows, as a text. */
    std::wstring rowShows(int n)const{
        const int id=shown[size_t(n)]->id;
        const auto* place=placeOf(id);
        return L"row "+std::to_wstring(id)+(jacketThumb(id)?L"+":L"-")+(isFavorite(id)?L"*":L",")+(n==at?line==ON_SONGS&&browses()?L"!":L"?":L"")+std::to_wstring(wish.difficulty)+L","+std::to_wstring(wish.level)+(place?place:L"");
    }
    /** A line of the list. */
    void drawRow(Sheet& s,int n,float x,float y,float w,float high,float apart)const{
        const auto& e=*shown[size_t(n)];
        const auto* song=Avatars()->Song(e.id);
        auto* card=CurrentSession();
        const bool here=at==n,on=here&&line==ON_SONGS&&browses();
        theme::strip(s,y,high,on,x,w);
        if(here&&!on)s.box(x,y,6,high,0x99ff2199);                     // still the chosen one
        const float art=high-10,left=x+art+24;
        placeThumb(s,e.id,x+10,y+5,art);
        const auto* place=placeOf(e.id);
        const float room=levelAt(0,x,w,apart)-apart*.5f-left-10,badge=place?104.f:0;
        s.write(e.title,left,y+5,23,here?PAINT_WHITE:PAINT_SOFT,SIDE_LEFT,here,room-(badge?badge+8:0));
        s.write(e.artist,left,y+high-25,16,PAINT_FAINT,SIDE_LEFT,false,room);
        if(place){
            s.box(left+room-badge,y+9,badge,22,0x3039d5e8,6,0xff39d5e8);
            s.write(place,left+room-badge/2,y+10,14,0xff9deef7,SIDE_MIDDLE,true,badge-6);
        }
        if(isFavorite(e.id))theme::star(s,x+10+art-8,y+5+art-8,9,true);
        // The levels, and what the player has reached on each chart.
        for(int d=0;d<4;++d){
            const float cx=levelAt(d,x,w,apart);
            if(!there(e.id,d)){s.write(L"–",cx,y+high/2-14,20,0x66b7aada,SIDE_MIDDLE);continue;}
            const bool faded=beside(e.id,d);
            const bool chain=card->FullChainCount(e.id,d)>0,clear=card->ClearCount(e.id,d)>0,played=card->PlayCount(e.id,d)>0;
            s.write(std::to_wstring(std::min(song->level[d],15)),cx,y+(played?4.f:high/2-15),22,faded?PAINT_FAINT:theme::difficulty(d),SIDE_MIDDLE,!faded);
            if(played)s.write(chain?L"FC":clear?L"●":L"○",cx,y+high-24,14,chain?PAINT_YELLOW:clear?0xff8fe36b:PAINT_SOFT,SIDE_MIDDLE,chain);
        }
    }
    /** Shows where in the list the player is. */
    void drawBar(Sheet& s,float x,float y,float h,int many)const{
        const int all_=int(shown.size());
        if(all_<=many)return;
        const float bar=std::max(26.f,h*float(many)/float(all_));
        s.box(x,y,4,h,0x40e3dcff,2);
        s.box(x,y+(h-bar)*float(topOf(many))/float(all_-many),4,bar,theme::pink,2);
    }
    /** The tags of the difficulties that there are, in the middle of a place or from its left edge on. */
    void drawCharts(Sheet& s,int id,float x,float y,float w,float each,bool middle,bool results)const{
        std::vector<int> charts;
        for(int d=0;d<4;++d)if(there(id,d))charts.push_back(d);
        if(middle)x+=(w-each*float(charts.size())-8)/2;
        for(const int d:charts){
            const auto level=std::to_wstring(std::min(Avatars()->Song(id)->level[d],15));
            const bool on=chart==d,pale=chart>=0?!on:beside(id,d);
            theme::tag(s,x,y,each-14,std::wstring(difficultyName(d))+L"  "+level,pale?(theme::difficulty(d)&0xffffff)|0x70000000:theme::difficulty(d),on);
            if(results&&canMark()){
                const auto c=readChart(id,d);
                const float cx=x+(each-14)/2+8;
                if(c.plays){
                    s.write(std::wstring(rankName(c.rank))+L"  "+number(c.score),cx,y+44,17,PAINT_WHITE,SIDE_MIDDLE,true,each);
                    s.write(c.perfects?L"Perfect":c.fullChains?L"Full chain":c.clears?L"Cleared":L"Not cleared",cx,y+66,15,c.fullChains||c.perfects?PAINT_YELLOW:c.clears?0xff8fe36b:PAINT_SOFT,SIDE_MIDDLE);
                }else s.write(L"Not played",cx,y+46,15,PAINT_FAINT,SIDE_MIDDLE);
            }
            x+=each;
        }
    }
    /** What happens in the room meanwhile: who is there, what waits, and what was said last. */
    void drawRoom(Sheet& s,float x,float y,float w)const{
        s.box(x,y,w,192,0x5a180b38,10,0x44e3dcff);
        float from=x+18;
        for(int n=0;n<kSeats;++n){
            if(!roomPlayer(n).here)continue;
            theme::tag(s,from,y+12,46,std::to_wstring(n+1)+L"P",seatColor(n));
            s.write(playerName(n),from+70,y+18,18,PAINT_WHITE,SIDE_LEFT,true,w/4-78);
            from+=(w-24)/4;
        }
        const auto& q=roomQueue();
        const auto title=q.empty()?std::wstring(L"The queue is empty"):L"Queue ("+std::to_wstring(q.size())+L")";
        s.write(title,x+18,y+67,18,PAINT_SOFT);
        from=x+30+s.widthOf(title,18);
        for(size_t i=0;i<q.size()&&from+40<x+w-14;++i,from+=45)placeThumb(s,q[i].song,from,y+58,39);
        const auto& lines=talk();
        float down=y+107;
        for(size_t i=lines.size()>3?lines.size()-3:0;i<lines.size();++i,down+=26){
            const auto& l=lines[i];
            float left=x+18;
            if(l.seat>=0){s.write(l.name,left,down,17,seatColor(l.seat),SIDE_LEFT,true,130);left+=std::min(130.f,s.widthOf(l.name,17,true))+10;}
            if(l.sticker>0){
                place(s,stickerPicture(l.sticker),left,down-1,100,25);
                if(l.times>1)theme::lettering(s,L"×"+std::to_wstring(l.times),left+108,down+12,18,60,theme::pink,SIDE_LEFT,1.5f);
            }else s.write(l.sticker?L"♪":l.text,left,down,17,l.seat<0?PAINT_YELLOW:PAINT_WHITE,SIDE_LEFT,false,x+w-16-left);
        }
    }
    /** Places at the left of a wide window. In a room there is less space for the song. */
    struct Large {
        float art,                 ///< Size of the jacket.
            top,                   ///< Its upper edge.
            charts,                ///< Upper edge of the difficulties.
            button;                ///< That of the button.
    };
    /** Those for this purpose. */
    Large large()const{return purpose==FOR_ROOM?Large{340,160,676,798}:Large{392,204,776,900};}
    /** What is behind the jacket. */
    void drawFrame(Sheet& s,float w)const{
        const auto l=large();
        theme::rosette(s,w/2,l.top+l.art/2,l.art*.68f);
        s.box(w/2-l.art/2-5,l.top-5,l.art+10,l.art+10,0x33180b38,0,0xddffffff);
    }
    /** The jacket, into a sheet of its size. */
    void drawJacket(Sheet& s)const{
        const auto l=large();
        const auto* e=chosen();
        if(!e){theme::icon(s,L"Find a song",l.art/2,l.top+l.art/2,76);return;}
        if(auto* p=jacketLarge(e->id))place(s,p,0,l.top,l.art,l.art);
        else placeThumb(s,e->id,0,l.top,l.art);                        // until that one is there
        if(!canMark())return;
        s.box(l.art-46,l.top+l.art-46,46,46,0xd0180b38);
        theme::star(s,l.art-23,l.top+l.art-23,14,isFavorite(e->id));
    }
    /** Everything about the chosen song that is written under the jacket. */
    void drawLarge(Sheet& s,float w)const{
        const bool room=purpose==FOR_ROOM;
        const auto l=large();
        const float middle=w/2;
        const auto symbol=room?L"Add a song":purpose==FOR_LIST?L"Continue":purpose==FOR_KEY&&asking!=ASK_PLAY?L"Locked songs":L"Ready";
        if(const auto* e=chosen()){
            // All of the title, in two lines or in three smaller ones.
            float size=33;
            auto lines=s.wrapped(e->title,size,w-20,w-20,true,8);
            if(lines.size()>2){size=25;lines=s.wrapped(e->title,size,w-20,w-20,true,8);}
            if(lines.size()>3){size=19;lines=s.wrapped(e->title,size,w-20,w-20,true,8);}
            float y=(l.top+l.art+l.charts)/2-(float(lines.size())*size*1.28f+30)/2;
            for(auto& t:lines){s.write(t,middle,y,size,PAINT_WHITE,SIDE_MIDDLE,true,w);y+=size*1.28f;}
            s.write(e->artist,middle,y+4,20,PAINT_SOFT,SIDE_MIDDLE,false,w-20);
            drawCharts(s,e->id,0,l.charts,w,std::min(150.f,(w-10)/4),true,true);
        }
        theme::button(s,middle-190,l.button,380,action(),L"",asking!=ASK_NOTHING,possible(),symbol);
        if(purpose==FOR_KEY)s.write(keysNews(),middle,l.button+73,18,PAINT_YELLOW,SIDE_MIDDLE,false,w);
        if(room&&!canQueue())s.write(int(roomQueue().size())>=kQueueMost?L"The queue is full.":L"Only the host adds songs now.",middle,l.button+64,18,PAINT_YELLOW,SIDE_MIDDLE);
    }
    /** The hints. */
    std::vector<theme::Hint> help(bool wide)const{
        using H=theme::Hint;
        const bool room=purpose==FOR_ROOM;
        if(chart>=0)return {{H::SIDEWAYS,L"",L"Difficulty"},{H::BUTTON,L"",action()},{H::KEY,L"Esc",L"Back to the songs"}};
        if(asking)return {{H::BUTTON,L"",action()},{H::KEY,L"Esc",asking==ASK_PLAY?L"Back to the songs":L"Keep the key"}};
        if(open>=0)return {{H::STICK,L"",L"Choose"},{H::BUTTON,L"",L"Take it"},{H::KEY,L"Esc",L"As before"}};
        if(line==ON_TEXT)return {{H::STICK,L"",L"Browse"},{H::BUTTON,L"",wish.text.empty()?L"To the songs":L"Clear"},{H::KEY,L"Esc",L"Back"}};
        if(line==ON_CHOICES)return {{H::STICK,L"",L"Browse"},{H::SIDEWAYS,L"",L"Choice"},{H::BUTTON,L"",L"Change"},{H::KEY,L"Esc",L"Back"}};
        std::vector<H> some{{H::STICK,L"",L"Browse"},{H::SIDEWAYS,L"",wide?L"A page further":L"Page"},{H::BUTTON,L"",shown.empty()?L"Show all songs":wide||purpose==FOR_KEY?action():room?L"Add":purpose==FOR_LIST?L"Go there":L"Take it"}};
        if(canMark())some.push_back({H::KEY,L"*",L"Favorite"});
        some.push_back({H::KEY,L"Esc",room?L"Room":L"Back"});
        return some;
    }
    static constexpr const wchar_t* kMarks=L"●  cleared      FC  full chain      ○  played"; ///< What the signs under the levels mean.
    /** Everything about the room, as a text. */
    static std::wstring roomShows(){
        std::wstring out=L"room "+std::to_wstring(talkCount())+L"/";
        for(int n=0;n<kSeats;++n)out+=playerName(n)+std::to_wstring(roomPlayer(n).here);
        for(auto& q:roomQueue())out+=jacketThumb(q.song)?L"1":L"0";
        return out;
    }
public:
    std::wstring wideHeading()const override{return name();}
    std::vector<Pane> panes(float wide)override{
        if(wide<kLeast)return {};
        constexpr float edge=34,first=295,step=69,apart=62;            // room beside the list, its first line, from one to the next, from one level to the next
        const float all_=std::min(wide-96,2080.f),left=all_*.375f,gap=all_*.035f,right=all_-left-gap,from=-all_/2,list=from+left+gap;
        const auto l=large();
        const auto* e=chosen();
        const auto id=std::to_wstring(e?e->id:-1),star=std::to_wstring(e&&isFavorite(e->id));
        const auto choices=std::to_wstring(wish.favorites)+std::to_wstring(wish.custom)+std::to_wstring(wish.reached)+std::to_wstring(wish.difficulty)+L","+std::to_wstring(wish.level)+L","+std::to_wstring(line)+std::to_wstring(choice)+std::to_wstring(open);
        std::vector<Pane> out{
            {from,122,left,l.charts-122,L"frame",[=,this](Sheet& s){drawFrame(s,left);}},
            {from+left/2-l.art/2,l.top,l.art,l.art,L"jacket "+id+star+(e&&jacketLarge(e->id)?L"+":L"-")+(e&&jacketThumb(e->id)?L"+":L"-"),[this](Sheet& s){drawJacket(s);}},
            {from,l.top+l.art+8,left,l.button+92-l.top-l.art,L"song "+id+L"/"+std::to_wstring(chart)+std::to_wstring(asking)+action()+(purpose==FOR_KEY?keysNews():L"")+std::to_wstring(wish.difficulty)+L","+std::to_wstring(wish.level)+std::to_wstring(possible()),[=,this](Sheet& s){drawLarge(s,left);}},
            {list-edge,130,right+2*edge,first-130,L"choices "+wish.text+L"/"+choices+std::to_wstring(types())+L"/"+std::to_wstring(shown.size()),[=,this](Sheet& s){
                drawText(s,edge,142,right);
                drawChoices(s,edge+2,212,right-4,true);
                drawHeads(s,edge,268,right,apart);
            }}};
        if(purpose==FOR_ROOM)out.push_back({from,916,left,204,roomShows(),[=,this](Sheet& s){drawRoom(s,10,922,left-20);}});
        if(shown.empty())out.push_back({list,first,right,320,L"none"+choices,[=,this](Sheet& s){drawNone(s,0,first,right);}});
        const int top=topOf(kWide);
        for(int i=0;i<kWide&&top+i<int(shown.size());++i){
            const float y=first+float(i)*step;
            out.push_back({list-edge,y-3,right+edge+6,step,rowShows(top+i),[=,this](Sheet& s){drawRow(s,top+i,edge,y,right,step-6,apart);}});
        }
        out.push_back({list+right+8,first,4,kWide*step-6,L"bar "+std::to_wstring(top)+L"/"+std::to_wstring(shown.size()),[=,this](Sheet& s){drawBar(s,0,first,kWide*step-6,kWide);}});
        out.push_back({from,1158,all_,122,L"help "+std::to_wstring(line)+std::to_wstring(open>=0)+std::to_wstring(chart)+std::to_wstring(asking)+action()+std::to_wstring(shown.empty())+std::to_wstring(wish.text.empty()),[=,this](Sheet& s){
            theme::hints(s,help(true),all_/2,1202);
            s.write(kMarks,all_/2,1236,16,PAINT_SOFT,SIDE_MIDDLE);
        }});
        if(open>=0)out.push_back({list-edge,212+theme::chipHeight,right+2*edge,float(valuesOf(open))*32+24,L"open "+choices,[=,this](Sheet& s){
            Sheet none(8,8);                                           // only to know where its choice stands
            const auto places=drawChoices(none,edge+2,212,right-4,true);
            drawOpen(s,places[size_t(open)],212+theme::chipHeight+6,edge+right);
        }});
        return out;
    }
    void draw(Sheet& s)override{
        theme::page(s,name());
        drawText(s,60,134,600);
        const auto places=drawChoices(s,54,198,612,false);
        s.box(60,250,600,152,0x5a180b38,8,0x44e3dcff);
        if(const auto* e=chosen()){
            if(auto* p=jacketLarge(e->id))place(s,p,68,258,136,136);
            else placeThumb(s,e->id,68,258,136);
            float size=25;
            auto lines=s.wrapped(e->title,size,424,424,true,8);
            if(lines.size()>2){size=18;lines=s.wrapped(e->title,size,424,424,true,8);}
            float y=lines.size()>1?256.f:266.f;
            for(auto& l:lines){s.write(l,222,y,size,PAINT_WHITE,SIDE_LEFT,true,430);y+=size*1.22f;}
            s.write(e->artist,222,y+3,17,PAINT_SOFT,SIDE_LEFT,false,390);
            if(canMark()&&!asking)theme::star(s,640,344,11,isFavorite(e->id));
            if(asking)theme::button(s,236,338,398,action(),L"",true,true,asking==ASK_PLAY?L"Ready":L"Locked songs");
            else drawCharts(s,e->id,214,360,440,109,false,false);
        }else s.write(L"No song",360,310,22,PAINT_FAINT,SIDE_MIDDLE);
        drawHeads(s,60,412,600,44);
        if(shown.empty())drawNone(s,60,439,600);
        const int top=topOf(kSlim);
        for(int i=0;i<kSlim&&top+i<int(shown.size());++i)drawRow(s,top+i,60,439+float(i)*64,600,58,44);
        drawBar(s,668,439,kSlim*64-6,kSlim);
        if(open>=0)drawOpen(s,places[size_t(open)],198+theme::chipHeight+6,664);
        if(purpose==FOR_KEY)s.write(keysNews(),360,1088,18,PAINT_YELLOW,SIDE_MIDDLE,false,600);
        if(purpose==FOR_ROOM){
            const auto& q=roomQueue();
            const auto& lines=talk();
            auto text=!canQueue()?int(q.size())>=kQueueMost?std::wstring(L"The queue is full."):L"Only the host adds songs now.":std::to_wstring(q.size())+(q.size()==1?L" song waits":L" songs wait");
            if(!lines.empty()&&!lines.back().sticker)text+=L"   ·   "+(lines.back().seat<0?L"":lines.back().name+L": ")+lines.back().text;
            s.write(text,360,1088,18,canQueue()?PAINT_SOFT:PAINT_YELLOW,SIDE_MIDDLE,false,600);
        }
        s.write(kMarks,360,1122,16,PAINT_SOFT,SIDE_MIDDLE);
        theme::hints(s,help(false),360,1212);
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
void openFinder(){if(canFind())openPage(std::make_unique<Finder>(FOR_LIST));}
void openLockedFinder(){if(canFind())openPage(std::make_unique<Finder>(FOR_KEY));}
void openPicker(std::function<void(int,int)> pick,bool charts,bool own){openPage(std::make_unique<Finder>(charts?FOR_CHART:FOR_ROOM,std::move(pick),own));}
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
