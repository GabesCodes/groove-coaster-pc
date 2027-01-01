/**
 * @file
 * Shortcuts: what a button, or several controls at the same time, open in the PC edition. The player chooses them on the page
 * Controls of Play.exe, for a controller that has few buttons. The arcade game has nothing like it.
 *
 * Both programs use this file, so they agree on what a shortcut is, how it is written in `controls.ini`, and when it counts.
 * It knows nothing of the game, and of Windows only how to read such a file.
 *
 * A shortcut is a Combo, one to four controls that are held at the same time. A control is one of the ten of the boosters,
 * whatever they are bound to, or another button, direction pad or key.
 */
#pragma once
#include <windows.h>
#include <algorithm>
#include <array>
#include <functional>
#include <string>
#include <vector>

/** Shortcuts for a controller with few buttons. */
namespace shortcuts {
/** What can be opened. */
enum Action {
    MENU,                          ///< The menu, the pause in a song, and back.
    FAVORITE,                      ///< Marks the song in the list as a favorite.
    STOP,                          ///< Ends Free Play in the song list, and leads back to it from the settings of a song. Has to be held for a second.
    FIND,                          ///< The song finder.
    LINK,                          ///< Link Play.
    OPTIONS,                       ///< Options.
    RECORDS,                       ///< Records.
    MISSIONS,                      ///< Missions.
    COURSES,                       ///< Courses.
    RESTART,                       ///< Begins the song again.
    ACTIONS                        ///< Their number.
};
/** Their names in `controls.ini`, section `Shortcuts`. */
inline constexpr const wchar_t* kNames[ACTIONS]={L"Menu",L"Favorite",L"Stop",L"Find",L"LinkPlay",L"Options",L"Records",L"Missions",L"Courses",L"Restart"};
/** One control. */
struct Part {
    /** The kinds of controls. */
    enum Kind {
        booster,                   ///< One of a booster: #number is 0 to 4 for up, down, left, right and the button.
        button,                    ///< A button of a booster's controller, from 1.
        pad,                       ///< A direction of a direction pad there: four for each pad, from 0, in the order of a booster.
        key                        ///< A key of the keyboard, by its scan code with 128 for an extended one.
    } kind=booster;                ///< What it is.
    int side=0,                    ///< The booster, or the one whose controller it is on: 0 left, 1 right. 0 for a key.
        number=0;                  ///< Which one.
    /** The same control. */
    bool operator==(const Part&)const=default;
    /** Any order, to compare chords. */
    auto operator<=>(const Part&)const=default;
};
/** Controls that are held together, sorted. Empty for none. */
using Combo=std::vector<Part>;
/** The chords of all actions. */
using Set=std::array<Combo,ACTIONS>;
constexpr size_t kMost=4;          ///< Controls of a chord at most.
constexpr int kUp=0,               ///< Number of a booster's stick up.
    kDown=1,                       ///< Down.
    kLeft=2,                       ///< Left.
    kRight=3,                      ///< Right.
    kHit=4;                        ///< Its hit button.

/** Both sticks together, both apart, and nothing else: what the game does without another choice. */
inline Set standard(){
    Set s;
    s[FAVORITE]={{Part::booster,0,kRight},{Part::booster,1,kLeft}};
    s[STOP]={{Part::booster,0,kLeft},{Part::booster,1,kRight}};
    return s;
}
/**
 * Whether a chord needs nothing but the boosters. Those are for the menus: a song needs them itself.
 * @param c  The chord.
 * @return True also for an empty one.
 */
inline bool onlyBoosters(const Combo& c){return std::all_of(c.begin(),c.end(),[](const Part& p){return p.kind==Part::booster;});}
/**
 * Whether all of one chord is in another, larger one.
 * @param one    The smaller one.
 * @param large  The larger one.
 * @return False when they are the same.
 */
inline bool within(const Combo& one,const Combo& large){return one.size()<large.size()&&std::includes(large.begin(),large.end(),one.begin(),one.end());}
/**
 * The bit of a booster's control as in `port/devices.hpp`: the right one is shifted by five.
 * @param p  The control.
 * @return One bit, 0 for another kind of control.
 */
inline unsigned bitOf(const Part& p){return p.kind==Part::booster?1u<<(p.side*5+p.number):0;}
/**
 * The bits of all controls of the boosters in a chord.
 * @param c  The chord.
 * @return Up to ten bits.
 */
inline unsigned bitsOf(const Combo& c){unsigned bits=0;for(auto& p:c)bits|=bitOf(p);return bits;}

// ---- As text, such as `L.Right+R.Left`, `L.Button9`, `R.Pad1.Up+L.Hit` or `Key28`
inline constexpr const wchar_t* kWays[]{L"Up",L"Down",L"Left",L"Right",L"Hit"}; ///< Names of a booster's controls.
/**
 * A chord as it is written in the file.
 * @param c  The chord.
 * @return The text, empty for none.
 */
inline std::wstring write(const Combo& c){
    std::wstring out;
    for(auto& p:c){
        if(!out.empty())out+=L'+';
        if(p.kind==Part::key){out+=L"Key"+std::to_wstring(p.number);continue;}
        out+=p.side?L"R.":L"L.";
        if(p.kind==Part::booster)out+=kWays[p.number];
        else if(p.kind==Part::button)out+=L"Button"+std::to_wstring(p.number);
        else out+=L"Pad"+std::to_wstring(p.number/4+1)+L"."+kWays[p.number%4];
    }
    return out;
}
/**
 * Reads what write() has written.
 * @param s  The text.
 * @return The chord, sorted and without doubles. Empty when a part of the text makes no sense.
 */
inline Combo read(const std::wstring& s){
    Combo out;
    const auto count=[](std::wstring_view t,int most){                     // a whole number from 1, 0 for nonsense
        int n=0;
        if(t.empty()||t.size()>3)return 0;
        for(const wchar_t c:t){if(c<L'0'||c>L'9')return 0;n=n*10+(c-L'0');}
        return n<=most?n:0;
    };
    const auto way=[](std::wstring_view t,int many){for(int i=0;i<many;++i)if(t==kWays[i])return i;return -1;};
    for(size_t at=0;at<s.size()||(!s.empty()&&at==s.size());){
        const size_t end=(std::min)(s.find(L'+',at),s.size());               // `windows.h` may have its own min
        std::wstring_view t(s.data()+at,end-at);
        while(!t.empty()&&t.front()==L' ')t.remove_prefix(1);
        while(!t.empty()&&t.back()==L' ')t.remove_suffix(1);
        at=end+1;
        Part p;
        if(t.starts_with(L"Key")){
            p={Part::key,0,count(t.substr(3),255)};
            if(!p.number)return {};
        }else{
            if(!t.starts_with(L"L.")&&!t.starts_with(L"R."))return {};
            p.side=t[0]==L'R';
            t.remove_prefix(2);
            if(t.starts_with(L"Button")){
                p.kind=Part::button;p.number=count(t.substr(6),128);
                if(!p.number)return {};
            }else if(t.starts_with(L"Pad")&&t.size()>5&&t[4]==L'.'){
                const int pad=count(t.substr(3,1),4),to=way(t.substr(5),4);
                if(!pad||to<0)return {};
                p.kind=Part::pad;p.number=(pad-1)*4+to;
            }else if((p.number=way(t,5))<0)return {};
        }
        out.push_back(p);
    }
    std::sort(out.begin(),out.end());
    out.erase(std::unique(out.begin(),out.end()),out.end());
    return out.size()<=kMost?out:Combo{};
}
/**
 * Whether a direction pad is pressed to a side, also between two.
 * @param angle  What it reports: hundredths of a degree, clockwise from up.
 * @param way    0 to 3 for up, down, left, right.
 * @return False when nothing is pressed.
 */
inline bool padHolds(unsigned long angle,int way){
    constexpr unsigned eighths[]{1,9,8,10,2,6,4,5};
    return angle<36000&&eighths[((angle+2250)/4500)%8]>>way&1;
}
/** Why a chord cannot be used. */
enum Wrong {
    FITS,                          ///< It can.
    NEEDED,                        ///< The game needs that control by itself.
    FASTER                         ///< Both sticks the same way up or down, with which the song list runs faster.
};
/**
 * Whether a chord can be a shortcut.
 * @param c  The chord.
 * @return What is wrong with it. An empty one is right: it stands for no shortcut.
 */
inline Wrong check(const Combo& c){
    if(c.empty()||!onlyBoosters(c))return FITS;
    if(c.size()<2)return NEEDED;
    const unsigned bits=bitsOf(c);
    return bits==(1u|1u<<5)||bits==(2u|2u<<5)?FASTER:FITS;
}
/**
 * Reads the shortcuts from `controls.ini` or a profile.
 * @param file  The file.
 * @return What it has. standard() for an action that it does not name, so files from before there were shortcuts work as they did.
 */
inline Set load(const wchar_t* file){
    Set out=standard();
    for(int a=0;a<ACTIONS;++a){
        wchar_t text[260]{};
        GetPrivateProfileStringW(L"Shortcuts",kNames[a],L"?",text,260,file);
        if(text[0]==L'?')continue;
        out[size_t(a)]=read(text);
        if(check(out[size_t(a)])!=FITS)out[size_t(a)].clear();
    }
    return out;
}

/**
 * Finds out which shortcuts are pressed, once a frame.
 *
 * In a menu it also keeps what belongs to a shortcut away from the game, or "both buttons" would choose a song first. For that
 * a control that is a part of a chord of several waits a few frames for the others. In a song nothing is ever kept or delayed.
 */
class Watcher {
    /** What is known about one chord. */
    struct State {
        int held=0;                ///< Frames for which it is complete.
        bool done=false,           ///< It has counted, or a larger one has. Until something of it is let go.
            late=false;            ///< It is complete and counts when it is let go, because it is a part of a larger one.
    };
    Set set;                       ///< The chords.
    std::array<State,ACTIONS> states{}; ///< One for each.
    unsigned kept=0,               ///< Bits that belong to a shortcut, until they are let go.
        given=0,                   ///< Bits that the game has.
        before=0;                  ///< What was held in the last frame.
    int waiting[10]{},             ///< Frames for which a bit has waited for others, 0 for not at all.
        pulse[10]{};               ///< Frames for which a short push that waited is still given to the game.
    bool song=false;               ///< The last frame was one of a song.
    /**
     * Whether an action means something now.
     * @param a       The action.
     * @param inSong  A song is played.
     * @return False also when it has no shortcut.
     */
    bool counts(int a,bool inSong)const{
        if(set[size_t(a)].empty())return false;
        return inSong?(a==MENU||a==RESTART)&&!onlyBoosters(set[size_t(a)]):a!=RESTART;
    }
public:
    static constexpr int kWait=5,  ///< Frames that a control waits for the others of its chord.
        kHold=8,                   ///< Frames for which a chord of the boosters alone has to be held, so that it does not happen by chance.
        kStop=60,                  ///< Frames for Action::STOP.
        kPulse=2;                  ///< Frames that a short push lasts.
    /**
     * Takes other chords. What cannot be used, see check(), is left out.
     * @param s  A chord for each action.
     */
    void use(const Set& s){
        *this=Watcher();
        for(int a=0;a<ACTIONS;++a)if(check(s[size_t(a)])==FITS)set[size_t(a)]=s[size_t(a)];
    }
    /** The chords. */
    const Set& chords()const{return set;}
    /**
     * A frame.
     * @param bits    What the boosters hold, ten bits.
     * @param holds   Whether another control is held.
     * @param inSong  A song is played, and no menu is open over it.
     * @param[out] fired  One bit for each action that is pressed in this frame.
     * @return What the game gets of `bits`.
     */
    unsigned feed(unsigned bits,const std::function<bool(const Part&)>& holds,bool inSong,unsigned& fired){
        fired=0;
        if(inSong!=song){                                              // nothing of a menu goes on in a song, nor the other way round
            song=inSong;
            for(auto& s:states)s={0,true,false};                       // what is held now has to be let go first
            std::fill(std::begin(waiting),std::end(waiting),0);
            std::fill(std::begin(pulse),std::end(pulse),0);
            given=bits;
        }
        const auto down=[&](const Part& p){return p.kind==Part::booster?(bits&bitOf(p))!=0:holds(p);};
        std::array<bool,ACTIONS> all{};
        unsigned part=0;                                               // bits of chords of several that could still become complete
        for(int a=0;a<ACTIONS;++a)if(counts(a,inSong)){
            const auto& c=set[size_t(a)];
            all[size_t(a)]=std::all_of(c.begin(),c.end(),down);
            if(c.size()>1)part|=bitsOf(c);
        }
        for(int a=0;a<ACTIONS;++a){
            auto& s=states[size_t(a)];
            const auto& c=set[size_t(a)];
            if(!counts(a,inSong)){s={};continue;}
            if(!all[size_t(a)]){
                if(s.late&&!s.done)fired|=1u<<a;
                s={};
                continue;
            }
            ++s.held;
            bool smaller=false;                                        // a larger one may follow, or is there
            for(int b=0;b<ACTIONS;++b)if(b!=a&&counts(b,inSong)&&within(c,set[size_t(b)])){smaller=true;if(all[size_t(b)])s.done=true;}
            if(s.done)continue;
            const int least=a==STOP?kStop:onlyBoosters(c)?kHold:1;
            if(s.held<least)continue;
            if(smaller){s.late=true;continue;}
            fired|=1u<<a;
            s.done=true;
        }
        if(inSong){kept=0;given=before=bits;return bits;}
        for(int a=0;a<ACTIONS;++a)if(all[size_t(a)])kept|=bitsOf(set[size_t(a)]);
        kept&=bits;
        unsigned out=0;
        for(int i=0;i<10;++i){
            const unsigned bit=1u<<i;
            if(kept&bit){waiting[i]=pulse[i]=0;given&=~bit;continue;}
            if(pulse[i]&&--pulse[i])out|=bit;
            if(!(bits&bit)){
                if(waiting[i]){pulse[i]=kPulse;out|=bit;waiting[i]=0;} // it was shorter than the wait
                given&=~bit;
                continue;
            }
            if(!(given&bit)&&!(before&bit)&&part&bit)waiting[i]=1;
            else if(waiting[i]&&++waiting[i]>kWait)waiting[i]=0;
            if(!waiting[i]){given|=bit;out|=bit;}
        }
        before=bits;
        return out;
    }
};
}
