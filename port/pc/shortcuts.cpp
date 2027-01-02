/**
 * @file
 * The player's shortcuts in the running game, see `shortcuts.hpp`.
 */
#include "../flow/flow.hpp"
#include "../flow/buttons.hpp"
#include "../devices.hpp"
#include "pages.hpp"
#include "shortcuts.hpp"
#include "store.hpp"
#include <utility>
#include <xinput.h>

/** In `controls.cpp`. */
namespace flow {int lookForControllers();}
namespace pc {
namespace {
using namespace shortcuts;
/**
 * The keyboard and the controllers once more, only when there is a shortcut to look for. The boosters have theirs in
 * `port/flow/controls.cpp`. That file has the machine code of the arcade program, because songs use it, so nothing of this is there.
 */
devices::Devices others;
devices::Devices::Around seen;     ///< What #others report in this frame.
Set chosen;                        ///< What the player has chosen.
Watcher watcher;                   ///< Sees them. Without those that `sticks.hpp` looks after.
bool there=false,                  ///< #chosen was read.
    any=false,                     ///< #watcher has something to do.
    inSongs=false,                 ///< Also in a song.
    begun=false;                   ///< See shortcutsCount().
int favorite=0,                    ///< Frames for which the shortcut for a favorite still counts: the list may be moving.
    stop=0;                        ///< The same for the end of Free Play.
/** For tests, `test.hold`: `CSelectMusicTask+200-210:L.Button9` and so on, with `;` between them. Frames count from the beginning of a screen. */
struct Held {
    std::string screen;            ///< Name of the task.
    int from=0,                    ///< First frame.
        to=0,                      ///< Last frame.
        begins=-1;                 ///< Frame in which the screen began.
    Combo parts;                   ///< What is held.
};
std::vector<Held> script;          ///< All of them.
int frames=0;                      ///< Frames so far.
/** The file with the controls, beside the program. */
std::wstring controlsFile(){
    wchar_t path[MAX_PATH]{};
    GetModuleFileNameW(nullptr,path,MAX_PATH);
    std::wstring file(path);
    file.resize(file.find_last_of(L"\\/")+1);
    return file+L"controls.ini";
}
/** A text of plain letters for the log. */
std::string plain(const std::wstring& s){std::string out;for(const wchar_t c:s)out+=char(c);return out;}
/** Reads the shortcuts when they are first needed. */
void prepare(){
    if(std::exchange(there,true))return;
    chosen=load(controlsFile().c_str());
    if(const auto test=settingText("test.shortcuts","");!test.empty()){ // for tests: `Menu=L.Button9;Favorite=`
        for(size_t at=0;at<test.size();){
            const auto end=std::min(test.find(';',at),test.size()),is=test.find('=',at);
            const std::wstring name(test.begin()+std::ptrdiff_t(at),test.begin()+std::ptrdiff_t(is)),what(test.begin()+std::ptrdiff_t(is)+1,test.begin()+std::ptrdiff_t(end));
            for(int a=0;a<ACTIONS;++a)if(name==kNames[a])chosen[size_t(a)]=read(what);
            at=end+1;
        }
    }
    const auto holds=settingText("test.hold","");
    for(size_t at=0;at<holds.size();){
        const auto end=std::min(holds.find(';',at),holds.size()),plus=holds.find('+',at),dash=holds.find('-',at),colon=holds.find(':',at);
        Held h{holds.substr(at,plus-at),std::stoi(holds.substr(plus+1)),std::stoi(holds.substr(dash+1)),-1,{}};
        h.parts=read(std::wstring(holds.begin()+std::ptrdiff_t(colon)+1,holds.begin()+std::ptrdiff_t(end)));
        script.push_back(h);
        at=end+1;
    }
    auto mine=chosen;
    for(const Action a:{FAVORITE,STOP})if(usualSign(a))mine[a].clear();
    watcher.use(mine);
    for(int a=0;a<ACTIONS;++a)if(const auto& c=watcher.chords()[size_t(a)];!c.empty()){
        any=true;
        inSongs|=(a==MENU||a==RESTART)&&!onlyBoosters(c);
        const auto text=write(c);
        flow::note("Shortcut: %s is %s",plain(kNames[a]).c_str(),plain(text).c_str());
    }
}
bool started=false;                ///< #others is running.
ULONGLONG plugged=0;               ///< When Windows has told of a new device, or one that is gone. 0 for nothing to do.
/** Fills #seen. */
void lookAround(){
    if(flow::testPresses()){seen={};for(auto& p:seen.pads)for(auto& hat:p.rgdwPOV)hat=0xffffffffu;return;}
    if(!std::exchange(started,true))others.start(flow::window,GetModuleHandleW(nullptr));
    others.read();                 // notices whether the window is in front
    seen=others.around();
}
/** Whether a control was held at the last lookAround(). */
bool holdsPart(const Part& p){
    if(p.kind==Part::key)return (seen.keys[size_t(p.number)]&128)!=0;
    const auto& pad=seen.pads[size_t(p.side)];
    if(p.kind==Part::button)return (pad.rgbButtons[p.number-1]&128)!=0;
    return p.kind==Part::pad&&padHolds(pad.rgdwPOV[p.number/4],p.number%4);
}
/** A control in a few words. */
std::wstring partName(const Part& p){
    constexpr const wchar_t* ways[]{L"up",L"down",L"left",L"right",L"button"};
    const std::wstring side=p.side?L"Right ":L"Left ";
    if(p.kind==Part::booster)return side+ways[p.number];
    if(p.kind==Part::button)return L"Button "+std::to_wstring(p.number);
    if(p.kind==Part::pad)return std::wstring(L"D-pad ")+ways[p.number%4];
    wchar_t name[64]{};
    return GetKeyNameTextW(LONG((p.number&127)<<16|(p.number&128)<<17),name,64)>0?name:L"Key "+std::to_wstring(p.number);
}
/** Whether a control other than those of the boosters is held. */
bool holds(const Part& p){
    for(auto& h:script)if(h.begins>=0&&frames-h.begins>=h.from&&frames-h.begins<=h.to&&std::find(h.parts.begin(),h.parts.end(),p)!=h.parts.end())return true;
    return holdsPart(p);
}
/** What the test holds of the boosters. */
unsigned tested(){
    unsigned bits=0;
    for(auto& h:script){
        if(h.begins<0&&flow::hasTask(h.screen.c_str()))h.begins=frames;
        if(h.begins>=0&&frames-h.begins>=h.from&&frames-h.begins<=h.to)bits|=bitsOf(h.parts);
    }
    return bits;
}
/** Does what the player has asked for. */
void act(unsigned fired){
    if(favorite)--favorite;
    if(stop)--stop;
    if(!fired||!begun)return;
    for(int a=0;a<ACTIONS;++a)if(fired>>a&1)flow::note("Shortcut: %s",plain(kNames[a]).c_str());
    if(fired>>FAVORITE&1)favorite=20;
    if(fired>>STOP&1)stop=20;
    if(fired>>MENU&1){pressMenuKey();return;}
    constexpr std::pair<Action,int> keys[]{{FIND,VK_F3},{LINK,VK_F7},{OPTIONS,VK_F1},{RECORDS,VK_F2},{MISSIONS,VK_F4},{COURSES,VK_F6},{RESTART,VK_F5}};
    for(auto& [a,key]:keys)if(fired>>a&1)pressShortKey(key);
}
}
void controllersChange(){plugged=GetTickCount64();}
void watchControllers(){
    // Windows tells it several times for one controller, and before it can be opened. In a song nothing may stop the game, so it waits for the end.
    if(!plugged||GetTickCount64()-plugged<1000||flow::hasTask("CGameMainTask"))return;
    plugged=0;
    const int there_=flow::lookForControllers();
    if(there_<0)return;
    if(started)others.look();
    flow::note("Controllers: %d now",there_);
}
void readWithShortcuts(){
    prepare();
    ++frames;
    const bool song=flow::hasTask("CGameMainTask")&&!panelOpen();
    if(!any||(song&&!inSongs)){flow::readControls();return;}
    unsigned fired=0;
    const unsigned test=tested();
    auto& now=flow::buttonStates();
    const auto last=now;           // with what the game was given in the last frame
    flow::readControls();
    const unsigned bits=now.held|test;
    lookAround();
    if(song)watcher.feed(bits,holds,true,fired);
    else{                          // the frame once more, with what the game shall see
        now=last;
        now.feed(watcher.feed(bits,holds,false,fired));
    }
    act(fired);
}
void shortcutsCount(bool ready){begun=ready;}
bool favoriteShortcut(){return std::exchange(favorite,0)>0;}
bool stopShortcut(){return std::exchange(stop,0)>0;}
bool usualSign(Action a){prepare();static const Set usual=standard();return chosen[a]==usual[a];}
std::wstring shortcutName(Action a){
    prepare();
    std::wstring out;
    for(auto& p:chosen[a])out+=(out.empty()?L"":L" + ")+partName(p);
    return out;
}
unsigned startButtons(){
    prepare();
    unsigned out=XINPUT_GAMEPAD_START|XINPUT_GAMEPAD_BACK;
    for(auto& c:chosen)for(auto& p:c)if(p.kind==Part::button){
        if(p.number==7)out&=~unsigned(XINPUT_GAMEPAD_BACK);            // their numbers in DirectInput
        if(p.number==8)out&=~unsigned(XINPUT_GAMEPAD_START);
    }
    return out;
}
}
