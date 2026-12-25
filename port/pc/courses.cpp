/**
 * @file
 * The courses, see `courses.hpp`.
 */
#include "../flow/flow.hpp"
#include "../../decomp/src/flow.h"
#include "../../decomp/src/result.h"
#include "../../decomp/src/selectmusic.h"
#include "../../decomp/src/soundtasks.h"
#include "courses.hpp"
#include "favorites.hpp"
#include "finder.hpp"
#include "free_play.hpp"
#include "missions.hpp"
#include "pages.hpp"
#include "records.hpp"
#include "store.hpp"
#include <iterator>
#include <utility>

namespace pc {
namespace {
constexpr int kLevels=15,          ///< Levels with ready-made courses.
    kSets=2,                       ///< Courses for each level.
    kStrengths=4,                  ///< Courses of a day.
    kOwn=12,                       ///< Courses that the player can make.
    kLeast=2,                      ///< Songs that a course needs.
    kMost=8;                       ///< Songs that a course can have.
/** A song of a course. */
struct Entry {
    int song,                      ///< Song id.
        difficulty;                ///< 0 to 3.
    /** The same chart. */
    bool operator==(const Entry&)const=default;
};
/** A course. */
struct Course {
    std::string key;               ///< Names it in `pc.ini`, such as `level-5-a`.
    std::wstring name;             ///< Its name for the player.
    std::vector<Entry> songs;      ///< Its songs in order.
    int day=0;                     ///< The day it is for, such as 20261231. 0 for all.
    /** Whether the player has made it. */
    bool own()const{return key.starts_with("own-");}
};
/** What a course has brought. */
struct Best {
    unsigned score=0;              ///< The highest total.
    int plays=0,                   ///< How often it was finished.
        cleared=0,                 ///< Every song was cleared, at least once in the same course. 1 or 0, like the next.
        chain=0;                   ///< Every song had a full chain.
};
/** A finished song of the course that runs. */
struct Done {
    unsigned score;                ///< Its points.
    bool clear,                    ///< It was cleared.
        chain;                     ///< It had a full chain.
};

/**
 * A number from a text, always the same one, on every computer.
 *
 * It decides which songs the ready-made courses have, so it must never change.
 */
unsigned lot(const std::string& text){
    unsigned h=2166136261u;
    for(const unsigned char c:text)h=(h^c)*16777619u;
    h^=h>>16;h*=0x85ebca6bu;h^=h>>13;h*=0xc2b2ae35u;
    return h^h>>16;
}
/** Whether a course can have this chart: the song list offers it, and its files are there. */
bool usable(const Entry& e){
    if(e.song<0||e.song>Avatars()->lastSong||e.difficulty<0||e.difficulty>3||!chartThere(e.song,e.difficulty))return false;
    const int kind=Avatars()->Song(e.song)->kind;
    return (kind<5||kind>7)&&(e.difficulty<3||CurrentSession()->HasExtra(unsigned(e.song))); // 5 to 7 are the tutorials
}
/** Level of a chart as the song list shows it. */
int levelOf(const Entry& e){return std::clamp(Avatars()->Song(e.song)->level[e.difficulty],1,15);}
/**
 * Draws a song for each level that is wanted.
 *
 * Every chart gets a lot, and the lowest one wins. So a song whose files are missing changes nothing but its own place.
 * Extra charts are left out.
 * @param seed          Another text gives other songs.
 * @param levels        The levels in order.
 * @param[in,out] used  Songs that must not come. The new ones are added.
 * @param difficulty    0 to 2 for charts of this difficulty only, -1 for any.
 */
std::vector<Entry> drawSongs(const std::string& seed,const std::vector<int>& levels,std::vector<int>& used,int difficulty=-1){
    static std::vector<Entry> charts[kLevels+1];                       // by level
    static bool sorted=false;
    if(!std::exchange(sorted,true))for(int id=0;id<=Avatars()->lastSong;++id)
        if(const auto* s=Avatars()->Song(id);s&&s->kind==0)for(int d=0;d<3;++d)if(usable({id,d}))charts[levelOf({id,d})].push_back({id,d});
    std::vector<Entry> out;
    for(const int level:levels){
        const Entry* best=nullptr;
        unsigned lowest=0;
        for(auto& e:charts[std::clamp(level,1,kLevels)]){
            if((difficulty>=0&&e.difficulty!=difficulty)||std::find(used.begin(),used.end(),e.song)!=used.end())continue;
            const unsigned h=lot(seed+":"+std::to_string(out.size())+":"+std::to_string(e.song)+":"+std::to_string(e.difficulty));
            if(!best||h<lowest){best=&e;lowest=h;}
        }
        if(best){out.push_back(*best);used.push_back(best->song);}
    }
    return out;
}
/** The songs of a course as " song:difficulty" each, for the log. */
std::string charts(const Course& c){
    std::string line;
    for(auto& e:c.songs)line+=" "+std::to_string(e.song)+":"+std::to_string(e.difficulty);
    return line;
}
/** The courses of a day. */
const std::vector<Course>& dayCourses(){
    static std::vector<Course> all;
    static int made=0;
    const int day=missionDay();
    if(made==day)return all;
    made=day;
    all.clear();
    /** A course of the day: its name, difficulty and levels. */
    struct Kind {const wchar_t* name;int difficulty;std::vector<int> levels;};
    const Kind kinds[kStrengths]={{L"Simple",0,{2,3,3,4}},{L"Normal",1,{4,5,6,7}},{L"Hard",2,{8,9,10,11}},{L"Hard Expert",2,{12,12,13,14}}};
    std::vector<int> used;
    for(int i=0;i<kStrengths;++i){
        const auto n=std::to_string(i+1);
        all.push_back({"day-"+n,std::wstring(L"Today: ")+kinds[i].name,drawSongs("day:"+std::to_string(day)+":"+n,kinds[i].levels,used,kinds[i].difficulty),day});
        flow::note("Courses: day %d, %s:%s",day,n.c_str(),charts(all.back()).c_str());
    }
    return all;
}
/** The courses for each level. */
const std::vector<Course>& levelCourses(){
    static std::vector<Course> all;
    if(!all.empty())return all;
    for(int l=1;l<=kLevels;++l){
        std::vector<int> used;
        for(int s=0;s<kSets;++s){
            const auto key="level-"+std::to_string(l)+(s?"-b":"-a");
            all.push_back({key,L"Level "+std::to_wstring(l)+(s?L" B":L" A"),drawSongs(key,{l-1,l,l,l},used)});
            flow::note("Courses: %s:%s",key.c_str(),charts(all.back()).c_str());
        }
    }
    return all;
}

/** A text of `pc.ini`, which is UTF-8. */
std::wstring wide(const std::string& s){
    std::wstring out(size_t(MultiByteToWideChar(CP_UTF8,0,s.data(),int(s.size()),nullptr,0)),0);
    MultiByteToWideChar(CP_UTF8,0,s.data(),int(s.size()),out.data(),int(out.size()));
    return out;
}
/** The same the other way. */
std::string narrow(const std::wstring& s){
    std::string out(size_t(WideCharToMultiByte(CP_UTF8,0,s.data(),int(s.size()),nullptr,0,nullptr,nullptr)),0);
    WideCharToMultiByte(CP_UTF8,0,s.data(),int(s.size()),out.data(),int(out.size()),nullptr,nullptr);
    return out;
}
/** Name of the setting that keeps one of the player's courses: `course.own-1`. */
std::string placeOf(const std::string& key){return "course."+key;}
/** Name of the setting that keeps a best result. */
std::string bestOf(const std::string& key){return "course.best."+key;}
/** Reads one of the player's courses, from "song:difficulty ... |name". Without a name when there is none. */
Course readOwn(int n){
    Course c{"own-"+std::to_string(n),L"",{}};
    const auto text=settingText(placeOf(c.key).c_str(),"");
    const auto at=text.find('|');
    if(at==text.npos)return c;
    c.name=wide(text.substr(at+1));
    if(c.name.empty())c.name=L"My course "+std::to_wstring(n);
    const char* p=text.c_str();
    int used=0;
    for(Entry e{};c.songs.size()<kMost&&p<text.c_str()+at&&sscanf_s(p,"%d:%d%n",&e.song,&e.difficulty,&used)==2;p+=used)
        if(usable(e))c.songs.push_back(e);                             // anybody can write into `pc.ini`, and files can be missing
    return c;
}
/** Keeps one of the player's courses. */
void keepOwn(const Course& c){
    std::string text;
    for(auto& e:c.songs)text+=std::to_string(e.song)+":"+std::to_string(e.difficulty)+" ";
    set(placeOf(c.key).c_str(),text+"|"+narrow(c.name));
}
/** The player's courses. */
std::vector<Course> ownCourses(){
    std::vector<Course> out;
    for(int n=1;n<=kOwn;++n)if(auto c=readOwn(n);!c.name.empty())out.push_back(std::move(c));
    return out;
}

/** Tells apart what a best result was for: other songs, or another day, make another course. */
unsigned contents(const Course& c){
    return lot(std::to_string(c.day)+charts(c));
}
/** Reads the best result of a course. */
Best readBest(const Course& c){
    Best b;
    unsigned what=0;
    if(sscanf_s(settingText(bestOf(c.key).c_str(),"").c_str(),"%u %u %d %d %d",&what,&b.score,&b.plays,&b.cleared,&b.chain)!=5||what!=contents(c)||
       b.score>unsigned(c.songs.size())*1000000||b.plays<1)return {};
    return b;
}
/** Keeps the best result of a course. */
void keepBest(const Course& c,const Best& b){
    char text[80];
    sprintf_s(text,"%u %u %d %d %d",contents(c),b.score,b.plays,b.cleared,b.chain);
    set(bestOf(c.key).c_str(),std::string(text));
}
/** The rank for an average score, as the game has it for a song. */
const wchar_t* rankFor(unsigned total,size_t songs){
    const float points=float(songs?total/songs:0);
    const int goal=GoalOf(points);
    return rankName(goal?2-goal:2+RankOf(points));
}
/** "Full chain", "Cleared" or "Not cleared". */
const wchar_t* reached(bool cleared,bool chain){return chain?L"Full chain":cleared?L"Cleared":L"Not cleared";}

/** Where the running course is. */
enum State {
    STATE_NONE,                    ///< There is none.
    STATE_CHOSEN,                  ///< The song list closes for it.
    STATE_RUNNING,                 ///< Its songs are played.
    STATE_STOPPED,                 ///< The player has stopped it. The song list has not come yet.
    STATE_OVER                     ///< All songs are finished. The result has not been shown yet.
};
int state=STATE_NONE;              ///< The #State.
Course running;                    ///< The course.
std::vector<Done> done;            ///< Its finished songs.
Best before;                       ///< The best result before it.
bool earned=false,                 ///< It has earned a trophy.
    again=false,                   ///< It begins again with the next song.
    listThere=false,               ///< The song list has taken orders since the last song.
    decided=false;                 ///< The screen before the song has closed, so the song will come.
/** Points so far. */
unsigned total(){unsigned n=0;for(auto& d:done)n+=d.score;return n;}
/** Whether a course can begin: in the song list of Free Play. */
bool canBegin(){return state==STATE_NONE&&freePlay()&&!freePlayStopped()&&canFind();}
/** Begins a course. False when that is not possible now. */
bool begin(const Course& c){
    if(!canBegin()||c.songs.size()<kLeast)return false;
    running=c;
    before=readBest(c);
    done.clear();
    again=earned=decided=false;
    state=STATE_CHOSEN;
    flow::note("Course: %s begins, %d songs, best %u",c.key.c_str(),int(c.songs.size()),before.score);
    if(panelOpen())closePanel();
    return true;
}
/** The last song is finished: keeps the result. */
void finish(){
    bool cleared=true,chain=true;
    for(auto& d:done){cleared&=d.clear;chain&=d.chain;}
    Best b=before;
    b.score=std::max(b.score,total());
    ++b.plays;
    b.cleared|=int(cleared);
    b.chain|=int(chain);
    keepBest(running,b);
    earned=cleared&&!before.cleared&&!running.own();
    if(earned)earnTrophy(L"Course cleared",running.name);
    state=STATE_OVER;
    flow::note("Course: %s is over, %u points, cleared %d, full chain %d, best was %u",running.key.c_str(),total(),cleared,chain,before.score);
}

/** What the player reads under a chart: "Hard 9". */
std::wstring chartName(const Entry& e){return std::wstring(difficultyName(e.difficulty))+L" "+std::to_wstring(levelOf(e));}
/** Title of a song. */
std::wstring titleOf(const Entry& e){return gameText(Avatars()->Song(e.song)->title);}
/** "4 songs,  Normal + Hard,  level 5 to 7". */
std::wstring summary(const Course& c){
    if(c.songs.empty())return L"No songs yet";
    int low=99,high=0;
    bool with[4]{};
    for(auto& e:c.songs){low=std::min(low,levelOf(e));high=std::max(high,levelOf(e));with[e.difficulty]=true;}
    std::wstring names;
    for(int d=0;d<4;++d)if(with[d])names+=(names.empty()?L"":L" + ")+std::wstring(difficultyName(d));
    return std::to_wstring(c.songs.size())+(c.songs.size()==1?L" song":L" songs")+L",  "+names+L",  level "+std::to_wstring(low)+(low<high?L" – "+std::to_wstring(high):L"");
}
/** A line that can be pressed. */
void button(Sheet& s,float y,const std::wstring& name,bool on,bool possible=true){
    s.box(160,y,400,50,on?PAINT_ROW:PAINT_FIELD,12,on?PAINT_PINK:0);
    s.write(name,360,y+10,25,possible?on?PAINT_WHITE:PAINT_SOFT:PAINT_FAINT,SIDE_MIDDLE,on);
}

/** Changes one of the player's courses. Everything is kept at once. */
class EditPage:public Page {
    Course course;                 ///< The course.
    int at;                        ///< The chosen line: 0 the name, then the songs, "add", "done".
    /** How many songs there are. */
    int many()const{return int(course.songs.size());}
    /** Asks for a song and puts it in place `n`, or behind the last one. */
    void ask(int n){
        openPicker([this,n](int song,int difficulty){
            const Entry e{song,difficulty};
            if(!usable(e))return;
            if(n<many())course.songs[size_t(n)]=e;
            else course.songs.push_back(e);
            keepOwn(course);
            at=n+1;
        });
    }
    /** Opens the menu of a song. */
    void openSong(int n){
        openPage(std::make_unique<Menu>(titleOf(course.songs[size_t(n)]),[this,n]{
            std::vector<Row> rows{{L"Choose another song…",L"",L"",[this,n]{closePage();replace=n;},{}}};
            const auto move=[this,n](int by){std::swap(course.songs[size_t(n)],course.songs[size_t(n+by)]);keepOwn(course);at=n+by+1;closePage();};
            if(n<many()&&n>0)rows.push_back({L"Move up",L"",L"",[move]{move(-1);},{}});
            if(n+1<many())rows.push_back({L"Move down",L"",L"",[move]{move(1);},{}});
            rows.push_back({L"Take it out",L"",L"",[this,n]{course.songs.erase(course.songs.begin()+n);keepOwn(course);closePage();},{}});
            rows.push_back({L"Back",L"",L"",[]{closePage();},{}});
            return rows;
        }));
    }
    int replace=-1;                ///< A song that shall be chosen anew, once its menu has closed.
public:
    /** Changes this course. */
    explicit EditPage(Course c):course(std::move(c)),at(1){}
    bool types()const override{return at==0;}
    bool update(const Moves& m)override{
        if(replace>=0){ask(std::exchange(replace,-1));return true;}
        const int add=many()+1,last=add+1;
        if(m.back){beep("SE_CANCEL");closePage();return true;}
        if(!m.typed.empty()&&at==0){
            for(const wchar_t c:m.typed){
                if(c==8){if(!course.name.empty())course.name.pop_back();}
                else if(course.name.size()<24&&c>=32)course.name+=c;
            }
            keepOwn(course);
            return true;
        }
        if(m.up||m.down){at=(at+(m.up?last:1))%(last+1);beep("SE_MOVE");return true;}
        if((m.left||m.right)&&at>0&&at<add){                           // another difficulty of the same song
            auto& e=course.songs[size_t(at-1)];
            for(int i=1;i<4;++i)if(const Entry other{e.song,(e.difficulty+(m.left?4-i:i))%4};usable(other)){e=other;break;}
            keepOwn(course);
            beep("SE_MOVE");
            return true;
        }
        if(!m.button)return false;
        if(at==last){beep("SE_KETTEI");closePage();return true;}
        if(at==add){
            beep(many()<kMost?"SE_KETTEI":"SE_CANCEL");
            if(many()<kMost)ask(many());
            return true;
        }
        beep("SE_KETTEI");
        if(at==0)at=1;
        else openSong(at-1);
        return true;
    }
    void draw(Sheet& s)override{
        s.box(30,50,660,1180,PAINT_BACK,24,PAINT_PINK);
        s.write(L"My course",360,66,34,PAINT_PINK,SIDE_MIDDLE,true);
        s.write(L"Name",64,128,20,PAINT_SOFT);
        s.box(60,156,600,54,at==0?PAINT_ROW:PAINT_FIELD,12,at==0?PAINT_PINK:PAINT_FAINT);
        s.write(course.name+(at==0?L"|":L""),80,166,27,PAINT_WHITE,SIDE_LEFT,true,560);
        float y=228;
        for(int i=0;i<many();++i,y+=88){
            const auto& e=course.songs[size_t(i)];
            const bool on=at==i+1;
            s.box(60,y,600,80,on?PAINT_ROW:PAINT_FIELD,12,on?PAINT_PINK:0);
            s.write(std::to_wstring(i+1),84,y+20,30,PAINT_PINK,SIDE_LEFT,true);
            s.write(titleOf(e),124,y+10,25,on?PAINT_WHITE:PAINT_SOFT,SIDE_LEFT,on,510);
            const auto kind=chartName(e);
            s.write(on?L"‹  "+kind+L"  ›":kind,124,y+46,20,PAINT_YELLOW);
        }
        if(many()<kMost)button(s,y+4,L"Add a song…",at==many()+1);
        else button(s,y+4,L"Eight songs are the most",at==many()+1,false);
        button(s,y+66,L"Done",at==many()+2);
        s.write(at==0?L"Type a name on the keyboard.":at<=many()?L"Left and right: another difficulty.  Button: move, change or take out.":
                many()<kLeast?L"A course needs at least two songs.":L"",360,1180,19,PAINT_SOFT,SIDE_MIDDLE);
    }
};

/** Everything about one course. */
class CoursePage:public Page {
    Course course;                 ///< The course.
    int at=0;                      ///< The chosen button.
    /** The buttons. */
    enum Press {PRESS_BEGIN,PRESS_EDIT,PRESS_DELETE,PRESS_BACK};
    /** Those that this course has. */
    std::vector<Press> buttons()const{return course.own()?std::vector<Press>{PRESS_BEGIN,PRESS_EDIT,PRESS_DELETE,PRESS_BACK}:std::vector<Press>{PRESS_BEGIN,PRESS_BACK};}
    /** Reads one of the player's again, because he may have changed it. */
    void refresh(){if(course.own())course=readOwn(atoi(course.key.c_str()+4));}
public:
    /** Shows this course. */
    explicit CoursePage(Course c):course(std::move(c)){}
    bool update(const Moves& m)override{
        refresh();
        if(course.name.empty()){closePage();return true;}              // it was deleted
        const auto all=buttons();
        const int many=int(all.size());
        if(m.back){beep("SE_CANCEL");closePage();return true;}
        if(m.up||m.down){at=(at+(m.up?many-1:1))%many;beep("SE_MOVE");return true;}
        if(!m.button)return false;
        switch(all[size_t(at)]){
        case PRESS_BEGIN:beep(begin(course)?"SE_KETTEI":"SE_CANCEL");break;
        case PRESS_EDIT:beep("SE_KETTEI");openPage(std::make_unique<EditPage>(course));break;
        case PRESS_DELETE:
            beep("SE_KETTEI");
            openPage(std::make_unique<Menu>(L"Delete this course?",[key=course.key]{
                return std::vector<Row>{{L"Keep it",L"",L"",[]{closePage();},{}},
                    {L"Delete it",L"",L"Your scores on the songs stay on your card.",[key]{set(placeOf(key).c_str(),"");set(bestOf(key).c_str(),"");closePage();},{}}};
            }));
            break;
        case PRESS_BACK:beep("SE_CANCEL");closePage();break;
        }
        return true;
    }
    void draw(Sheet& s)override{
        refresh();
        s.box(30,50,660,1180,PAINT_BACK,24,PAINT_PINK);
        s.write(course.name,360,66,34,PAINT_PINK,SIDE_MIDDLE,true,600);
        s.write(summary(course),360,116,21,PAINT_SOFT,SIDE_MIDDLE);
        float y=160;
        for(size_t i=0;i<course.songs.size();++i,y+=80){
            const auto& e=course.songs[i];
            const auto c=readChart(e.song,e.difficulty);
            s.box(60,y,600,72,PAINT_FIELD,12);
            s.write(std::to_wstring(i+1),84,y+16,30,PAINT_PINK,SIDE_LEFT,true);
            s.write(titleOf(e),124,y+8,24,PAINT_WHITE,SIDE_LEFT,true,510);
            s.write(chartName(e),124,y+42,19,PAINT_YELLOW);
            s.write(c.plays?L"Your best  "+number(c.score)+L"  "+rankName(c.rank):L"Not played yet",636,y+42,19,PAINT_SOFT,SIDE_RIGHT);
        }
        const auto best=readBest(course);
        y+=10;
        if(best.plays){
            s.write(L"Best total",84,y+8,22,PAINT_SOFT);
            s.write(number(best.score)+L"  "+rankFor(best.score,course.songs.size()),636,y,34,PAINT_YELLOW,SIDE_RIGHT,true);
            s.write(std::wstring(reached(best.cleared,best.chain))+L",  finished "+number(unsigned(best.plays))+(best.plays==1?L" time":L" times"),636,y+46,19,PAINT_SOFT,SIDE_RIGHT);
        }else s.write(course.songs.size()<kLeast?L"A course needs at least two songs.":L"Not finished yet",360,y+20,22,PAINT_SOFT,SIDE_MIDDLE);
        y+=88;
        const auto all=buttons();
        static const wchar_t* const names[]={L"Start",L"Change it…",L"Delete…",L"Back"};
        const bool possible=canBegin()&&course.songs.size()>=kLeast;
        for(size_t i=0;i<all.size();++i,y+=58)button(s,y,names[all[i]],at==int(i),all[i]!=PRESS_BEGIN||possible);
        s.write(!canBegin()?L"You can start a course in the song list of Free Play.":
                !course.own()&&!best.cleared?L"Clearing every song earns 1 trophy, the first time.":L"",360,1190,19,PAINT_SOFT,SIDE_MIDDLE);
    }
};

/** The page with all courses. Its view stays for the next time. */
class Courses:public Page {
    /** The views. */
    enum View {VIEW_DAY,VIEW_LEVEL,VIEW_OWN,VIEW_COUNT};
    static inline int view=VIEW_DAY; ///< The #View.
    static constexpr int kShown=9; ///< Courses on the page at once.
    std::vector<Course> list;      ///< The courses of the view.
    int at=0;                      ///< The chosen line: 0 the view, then the courses, then "new course".
    /** Reads the courses again. */
    void refresh(){list=view==VIEW_DAY?dayCourses():view==VIEW_LEVEL?levelCourses():ownCourses();}
    /** Lines below the view. */
    int lines()const{return int(list.size())+(view==VIEW_OWN&&list.size()<kOwn);}
    /** Makes a new course in the first free place and opens it. */
    static void make(){
        for(int n=1;n<=kOwn;++n)if(readOwn(n).name.empty()){
            Course c{"own-"+std::to_string(n),L"My course "+std::to_wstring(n),{}};
            keepOwn(c);
            openPage(std::make_unique<EditPage>(std::move(c)));
            return;
        }
    }
public:
    /** Reads the courses. */
    Courses(){
        refresh();
        if(!canBegin())return;
        // The next level that he has not cleared yet is where he goes on.
        const auto& all=levelCourses();
        const auto next=std::find_if(all.begin(),all.end(),[](auto& c){return !readBest(c).cleared;});
        if(view==VIEW_LEVEL&&next!=all.end())at=1+int(next-all.begin());
    }
    bool update(const Moves& m)override{
        refresh();
        at=std::min(at,lines());
        if(m.back){beep("SE_CANCEL");closePage();return true;}
        if(m.up||m.down){at=(at+(m.up?lines():1))%(lines()+1);beep("SE_MOVE");return true;}
        if(m.left||m.right){
            beep("SE_MOVE");
            if(at&&lines()>kShown){at=std::clamp(at+(m.left?-kShown:kShown),1,lines());return true;}
            view=(view+(m.left?VIEW_COUNT-1:1))%VIEW_COUNT;
            at=0;
            refresh();
            return true;
        }
        if(!m.button)return false;
        beep("SE_KETTEI");
        if(!at)at=lines()?1:0;
        else if(at<=int(list.size()))openPage(std::make_unique<CoursePage>(list[size_t(at-1)]));
        else make();
        return true;
    }
    void draw(Sheet& s)override{
        refresh();
        at=std::min(at,lines());
        s.box(30,50,660,1180,PAINT_BACK,24,PAINT_PINK);
        s.write(L"Courses",360,66,34,PAINT_PINK,SIDE_MIDDLE,true);
        const bool on=at==0;
        if(on)s.box(60,124,600,42,PAINT_ROW,10,PAINT_PINK);
        s.write(L"View",80,129,23,on?PAINT_WHITE:PAINT_SOFT);
        static const wchar_t* const names[]={L"Today",L"By level",L"My courses"};
        s.write(on?std::wstring(L"‹  ")+names[view]+L"  ›":names[view],640,129,23,PAINT_YELLOW,SIDE_RIGHT);
        static const wchar_t* const about[]={L"Four courses for today. Everybody gets the same songs.",L"Two courses for every level, each with four songs.",
            L"Up to twelve courses of your own, with two to eight songs."};
        s.write(about[view],360,178,20,PAINT_SOFT,SIDE_MIDDLE);
        const int top=std::clamp(at-1-kShown/2,0,std::max(0,lines()-kShown));
        for(int i=0;i<kShown&&top+i<lines();++i){
            const float y=216.f+float(i)*104;
            const bool here=at-1==top+i;
            if(top+i==int(list.size())){button(s,y+22,L"New course…",here);break;}
            const auto& c=list[size_t(top+i)];
            const auto best=readBest(c);
            s.box(60,y,600,96,here?PAINT_ROW:PAINT_FIELD,14,here?PAINT_PINK:0);
            s.write(c.name,84,y+12,27,best.cleared?PAINT_YELLOW:PAINT_WHITE,SIDE_LEFT,true,340);
            s.write(summary(c),84,y+54,20,PAINT_SOFT);
            if(!best.plays)continue;
            s.write(number(best.score)+L"  "+rankFor(best.score,c.songs.size()),636,y+12,27,PAINT_WHITE,SIDE_RIGHT,true);
            s.write(reached(best.cleared,best.chain),636,y+54,20,best.cleared?PAINT_YELLOW:PAINT_SOFT,SIDE_RIGHT);
        }
        s.write(lines()>kShown?L"Left and right: nine courses further.  Yellow: cleared.":L"The songs follow each other, with one total for all.",360,1180,19,PAINT_SOFT,SIDE_MIDDLE);
    }
};

/** The result of a course. */
class ResultPage:public Page {
    Course course;                 ///< The course.
    std::vector<Done> songs;       ///< Its songs.
    Best old;                      ///< The best result before.
    bool trophy;                   ///< It has earned one.
    int at=0;                      ///< The chosen button.
public:
    /** Shows the course that has just ended. */
    ResultPage():course(running),songs(done),old(before),trophy(earned){}
    bool update(const Moves& m)override{
        if(m.back||(m.button&&at==0)){beep("SE_KETTEI");closePage();return true;}
        if(m.up||m.down){at=!at;beep("SE_MOVE");return true;}
        if(!m.button)return false;
        beep(begin(course)?"SE_KETTEI":"SE_CANCEL");
        return true;
    }
    void draw(Sheet& s)override{
        unsigned sum=0;
        bool cleared=true,chain=true;
        s.box(30,50,660,1180,PAINT_BACK,24,PAINT_PINK);
        s.write(L"Course result",360,66,34,PAINT_PINK,SIDE_MIDDLE,true);
        s.write(course.name,360,114,25,PAINT_WHITE,SIDE_MIDDLE,true,600);
        float y=164;
        for(size_t i=0;i<songs.size();++i,y+=80){
            const auto& e=course.songs[i];
            const auto& d=songs[i];
            sum+=d.score;cleared&=d.clear;chain&=d.chain;
            s.box(60,y,600,72,PAINT_FIELD,12);
            s.write(std::to_wstring(i+1),84,y+16,30,PAINT_PINK,SIDE_LEFT,true);
            s.write(titleOf(e),124,y+8,24,PAINT_WHITE,SIDE_LEFT,true,330);
            s.write(chartName(e),124,y+42,19,PAINT_SOFT);
            s.write(number(d.score)+L"  "+rankFor(d.score,1),636,y+6,26,PAINT_WHITE,SIDE_RIGHT,true);
            s.write(reached(d.clear,d.chain),636,y+42,19,d.clear?PAINT_YELLOW:PAINT_SOFT,SIDE_RIGHT);
        }
        y+=14;
        s.write(L"Total",84,y+12,28,PAINT_SOFT,SIDE_LEFT,true);
        s.write(number(sum)+L"  "+rankFor(sum,songs.size()),636,y,46,PAINT_YELLOW,SIDE_RIGHT,true);
        y+=68;
        const bool better=old.plays&&sum>old.score;
        s.write(!old.plays?L"Your first result in this course":better?L"New best!  "+number(sum-old.score)+L" more than before":
                sum==old.score?L"The same as your best":L"Your best: "+number(old.score),636,y,22,better?PAINT_YELLOW:PAINT_SOFT,SIDE_RIGHT,better);
        s.write(reached(cleared,chain),84,y,22,cleared?PAINT_YELLOW:PAINT_SOFT,SIDE_LEFT,cleared);
        if(trophy)s.write(L"You have earned 1 trophy.",360,y+44,24,PAINT_YELLOW,SIDE_MIDDLE,true);
        button(s,y+92,L"Song list",at==0);
        button(s,y+150,L"Play it again",at==1);
    }
};
}
bool hasCourses(){return canMark()&&state==STATE_NONE&&!flow::hasTask("CGameMainTask");}
void openCourses(){if(hasCourses())openPage(std::make_unique<Courses>());}
void forgetCourseResults(){
    const auto forget=[](const std::string& key){if(!settingText(bestOf(key).c_str(),"").empty())set(bestOf(key).c_str(),"");};
    for(int i=1;i<=kStrengths;++i)forget("day-"+std::to_string(i));
    for(int l=1;l<=kLevels;++l)for(auto* s:{"-a","-b"})forget("level-"+std::to_string(l)+s);
    for(int n=1;n<=kOwn;++n)forget("own-"+std::to_string(n));
}
void dropCourse(){
    if(state!=STATE_NONE)flow::note("Course: %s is dropped",running.key.c_str());
    state=STATE_NONE;
}
void watchCourses(){
    if(state!=STATE_OVER||!listThere||!canFind()||panelOpen())return;
    state=STATE_NONE;
    openPage(std::make_unique<ResultPage>());
}
void showCourseStrip(){
    static std::unique_ptr<Sheet> sheet;
    static bool there=false;
    const bool now=state==STATE_RUNNING&&flow::hasTask("CDifficultyTask");
    if(!now){
        if(std::exchange(there,false))dropPictures();
        return;
    }
    if(flow::noPicture)return;
    const bool fresh=!std::exchange(there,true);
    if(fresh){
        if(!sheet)sheet=std::make_unique<Sheet>();
        sheet->clear();
        sheet->box(60,4,600,80,PAINT_BACK,16,PAINT_PINK);              // the free strip above the headings, as for the missions
        sheet->write(running.name+L",  song "+std::to_wstring(done.size()+1)+L" of "+std::to_wstring(running.songs.size()),360,9,20,PAINT_YELLOW,SIDE_MIDDLE,true,560);
        sheet->write(done.empty()?titleOf(running.songs[0]):L"So far  "+number(total()),360,40,25,PAINT_WHITE,SIDE_MIDDLE,false,560);
    }
    showSheet(*sheet,fresh);
}

void courseListReady(){
    listThere=true;
    if(setting("courses.always",0)&&canMark()&&canBegin())begin(readOwn(1)); // for tests: the random player hardly finds the page
}
CourseView courseView(){
    CourseView v;
    if(state!=STATE_RUNNING&&state!=STATE_OVER)return v;
    v.name=running.name;
    v.finished=int(done.size());
    v.total=total();
    v.best=before.score;
    for(size_t i=0;i<running.songs.size();++i)v.songs.push_back({titleOf(running.songs[i]),chartName(running.songs[i]),i<done.size()?done[i].score:0});
    return v;
}
bool courseBegins(){return state==STATE_CHOSEN;}
bool nextCourseSong(){
    if(state==STATE_STOPPED)dropCourse();
    if(state!=STATE_CHOSEN&&state!=STATE_RUNNING)return false;
    if(std::exchange(again,false)){done.clear();flow::note("Course: %s begins again",running.key.c_str());}
    const auto& e=running.songs[done.size()];
    auto* o=Options();
    state=STATE_RUNNING;
    decided=listThere=false;
    // What the song list does with a song that was chosen, see Decide() and Leave() in `selectmusic.cpp`.
    o->stageId=e.song;
    o->difficulty=e.difficulty;
    o->unknownCD4=0;
    o->unknownCE4=0;
    o->keysEarned+=CurrentSession()->KeysFor(unsigned(e.song));
    AddDrawn(e.song);
    StageBgmTask()->Request(e.song,false,false,true);
    flow::note("Course: song %d of %d, %d %d",int(done.size())+1,int(running.songs.size()),e.song,e.difficulty);
    return true;
}
bool courseRuns(){return state==STATE_RUNNING;}
int courseDifficulty(){return state==STATE_RUNNING?running.songs[done.size()].difficulty:0;}
bool courseCount(int* song,int* all){
    if(state!=STATE_RUNNING)return false;
    *song=int(done.size())+1;
    *all=int(running.songs.size());
    return true;
}
void courseResult(const PlayResult& r){
    if(state!=STATE_RUNNING)return;
    const bool good=setting("courses.pretend",0)!=0;                    // for tests: their player is not that good
    done.push_back({r.base+r.chainBonus+r.clearBonus,r.clear||good,r.fullChain||good});
    flow::note("Course: result %d, song %d %d, %u points, cleared %d",int(done.size()),r.stage,r.difficulty,done.back().score,r.clear);
    if(done.size()==running.songs.size())finish();
}

bool canStopCourse(){return state==STATE_RUNNING&&((flow::hasTask("CResultTask")&&done.size()+1<running.songs.size())||(flow::hasTask("CDifficultyTask")&&!decided));}
void stopCourse(){
    if(!canStopCourse())return;
    state=STATE_STOPPED;
    flow::note("Course: %s is stopped after %d songs",running.key.c_str(),int(done.size()));
}
void leaveCourse(bool restart){
    if(state!=STATE_RUNNING)return;
    if(restart)again=true;
    else if(!again){                                                   // else it only leaves the song
        state=STATE_STOPPED;
        flow::note("Course: %s is stopped in song %d",running.key.c_str(),int(done.size())+1);
    }
}
bool courseStopped(){return state==STATE_STOPPED;}
bool courseSkipsSong(){
    decided=true;
    if(state!=STATE_STOPPED)return false;
    Options()->keysEarned-=CurrentSession()->KeysFor(unsigned(Options()->stageId));
    return true;
}
}
