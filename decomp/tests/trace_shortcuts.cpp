/**
 * @file
 * The rules of the shortcuts, `port/shortcuts.hpp`, and what the mapper makes of them, without a game and without a controller.
 * For `test_shortcuts.py`. Prints a line for each rule and ends with 1 when one is broken.
 */
/** Keeps `min` and `max` of `windows.h` away. */
#define NOMINMAX
#include "../../port/mapper.hpp"
#include <cstdio>
#include <random>
#include <set>

namespace {
using namespace shortcuts;
std::mt19937 dice(30);             ///< Random numbers, the same in every run.
int faults=0;                      ///< Rules that are broken.
/** A number from 0 to n-1. */
int any(int n){return int(dice()%unsigned(n));}
/** Prints whether a rule holds. */
void rule(bool ok,const char* what){printf("%s %s\n",ok?"ok  ":"FAIL",what);faults+=!ok;}
/** A control of a booster. */
Part of(int side,int n){return {Part::booster,side,n};}
/** Another button of a controller. */
Part extra(int n,int side=0){return {Part::button,side,n};}
/** A game in small: feeds frames to a Watcher. */
struct Play {
    Watcher w;                     ///< What is tested.
    bool song=false;               ///< A song is played.
    std::vector<Part> others;      ///< What is held besides the boosters.
    unsigned seen=0,               ///< All bits that the game got since the last clear().
        now=0,                     ///< Those of the last frame.
        fired=0;                   ///< All actions since then.
    int presses=0,                 ///< How often a bit began for the game.
        times=0;                   ///< How often something fired.
    /** Begins with a set. */
    explicit Play(const Set& s){w.use(s);}
    /** Holds bits for some frames. */
    void hold(unsigned bits,int frames){
        for(int i=0;i<frames;++i){
            unsigned f=0;
            const unsigned out=w.feed(bits,[&](const Part& p){return std::find(others.begin(),others.end(),p)!=others.end();},song,f);
            for(int b=0;b<10;++b)presses+=(out&~now)>>b&1;
            now=out;seen|=out;fired|=f;times+=f!=0;
        }
    }
    /** Lets go, and forgets what was seen. */
    void clear(){others.clear();hold(0,10);seen=fired=0;presses=times=0;}
};
constexpr unsigned HIT_L=16,       ///< Bit of the left hit button.
    HIT_R=16<<5,                   ///< That of the right one.
    UP_L=1;                        ///< The left stick up.
/** A chord from its controls. */
Combo chord(std::vector<Part> p){std::sort(p.begin(),p.end());return p;}
/** The text in `controls.ini`. */
void texts(){
    bool same=true;
    for(int i=0;i<20000;++i){
        Combo c;
        for(int n=any(int(kMost)+1);n>0;--n){
            const int kind=any(4);
            c.push_back({Part::Kind(kind),kind==Part::key?0:any(2),kind==Part::booster?any(5):kind==Part::pad?any(16):1+any(kind==Part::key?255:128)});
        }
        std::sort(c.begin(),c.end());c.erase(std::unique(c.begin(),c.end()),c.end());
        same&=read(write(c))==c;
    }
    rule(same,"20000 random shortcuts are read as they were written");
    bool none=true;
    for(auto* bad:{L"L",L"L.",L"X.Up",L"L.Button0",L"L.Button129",L"L.Buttonx",L"Key0",L"Key256",L"Key",L"L.Pad5.Up",L"L.Pad1.Hit",L"L.Pad1",L"L.Up+",L"+",L"L.Up++R.Up",
                   L"L.Up+R.Up+L.Hit+R.Hit+Key5",L"L.Button99999999999",L"l.up"})none&=read(bad).empty();
    rule(none,"nonsense is no shortcut");
    rule(read(L" R.Left + L.Right ")==standard()[FAVORITE]&&read(L"L.Up+L.Up").size()==1,"order, spaces and doubles do not matter");
}
/** What happens in menus. */
void menus(){
    Set s;
    s[MENU]={extra(9)};
    Play p(s);
    p.others={extra(9)};p.hold(0,30);
    rule(p.fired==1u<<MENU&&p.times==1,"a single button counts once, however long it is held");
    p.clear();p.hold(HIT_L,3);
    rule(!p.fired&&p.seen==HIT_L&&p.presses==1,"the boosters stay as they are beside it");
    p.others={extra(9)};p.hold(HIT_L|UP_L,3);
    rule(p.seen==(HIT_L|UP_L),"also while it is held");

    s={};s[LINK]=chord({of(0,kHit),of(1,kHit)});
    Play both(s);
    both.hold(HIT_L,2);both.hold(HIT_L|HIT_R,30);both.hold(HIT_R,2);
    rule(both.fired==1u<<LINK&&both.times==1&&!both.seen,"both buttons together open Link Play, and the game sees neither of them");
    both.clear();both.hold(HIT_L|HIT_R,3);
    rule(!both.fired&&!both.seen,"held for a moment only it is nothing");
    both.clear();both.hold(HIT_L,20);
    rule(both.seen==HIT_L&&both.presses==1&&!both.fired,"one of them alone still chooses, a moment later");
    both.clear();both.hold(HIT_L,2);both.hold(0,10);
    rule(both.seen==HIT_L&&both.presses==1,"also when it is only tapped");
    both.clear();both.hold(UP_L,1);
    rule(both.seen==UP_L,"what belongs to no combination is not delayed at all");
    both.clear();for(int i=0;i<10;++i){both.hold(HIT_L,3);both.hold(0,3);}both.hold(0,5);
    rule(both.presses==10,"ten quick taps are ten presses");

    s={};s[MENU]={extra(9)};s[FIND]=chord({extra(9),of(0,kUp)});
    Play more(s);
    more.others={extra(9)};more.hold(0,20);
    rule(!more.fired,"a button that also begins a combination waits");
    more.others.clear();more.hold(0,1);
    rule(more.fired==1u<<MENU,"and counts when it is let go");
    more.clear();more.others={extra(9)};more.hold(0,20);more.hold(UP_L,10);more.hold(0,5);more.others.clear();more.hold(0,5);
    rule(more.fired==1u<<FIND&&more.times==1&&!more.seen,"with the stick up it is only the finder, and the list does not move");
    more.clear();more.hold(UP_L,20);
    rule(more.seen==UP_L&&!more.fired,"the stick alone moves the list");

    s={};s[STOP]=chord({extra(9),of(1,kHit)});
    Play stop(s);
    stop.others={extra(9)};stop.hold(HIT_R,50);
    rule(!stop.fired,"Free Play does not stop before a second");
    stop.hold(HIT_R,15);
    rule(stop.fired==1u<<STOP&&!stop.seen,"but then");

    s={};s[MENU]={of(0,kHit)};s[FIND]=chord({of(0,kUp),of(1,kUp)});
    Play wrong(s);
    wrong.hold(HIT_L,20);wrong.hold(UP_L|UP_L<<5,20);
    rule(!wrong.fired&&wrong.presses==3,"what the game needs by itself is refused");
}
/** What happens in songs. */
void songs(){
    Set s;
    s[MENU]={extra(9)};s[RESTART]=chord({extra(9),of(0,kHit)});s[LINK]=chord({of(0,kHit),of(1,kHit)});s[FAVORITE]=chord({of(0,kRight),of(1,kLeft)});s[FIND]={extra(3)};
    Play p(s);
    p.song=true;p.hold(0,1);
    bool same=true;
    unsigned fired=0;
    for(int i=0;i<200000;++i){
        const unsigned bits=dice()&1023;
        unsigned f=0;
        same&=p.w.feed(bits,[](const Part&){return false;},true,f)==bits;
        fired|=f;
    }
    rule(same&&!fired,"in a song the boosters are never touched and open nothing, 200000 random frames");
    p.clear();p.others={extra(3)};p.hold(0,5);
    rule(!p.fired,"the finder has no place in a song");
    p.clear();p.others={extra(9)};p.hold(0,2);p.others.clear();p.hold(0,2);
    rule(p.fired==1u<<MENU,"another button pauses");
    p.clear();p.others={extra(9)};p.hold(0,2);p.hold(HIT_L,2);
    rule(p.fired==1u<<RESTART&&p.seen==HIT_L,"and with a booster it begins again, which the song sees too");
    p.clear();p.song=false;p.others={extra(9)};p.hold(0,3);p.song=true;p.hold(0,20);p.others.clear();p.hold(0,3);
    rule(p.times==0,"a button that is held into a song does not count there");
}
/** A set that is not used changes nothing, and nothing gets stuck. */
void random(){
    Play none{Set{}};
    bool same=true;
    unsigned fired=0;
    for(int i=0;i<200000;++i){
        const unsigned bits=dice()&dice()&1023;
        unsigned f=0;
        same&=none.w.feed(bits,[](const Part&){return true;},false,f)==bits;
        fired|=f;
    }
    rule(same&&!fired,"without shortcuts the menus get exactly what is held");
    int stuck=0,invented=0;
    for(int round=0;round<2000;++round){
        Set s;
        for(auto& c:s)if(any(2)){for(int n=1+any(3);n>0;--n)c.push_back(any(3)?of(any(2),any(5)):extra(1+any(3)));c=chord(c);c.erase(std::unique(c.begin(),c.end()),c.end());}
        Play p(s);
        unsigned bits=0,recent[10]{};
        for(int i=0;i<200;++i){
            if(!any(4))bits^=1u<<any(10);
            if(!any(10)){p.others.clear();if(any(2))p.others.push_back(extra(1+any(3)));}
            p.song=i/50%2!=0;
            p.hold(bits,1);
            unsigned lately=bits;
            for(auto b:recent)lately|=b;
            invented+=(p.now&~lately)!=0;
            for(int k=9;k>0;--k)recent[k]=recent[k-1];
            recent[0]=bits;
        }
        p.others.clear();p.song=false;p.hold(0,10);
        stuck+=p.now!=0;
        p.clear();p.hold(HIT_L,30);
        stuck+=p.now!=HIT_L;
    }
    rule(!stuck,"after 2000 random sets and hands nothing stays pressed, and a button works again");
    rule(!invented,"the game never gets a press that nobody made");
}
/** What the mapper takes from the player. */
void mappers(){
    using mapper::ChordListener;
    std::vector<mapper::Controller> all(2);
    for(auto& c:all){c.axes.fill(true);for(auto& h:c.state.rgdwPOV)h=0xffffffffu;}
    auto m=mapper::standard(1);
    std::array<bool,256> keys{};
    const auto now=[&]{return mapper::heldParts(m,all,keys);};
    auto& s=all[0].state;
    s.rgbButtons[0]=s.rgbButtons[8]=128;s.lX=1000;s.rgdwPOV[1]=4500;keys[28]=keys[57]=keys[1]=true;
    // Button 1 and Space are the left hit button, axis X its stick, button 9, pad 2 and Enter are free, Escape is never taken.
    const auto want=chord({of(0,kHit),of(0,kRight),extra(9),{Part::pad,0,4},{Part::pad,0,7},{Part::key,0,28}});
    rule(now()==want,"it sees what is held: boosters by what they do, everything else by itself");
    all[1].state.rgbButtons[4]=128;
    rule(now()==want,"a controller of nobody is left out");
    all[1].state={};all[0].state={};for(auto& c:all)for(auto& h:c.state.rgdwPOV)h=0xffffffffu;keys={};
    ChordListener l;
    s.rgbButtons[8]=128;
    l.begin(MENU,now());
    rule(l.feed(now())==ChordListener::Result::waiting,"what is held at the beginning does not count");
    s.rgbButtons[8]=0;l.feed(now());
    s.rgbButtons[8]=128;const auto first=l.feed(now());
    s.rgbButtons[0]=128;l.feed(now());s.rgbButtons[8]=0;l.feed(now());s.rgbButtons[0]=0;
    rule(first==ChordListener::Result::more&&l.feed(now())==ChordListener::Result::done&&!l.active()&&l.soFar()==chord({extra(9),of(0,kHit)}),
         "two controls, pressed and let go one after the other, are a combination");
    l.begin(MENU,now());s.rgbButtons[0]=128;l.feed(now());s.rgbButtons[0]=0;
    rule(l.feed(now())==ChordListener::Result::needed&&l.active(),"a booster's button alone is refused, and it asks again");
    s.lY=s.lRy=-1000;l.feed(now());s.lY=s.lRy=0;
    rule(l.feed(now())==ChordListener::Result::faster,"both sticks up are refused");
    for(int n=10;n<15;++n)s.rgbButtons[n]=128;
    l.feed(now());for(int n=10;n<15;++n)s.rgbButtons[n]=0;
    rule(l.feed(now())==ChordListener::Result::many,"five controls are too many");
    m.shortcuts[MENU]={extra(9)};
    rule(mapper::shortcutConflict(m,all).empty(),"nothing is wrong with a free button");
    m.shortcuts[FIND]={extra(9)};
    rule(mapper::shortcutConflict(m,all).find(L"twice")!=std::wstring::npos,"the same shortcut for two things is noticed");
    m.shortcuts[FIND]={extra(2)};
    rule(mapper::shortcutConflict(m,all).find(L"belongs to a booster")!=std::wstring::npos,"and a button that is a booster's now");
    m.shortcuts[FIND].clear();m.shortcuts[RESTART]=chord({of(0,kHit),of(1,kHit)});
    rule(mapper::shortcutConflict(m,all).find(L"another button")!=std::wstring::npos,"and a restart that could never work");
    auto other=mapper::standard(1);
    rule(mapper::same(other,mapper::standard(1))&&!mapper::same(other,m),"profiles with other shortcuts are not the same");
}
/** The files. */
void files(const wchar_t* folder){
    const std::filesystem::path file=std::filesystem::path(folder)/L"controls.ini";
    std::filesystem::remove(file);
    auto m=mapper::standard(1);
    m.shortcuts[MENU]={extra(9)};m.shortcuts[STOP].clear();m.shortcuts[FIND]=chord({extra(9),of(1,kUp)});
    rule(!mapper::write(file,m,L"Test")&&mapper::same(mapper::read(file,1),m)&&load(file.c_str())==m.shortcuts,"the game reads what the mapper has written, also that there is none");
    WritePrivateProfileStringW(L"Shortcuts",nullptr,nullptr,file.c_str());
    rule(load(file.c_str())==standard(),"a file from before has the usual signs");
    WritePrivateProfileStringW(L"Shortcuts",L"Menu",L"L.Hit",file.c_str());WritePrivateProfileStringW(L"Shortcuts",L"Find",L"rubbish",file.c_str());
    rule(load(file.c_str())[MENU].empty()&&load(file.c_str())[FIND].empty(),"what cannot be a shortcut is left out");
}
}
/** Runs all rules. The argument is a folder for a file. */
int wmain(int n,wchar_t** v){
    if(n<2)return 2;
    texts();menus();songs();random();mappers();files(v[1]);
    printf("%d faults\n",faults);
    return faults?1:0;
}
