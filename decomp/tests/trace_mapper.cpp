/**
 * @file
 * Compares `port/mapper.hpp`, on which Controls.exe is built, with the class of the game that reads `controls.ini`,
 * `port/devices.hpp`. The game's class is taken as it is, only its private parts are opened. See `test_mapper.py`.
 */
/** Keeps `min` and `max` of `windows.h` away. */
#define NOMINMAX
#include <windows.h>
#include <algorithm>
#include <array>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <random>
#include <string>
#include <utility>
#include <vector>
/** The same as in `devices.hpp`, because `dinput.h` is included here first. */
#define DIRECTINPUT_VERSION 0x0800
#include <dinput.h>
#include <xinput.h>
#include <wrl/client.h>
/** Opens the game's class for this test: everything in a struct is public. All other headers are included before. */
#define class struct
#include "../../port/devices.hpp"
#undef class
#include "../../port/mapper.hpp"

namespace {
namespace fs=std::filesystem;
std::mt19937 dice;                 ///< Random numbers. Each part of the test has its own, the same in every run.
int faults=0;                      ///< Differences found.
/** A number from 0 to n-1. */
int any(int n){return int(dice()%unsigned(n));}
/** Counts a fault and prints the first ones. */
void check(bool ok,const char* what){if(!ok&&++faults<10)printf("wrong: %s\n",what);}
/** The folder of this program, where the game's class looks for `controls.ini`. */
fs::path here(){wchar_t p[MAX_PATH]{};GetModuleFileNameW(nullptr,p,MAX_PATH);return fs::path(p).parent_path();}
/** Whether two bindings are equal in every field of the game. */
bool equal(const devices::Binding& a,const devices::Binding& b){
    return a.device==b.device&&a.axisX==b.axisX&&a.axisY==b.axisY&&a.hat==b.hat&&a.threshold==b.threshold&&a.flipX==b.flipX&&
        a.flipY==b.flipY&&a.buttons==b.buttons&&a.keyboard==b.keyboard;
}
/** A random mapping that the file can hold. */
mapper::Mapping mapping(){
    mapper::Mapping m;
    for(auto& b:m){
        b.keys={any(9),any(9),any(9),any(5),1+any(1000),any(2)>0,any(2)>0,{},{}};
        for(auto& n:b.keys.buttons)n=any(3)?unsigned(any(129)):0;
        for(auto& n:b.keys.keyboard)n=any(5)?unsigned(any(256)):0;
        b.name=L"Pad \x30b0 \xe9";b.id=L"{1}";b.type=L"{2}";
    }
    return m;
}
/** A controller with random axes and a random state. Values at the threshold are common. */
mapper::Controller controller(const mapper::Mapping& m){
    mapper::Controller c;
    for(auto& a:c.axes)a=any(4)>0;
    LONG* const axes[]{&c.state.lX,&c.state.lY,&c.state.lZ,&c.state.lRx,&c.state.lRy,&c.state.lRz,&c.state.rglSlider[0],
        &c.state.rglSlider[1]};
    for(auto* a:axes){
        const int edge=m[size_t(any(2))].keys.threshold+any(3)-1;
        *a=any(2)?any(2401)-1200:any(2)?edge:-edge;
    }
    for(auto& b:c.state.rgbButtons)b=any(3)?0:BYTE(any(256));
    for(auto& h:c.state.rgdwPOV)h=any(2)?0xffffffffu:any(2)?DWORD(any(8)*4500):DWORD(any(40000));
    return c;
}
/** Writes files with Controls.exe's code and with random text, reads them with both, and compares what they press. */
void files(int rounds){
    const auto file=here()/L"controls.ini";
    long long states=0,pressed=0;
    int noticed=0;
    for(int round=0;round<rounds;++round){
        devices::Devices game;
        game.count=any(4);
        fs::remove(file);
        const auto m=mapping();
        const int kind=round%3;
        if(kind==1){                                                       // an old file with comments and other things
            std::ofstream(file)<<"; my notes\n[Left]\nDevice=3\nX=99\nOther=5\n[Right]\nDevice=-4\n; more\n[Else]\nX=1\n";
        }else if(kind==2){                                                 // a file made by hand, with gaps and nonsense
            std::ofstream out(file);
            for(auto* section:{"Left","Right"}){
                if(!any(8))continue;
                out<<"["<<section<<"]\n";
                for(auto& [key,value]:mapper::values(m[0].keys)){
                    if(!any(3))continue;
                    out<<fs::path(key).string()<<"="<<(any(5)?any(1100)-50:value)<<(any(9)?"":" ; note")<<(any(9)?"\n":"x\n");
                }
            }
        }
        if(kind!=2)check(!mapper::write(file,m,L"Test"),"a file could not be written");
        game.load();
        const auto mine=mapper::read(file,game.count);
        for(size_t side=0;side<2;++side){
            check(equal(game.bindings[side],mine[side].keys),"the game reads another value than Controls.exe");
            if(kind!=2)check(equal(game.bindings[side],m[side].keys),"the game reads another value than was written");
            if(!kind)check(mine[side].name==m[side].name&&mine[side].id==m[side].id,"the controller's name was lost");
        }
        if(kind==1){
            std::ifstream in(file);
            const std::string all((std::istreambuf_iterator<char>(in)),{});
            for(auto* kept:{"; my notes","Other=5","; more","[Else]\nX=1"})check(all.find(kept)!=all.npos,"a comment was lost");
        }
        for(int i=0;i<2000;++i){
            const auto c=controller(mine);
            for(size_t side=0;side<2;++side){
                const unsigned bits=mapper::held(mine[side].keys,c);
                check(bits==devices::Devices::held(game.bindings[side],c.axes,c.state),"the picture shows something else than the game");
                auto other=mine[side].keys;                                // must be noticed: up and down exchanged
                other.flipY=!other.flipY;
                noticed+=bits!=devices::Devices::held(other,c.axes,c.state);
                ++states;pressed+=bits!=0;
            }
        }
        check(!fs::exists(here()/L"controls.ini.new"),"the copy was left behind");
    }
    for(int n=0;n<4;++n){                                                  // without a file
        fs::remove(file);
        devices::Devices game;
        game.count=n;
        game.load();
        const auto mine=mapper::standard(n);
        for(size_t side=0;side<2;++side)check(equal(game.bindings[side],mine[side].keys),"another default than the game's");
    }
    check(noticed>states/20,"exchanged directions were not noticed");
    printf("%d files, %lld states, %lld with something pressed, %d of the wrong ones noticed\n",rounds,states,pressed,noticed);
}
/** One physical control for each direction and the button, and how they appear in a state. */
struct Hands {
    int kind,                      ///< 0 stick, 1 direction pad, 2 buttons, 3 stick sideways and buttons, 4 the reverse.
        axisX,                     ///< Axis for sideways, from 0.
        axisY,                     ///< Axis for up and down, from 0.
        hat,                       ///< Direction pad, from 0.
        keys[5];                   ///< Buttons for up, down, left, right and the booster's button, from 0.
    bool rightIsPositive,          ///< The axis grows to the right.
        upIsPositive;              ///< The axis grows upward.
    LONG drift;                    ///< Where the axes rest.
    /** Moves the controller: 0 up, 1 down, 2 left, 3 right, 4 button, -1 lets go. */
    void move(mapper::Controller& c,int what)const{
        LONG* const axes[]{&c.state.lX,&c.state.lY,&c.state.lZ,&c.state.lRx,&c.state.lRy,&c.state.lRz,&c.state.rglSlider[0],
            &c.state.rglSlider[1]};
        c.state={};
        for(auto* a:axes)*a=drift;
        for(auto& h:c.state.rgdwPOV)h=0xffffffffu;
        if(what<0)return;
        if(what==4){c.state.rgbButtons[keys[4]]=128;return;}
        const bool sideways=what>1;
        const int way=kind<3?kind:(kind==3)==sideways?0:2;
        if(way==0){
            const bool positive=sideways?(what==3)==rightIsPositive:(what==0)==upIsPositive;
            *axes[sideways?axisX:axisY]=positive?1000:-1000;
        }else if(way==1)c.state.rgdwPOV[hat]=DWORD(what==0?0:what==1?18000:what==2?27000:9000);
        else c.state.rgbButtons[keys[what]]=128;
    }
};
/** Sets up random controllers step by step, then presses the same again and asks the game what it sees. */
void steps(){
    using Result=mapper::Listener::Result;
    int asked=0;
    for(int round=0;round<4000;++round){
        std::vector<mapper::Controller> all(size_t(1+any(3)));
        const size_t mine=size_t(any(int(all.size())));
        Hands h{};
        h.kind=round%5;
        h.axisX=any(8);
        do h.axisY=any(8);while(h.axisY==h.axisX);
        h.hat=any(4);
        for(int i=0;i<5;++i)do h.keys[i]=any(128);while(std::count(h.keys,h.keys+i,h.keys[i]));
        h.rightIsPositive=any(4)>0;h.upIsPositive=any(4)==0;h.drift=any(300)-150;
        for(auto& c:all){c.axes.fill(true);h.move(c,-1);c.name=L"Pad "+std::to_wstring(&c-all.data());c.id=c.name;}
        h.move(all[mine],any(6)-1);                                        // something may be held when it begins
        mapper::Booster old;
        old.keys={1+any(8),any(9),any(9),any(5),200+any(800),any(2)>0,any(2)>0,{3,4,5,6,7},{17,31,30,32,57}};
        mapper::Listener l;
        l.begin(size_t(any(2)),mapper::Want::button,old,all,true,any(2)>0);
        l.feed(all);
        h.move(all[mine],-1);
        l.feed(all);
        int turns=0;
        for(;l.active()&&turns<8;++turns){
            using mapper::Want;
            const int what=l.want()==Want::button?4:l.want()==Want::across?3:l.want()==Want::upright?0:l.want()==Want::left?2:1;
            if(all.size()>1&&turns){                                       // another controller does not count
                auto& other=all[(mine+1)%all.size()];
                h.move(other,4);
                const auto r=l.feed(all);
                check(r==Result::elsewhere,"another controller was taken");
                h.move(other,-1);
                l.feed(all);
            }
            h.move(all[mine],what);
            const auto r=l.feed(all);
            check(r==Result::next||r==Result::done,"a control was not taken");
            check(l.feed(all)==Result::waiting,"a control was taken twice");
            h.move(all[mine],-1);
            l.feed(all);
            ++asked;
        }
        check(!l.active(),"the steps do not end");
        const auto& b=l.result();
        check(b.keys.device==int(mine)+1&&b.id==all[mine].id,"the wrong controller");
        check(b.keys.threshold==old.keys.threshold,"the way of the stick was changed");
        check(b.keys.keyboard==old.keys.keyboard,"a controller changed the keys");
        check(l.key(20)==Result::waiting,"a key was taken after the end");
        for(int what=-1;what<5;++what){
            h.move(all[mine],what);
            const unsigned bits=devices::Devices::held(b.keys,all[mine].axes,all[mine].state);
            check(bits==(what<0?0u:1u<<what),"the game sees something else than was meant");
            if(bits!=(what<0?0u:1u<<what)&&faults<10)printf("  kind %d, control %d: %u\n",h.kind,what,bits);
        }
    }
    printf("4000 controllers set up in %d steps\n",asked);
}
/** Keys: chosen step by step and one at a time, then pressed, and what the game's class makes of them. */
void keys(){
    using Result=mapper::Listener::Result;
    using mapper::Want;
    for(int round=0;round<4000;++round){
        std::vector<mapper::Controller> all(size_t(any(3)));
        std::array<unsigned,5> wish{};                                     // up, down, left, right, button
        for(auto& n:wish)do n=unsigned(any(256));while(!mapper::freeKey(n)||std::count(wish.begin(),wish.end(),n)>1);
        mapper::Booster old;
        old.keys={any(9),any(9),any(9),any(5),1+any(1000),false,false,{3,4,5,6,7},{17,31,30,32,57}};
        old.id=L"id";
        mapper::Listener l;
        l.begin(size_t(any(2)),Want::button,old,all,true,true);
        check(l.forEither()&&!l.forKey(),"it does not ask for either");
        check(l.key(1)==Result::reserved&&l.forEither(),"Escape was taken");
        for(int turn=0;l.active()&&turn<9;++turn){
            const auto w=l.want();
            const size_t at=w==Want::button?4:w==Want::up?0:w==Want::down?1:w==Want::left?2:3;
            const auto r=l.key(wish[at]);
            check(r==(at==1?Result::done:Result::next),"a key was not taken");
            if(l.active())check(l.key(wish[at])==Result::repeated&&l.key(59)==Result::reserved,"a key was taken twice");
            for(auto& c:all)c.state.rgbButtons[3]=128;
            check(l.feed(all)==Result::waiting,"a controller was taken among the keys");
        }
        auto b=l.result();
        check(!l.active()&&!b.keys.device&&b.id.empty()&&b.keys.keyboard==wish,"other keys than were pressed");
        for(int i=0;i<5;++i){                                              // one at a time
            const unsigned n=wish[size_t((i+1)%5)];
            constexpr Want wants[]{Want::up,Want::down,Want::left,Want::right,Want::button};
            l.begin(0,wants[i],b,all,false,true);
            check(l.forKey()&&l.key(n)==Result::done&&!l.active(),"one key was not taken");
            check(l.result().keys.keyboard[size_t(i)]==n,"the key went to another place");
            for(int k=0;k<5;++k)check(k==i||l.result().keys.keyboard[size_t(k)]==b.keys.keyboard[size_t(k)],"another key was changed");
        }
        std::array<BYTE,256> held{};
        unsigned expected=0;
        for(auto& k:held)k=any(2)?BYTE(any(128)):0;                        // only the highest bit counts
        held[0]=128;                                                       // and never the key 0, which stands for none
        b.keys.keyboard[size_t(any(5))]=any(2)?0:b.keys.keyboard[0];
        for(size_t i=0;i<5;++i)if(any(2))held[b.keys.keyboard[i]]|=128;
        for(size_t i=0;i<5;++i)if(b.keys.keyboard[i]&&held[b.keys.keyboard[i]]&128)expected|=1u<<i;
        check(devices::Devices::held(b.keys,held)==expected,"the game sees other keys");
        devices::Devices game;
        game.bindings={b.keys,old.keys};
        for(unsigned n=0;n<256;++n){
            bool bound=false;
            for(auto& k:game.bindings)for(unsigned m:k.keyboard)bound|=m==n&&n;
            check(game.uses(n)==bound,"uses() is wrong");
        }
    }
    for(unsigned n:{17u,31u,30u,32u,57u,24u,39u})check(devices::writes(n),"a letter does not write");
    for(unsigned n:{0u,200u,208u,203u,205u,157u,28u,42u,59u})check(!devices::writes(n),"a key without a letter writes");
    auto m=mapper::standard(1);
    check(mapper::conflict(m,{}).empty(),"the standard keys are used twice");
    m[1].keys.keyboard[2]=17;
    check(mapper::conflict(m,{}).find(L"twice")!=std::wstring::npos,"a key for both boosters was not noticed");
    printf("4000 sets of keys\n");
}
/** Names, and controllers that come back with another number. */
void rest(){
    for(auto* good:{L"Arcade stick",L"\x30b0\x30eb\x30fc\x30f4",L"a.b",L"COM",L"Player 1"})check(mapper::wrongName(good).empty(),"a good name");
    for(auto* bad:{L"",L"a/b",L"..",L"x.",L"con",L"COM1",L"a:b",L" a",L"tab\t",L"a;b",L"LPT9.x"})
        check(!mapper::wrongName(bad).empty(),"a bad name");
    std::vector<mapper::Controller> all(3);
    for(size_t i=0;i<3;++i){all[i].id=L"id"+std::to_wstring(i);all[i].type=i==2?L"stick":L"pad";}
    auto number=[&](const wchar_t* id,const wchar_t* type,int before){
        auto m=mapper::standard(1);
        m[1].keys.device=0;
        m[0].keys.device=before;m[0].id=id;m[0].type=type;
        const bool changed=mapper::resolve(m,all);
        check(changed==(m[0].keys.device!=before)&&m[1].keys.device==0,"resolve() tells the wrong thing");
        return m[0].keys.device;
    };
    check(number(L"id2",L"stick",1)==3,"the same controller");
    check(number(L"gone",L"stick",1)==3,"the only one of the model");
    check(number(L"gone",L"pad",3)==3,"two of the model, nobody knows which");
    check(number(L"gone",L"pad",2)==2,"one of the model is there already");
    check(number(L"gone",L"other",2)==2,"nothing like it");
    auto both=mapper::standard(2);                                         // two of a model, one is gone
    both[0].id=L"id0";both[1].id=L"gone";both[0].type=both[1].type=L"pad";
    all.erase(all.begin()+1,all.end());
    check(!mapper::resolve(both,all)&&both[1].keys.device==2,"a booster took the other one's controller");
    check(number(L"",L"",7)==7,"a file from before Controls.exe");
}
}
/**
 * Runs one part: `files SEED ROUNDS`, `steps`, or `game`, which prints what the game's class sees of the controllers.
 * Windows opens an INI file anew for each value, so `files` is slow and runs several times side by side.
 */
int main(int n,char** v){
    if(n>1&&std::string(v[1])=="game"){                                    // DirectInput may be the simulated one
        devices::Devices game;
        if(!game.start(GetDesktopWindow(),GetModuleHandleW(nullptr)))return 1;
        unsigned bits=0;
        for(int i=0;i<game.count;++i){
            auto& stick=game.sticks[size_t(i)];
            DIJOYSTATE2 state{};
            if(!devices::Devices::sample(stick.handle.Get(),sizeof(state),&state,true))continue;
            for(size_t side=0;side<2;++side)
                if(game.bindings[side].device==i+1)bits|=devices::Devices::held(game.bindings[side],stick.axes,state)<<(side*5);
        }
        printf("%u",bits);
        return 0;
    }
    if(n>3&&std::string(v[1])=="files"){dice.seed(unsigned(atoi(v[2])));files(atoi(v[3]));}
    else if(n>1&&std::string(v[1])=="steps"){steps();keys();rest();}
    else return 2;
    printf("%d faults\n",faults);
    return faults?1:0;
}
