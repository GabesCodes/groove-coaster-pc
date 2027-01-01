/**
 * @file
 * What Controls.exe knows about controls and profiles, without its window. An idea of our own, the original has nothing
 * like it.
 *
 * The game is not changed for it. It reads `controls.ini` as always, see `port/devices.hpp`, and this writes the same
 * names and numbers into that file. A profile is a file of the same form in the folder `control-profiles`. What the
 * game does not know, the profile's name and which controller is meant, it passes over.
 * `decomp/tests/test_mapper.py` compares reading and meaning with the game's.
 */
#pragma once
#include "devices.hpp"
#include "shortcuts.hpp"
#include <algorithm>
#include <array>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

/** Controls and profiles of Controls.exe. */
namespace mapper {
namespace fs=std::filesystem;
using devices::Binding;

/** A controller that is connected, in the order in which the game counts them. */
struct Controller {
    std::wstring name,             ///< Its name in Windows.
        id,                        ///< Windows' number for this one controller.
        type;                      ///< Windows' number for its model.
    int xinput=0;                  ///< Number among the Xbox controllers from 1, 0 for another one.
    std::array<bool,8> axes{};     ///< The axes it has, as in the game.
    DIJOYSTATE2 state{};           ///< What it reports now. The triggers of Xbox controllers are buttons 101 and 102.
};
/** The controls of one booster, and the controller they were made for. */
struct Booster {
    Binding keys{};                ///< What the game reads.
    std::wstring name,             ///< Controller::name. Empty if nobody noted it.
        id,                        ///< Controller::id. Empty if nobody noted it.
        type;                      ///< Controller::type. Empty if nobody noted it.
};
/** The controls of the left and the right booster, and the shortcuts of the PC edition. */
struct Mapping:std::array<Booster,2> {
    shortcuts::Set shortcuts=shortcuts::standard(); ///< What opens menus and the like, see `shortcuts.hpp`.
};

/**
 * The game's names and values of a booster's controls.
 * @param b  The controls.
 * @return All that the game reads.
 */
inline std::array<std::pair<const wchar_t*,int>,17> values(const Binding& b){
    return {{{L"Device",b.device},{L"X",b.axisX},{L"Y",b.axisY},{L"Button",int(b.buttons[4])},{L"POV",b.hat},
        {L"Threshold",b.threshold},{L"InvertX",b.flipX},{L"InvertY",b.flipY},{L"UpButton",int(b.buttons[0])},
        {L"DownButton",int(b.buttons[1])},{L"LeftButton",int(b.buttons[2])},{L"RightButton",int(b.buttons[3])},
        {L"UpKey",int(b.keyboard[0])},{L"DownKey",int(b.keyboard[1])},{L"LeftKey",int(b.keyboard[2])},
        {L"RightKey",int(b.keyboard[3])},{L"Key",int(b.keyboard[4])}}};
}
/**
 * Whether the game would do the same with two mappings.
 * @param a  One.
 * @param b  The other.
 * @return True if all values are equal. Names of controllers do not count.
 */
inline bool same(const Mapping& a,const Mapping& b){
    for(size_t side=0;side<2;++side){
        const auto one=values(a[side].keys),two=values(b[side].keys);
        for(size_t i=0;i<one.size();++i)if(one[i].second!=two[i].second)return false;
    }
    return a.shortcuts==b.shortcuts;
}
/**
 * What the game uses without `controls.ini`: a controller for each booster, or one for both.
 * @param count  Number of connected controllers.
 * @return The mapping.
 */
inline Mapping standard(int count){
    Mapping m;
    const auto& [left,right]=devices::standardKeys;
    m[0].keys={1,1,2,1,450,false,false,{0,0,0,0,1},left};
    if(count<2)m[1].keys={1,4,5,0,450,false,false,{0,0,0,0,2},right};
    else m[1].keys={2,1,2,1,450,false,false,{0,0,0,0,1},right};
    return m;
}
/**
 * Reads one text of an INI file.
 * @param file     The file.
 * @param section  The section.
 * @param key      The name.
 * @return The text, empty if it is not there.
 */
inline std::wstring text(const fs::path& file,const wchar_t* section,const wchar_t* key){
    wchar_t out[260]{};
    GetPrivateProfileStringW(section,key,L"",out,260,file.c_str());
    return out;
}
/**
 * Reads `controls.ini` or a profile as the game does.
 * @param file   The file. What it does not have is as in standard().
 * @param count  Number of connected controllers.
 * @return The mapping.
 */
inline Mapping read(const fs::path& file,int count){
    Mapping m=standard(count);
    for(int side=0;side<2;++side){
        auto& b=m[size_t(side)];
        auto& k=b.keys;
        const wchar_t* section=side?L"Right":L"Left";
        auto get=[&](const wchar_t* key,int value,int most){
            return std::clamp(int(GetPrivateProfileIntW(section,key,value,file.c_str())),0,most);
        };
        k.device=get(L"Device",k.device,8);
        k.axisX=get(L"X",k.axisX,8);
        k.axisY=get(L"Y",k.axisY,8);
        k.hat=get(L"POV",k.hat,4);
        k.threshold=std::max(1,get(L"Threshold",k.threshold,1000));
        k.flipX=get(L"InvertX",0,1)!=0;
        k.flipY=get(L"InvertY",0,1)!=0;
        constexpr const wchar_t* names[]{L"UpButton",L"DownButton",L"LeftButton",L"RightButton",L"Button"};
        for(size_t i=0;i<5;++i)k.buttons[i]=unsigned(get(names[i],int(k.buttons[i]),128));
        constexpr const wchar_t* keys[]{L"UpKey",L"DownKey",L"LeftKey",L"RightKey",L"Key"};
        for(size_t i=0;i<5;++i)k.keyboard[i]=unsigned(get(keys[i],int(k.keyboard[i]),255));
        b.name=text(file,section,L"DeviceName");
        b.id=text(file,section,L"DeviceId");
        b.type=text(file,section,L"DeviceType");
    }
    m.shortcuts=shortcuts::load(file.c_str());
    return m;
}
/**
 * Writes a mapping into `controls.ini` or a profile. Comments and everything else in the file stay.
 *
 * The change is made in a copy that then takes the file's place, so the file is never half written.
 * @param file     The file. It is made if it is not there.
 * @param mapping  The mapping.
 * @param profile  Name of the profile.
 * @return 0, or the error of Windows. The file is as before then.
 */
inline DWORD write(const fs::path& file,const Mapping& mapping,const std::wstring& profile){
    auto copy=file;
    copy+=L".new";
    const auto path=copy.c_str();
    SetFileAttributesW(path,FILE_ATTRIBUTE_NORMAL);
    auto failed=[&]{const DWORD e=GetLastError();DeleteFileW(path);return e?e:DWORD(ERROR_WRITE_FAULT);};
    if(GetFileAttributesW(file.c_str())!=INVALID_FILE_ATTRIBUTES){
        if(!CopyFileW(file.c_str(),path,FALSE))return failed();
        SetFileAttributesW(path,FILE_ATTRIBUTE_NORMAL);
    }else{                                 // UTF-16, or Windows would lose letters that the system's code page does not have
        const HANDLE h=CreateFileW(path,GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(h==INVALID_HANDLE_VALUE)return failed();
        constexpr wchar_t head[]=L"\xfeff; Controls for the two boosters. Controls.exe changes them.\r\n";
        DWORD done=0;
        const bool ok=WriteFile(h,head,sizeof(head)-sizeof(wchar_t),&done,nullptr)!=0;
        CloseHandle(h);
        if(!ok)return failed();
    }
    bool ok=WritePrivateProfileStringW(L"Profile",L"Name",profile.c_str(),path)!=0;
    for(size_t side=0;side<2;++side){
        const wchar_t* section=side?L"Right":L"Left";
        for(auto& [key,value]:values(mapping[side].keys))
            ok=ok&&WritePrivateProfileStringW(section,key,std::to_wstring(value).c_str(),path);
        ok=ok&&WritePrivateProfileStringW(section,L"DeviceName",mapping[side].name.c_str(),path)&&
            WritePrivateProfileStringW(section,L"DeviceId",mapping[side].id.c_str(),path)&&
            WritePrivateProfileStringW(section,L"DeviceType",mapping[side].type.c_str(),path);
    }
    for(int a=0;a<shortcuts::ACTIONS;++a)
        ok=ok&&WritePrivateProfileStringW(L"Shortcuts",shortcuts::kNames[a],shortcuts::write(mapping.shortcuts[size_t(a)]).c_str(),path);
    if(!ok)return failed();
    WritePrivateProfileStringW(nullptr,nullptr,nullptr,path);              // Windows keeps the file in memory otherwise
    if(!MoveFileExW(path,file.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))return failed();
    return 0;
}
/**
 * What a controller holds down for one booster. The same rules as in the game.
 * @param b  The booster's controls.
 * @param c  The controller.
 * @return Five bits: 1 up, 2 down, 4 left, 8 right, 16 button.
 */
inline unsigned held(const Binding& b,const Controller& c){
    const auto& s=c.state;
    const LONG raw[]{s.lX,s.lY,s.lZ,s.lRx,s.lRy,s.lRz,s.rglSlider[0],s.rglSlider[1]};
    auto value=[&](int axis,bool flip){
        const int v=axis&&c.axes[size_t(axis-1)]?std::clamp(int(raw[axis-1]),-1000,1000):0;
        return flip?-v:v;
    };
    unsigned bits=0;
    for(size_t i=0;i<5;++i)if(b.buttons[i]&&s.rgbButtons[b.buttons[i]-1]&128)bits|=1u<<i;
    const DWORD hat=b.hat?s.rgdwPOV[b.hat-1]:0xffffffffu;
    if(hat<36000){                                                         // the pad wins over the stick
        constexpr unsigned eighths[]{1,9,8,10,2,6,4,5};
        return bits|eighths[((hat+2250)/4500)%8];
    }
    const int x=value(b.axisX,b.flipX),y=value(b.axisY,b.flipY);
    return bits|(y<=-b.threshold?1u:0)|(y>=b.threshold?2u:0)|(x<=-b.threshold?4u:0)|(x>=b.threshold?8u:0);
}
/**
 * Finds the controllers of a mapping again. The game knows them only by their number, which changes with what is
 * connected.
 *
 * Without the very controller, one of the same model takes its place if there is only one that the other booster does
 * not have. Else the number stays.
 * @param[in,out] m  The mapping.
 * @param all        The connected controllers.
 * @return Whether a number has changed.
 */
inline bool resolve(Mapping& m,const std::vector<Controller>& all){
    bool changed=false;
    for(size_t side=0;side<2;++side){
        auto& b=m[side];
        const auto& other=m[1-side];
        if(!b.keys.device||b.id.empty())continue;
        int byId=0,byType=0,models=0;
        for(size_t i=0;i<all.size();++i){
            if(all[i].id==b.id)byId=int(i)+1;
            const bool taken=other.keys.device&&other.id==all[i].id&&other.id!=b.id;
            if(!b.type.empty()&&all[i].type==b.type&&!taken){++models;byType=int(i)+1;if(byType==b.keys.device)models=-99;}
        }
        const int number=byId?byId:models==1?byType:b.keys.device;
        changed|=number!=b.keys.device;
        b.keys.device=number;
    }
    return changed;
}
/**
 * A button's name for the player.
 * @param n     Its number from 1, 0 for none.
 * @param xbox  Whether the controller is an Xbox one, whose buttons have names.
 * @return The name.
 */
inline std::wstring buttonName(unsigned n,bool xbox){
    if(!n)return L"None";
    if(xbox&&n==devices::leftTrigger)return L"Left trigger";
    if(xbox&&n==devices::rightTrigger)return L"Right trigger";
    constexpr const wchar_t* names[]{L"A",L"B",L"X",L"Y",L"LB",L"RB",L"Back",L"Start",L"left stick",L"right stick"};
    return L"Button "+std::to_wstring(n)+(xbox&&n<=10?std::wstring(L" (")+names[n-1]+L")":L"");
}
/**
 * A key's name for the player, as Windows calls it for the keyboard in use.
 * @param code  Its code, 0 for none.
 * @return The name.
 */
inline std::wstring keyName(unsigned code){
    if(!code)return L"None";
    wchar_t out[64]{};
    // The arrows of Windows are words that differ in every language.
    constexpr wchar_t arrows[]{0x2191,0x2193,0x2190,0x2192};
    for(size_t i=0;i<4;++i)if(devices::standardKeys[1][i]==code)return std::wstring(1,arrows[i]);
    if(GetKeyNameTextW(LONG((code&127)<<16|(code&128)<<17),out,64)>0)return out;
    return L"Key "+std::to_wstring(code);
}
/**
 * The keys of a booster in a few words, such as `W A S D + Space`.
 * @param b  The booster's controls.
 * @return The names of the keys for up, left, down and right, and of the one for the button.
 */
inline std::wstring keyNames(const Binding& b){
    std::wstring out;
    for(size_t i:{0,2,1,3})if(b.keyboard[i])out+=(out.empty()?L"":L" ")+keyName(b.keyboard[i]);
    if(b.keyboard[4])out+=(out.empty()?L"":L" + ")+keyName(b.keyboard[4]);
    return out.empty()?L"None":out;
}
/**
 * Whether a key can belong to a booster.
 * @param code  Its code.
 * @return False for those that the game or Windows need: Escape, F1 to F7, F11, Alt, the Windows keys and the like.
 */
inline bool freeKey(unsigned code){
    if(!code||code>255||code==1||(code>=59&&code<=65)||code==87)return false;
    for(unsigned n:{56,69,183,184,197,219,220,221})if(n==code)return false; // Alt, Num Lock, Print, Pause, Windows, menu
    return true;
}
/**
 * An axis' name for the player.
 * @param n     Its number from 1, 0 for none.
 * @param flip  Whether it is reversed.
 * @return The name.
 */
inline std::wstring axisName(int n,bool flip){
    constexpr const wchar_t* names[]{L"None",L"Axis X",L"Axis Y",L"Axis Z",L"Axis X rotation",L"Axis Y rotation",
        L"Axis Z rotation",L"Slider 1",L"Slider 2"};
    return std::wstring(names[n])+(n&&flip?L", reversed":L"");
}
/**
 * A control of a shortcut for the player.
 * @param p    The control.
 * @param m    The mapping, for the names of an Xbox controller's buttons.
 * @param all  The connected controllers.
 * @return Its name.
 */
inline std::wstring partName(const shortcuts::Part& p,const Mapping& m,const std::vector<Controller>& all){
    using shortcuts::Part;
    constexpr const wchar_t* ways[]{L"\x2191",L"\x2193",L"\x2190",L"\x2192"}; // arrows up, down, left, right
    const int device=m[size_t(p.side)].keys.device;
    const bool xbox=device&&size_t(device)<=all.size()&&all[size_t(device)-1].xinput;
    const std::wstring side=p.side?L"Right ":L"Left ";
    if(p.kind==Part::booster)return p.number==shortcuts::kHit?side+L"hit button":side+L"stick "+ways[p.number];
    if(p.kind==Part::button)return buttonName(unsigned(p.number),xbox);
    if(p.kind==Part::pad)return std::wstring(L"D-pad ")+ways[p.number%4];
    return L"Key "+keyName(unsigned(p.number));
}
/**
 * A shortcut for the player.
 * @param c    Its controls.
 * @param m    The mapping.
 * @param all  The connected controllers.
 * @return The names of its controls with `+` between them, `None` when it is empty.
 */
inline std::wstring chordName(const shortcuts::Combo& c,const Mapping& m,const std::vector<Controller>& all){
    std::wstring out;
    for(auto& p:c)out+=(out.empty()?L"":L"  +  ")+partName(p,m,all);
    return out.empty()?L"None":out;
}
inline constexpr const wchar_t* kActionNames[shortcuts::ACTIONS]={L"Menu, pause and back",L"Mark a favorite",L"Stop Free Play, or back",L"Find a song",L"Link Play",L"Options",
    L"Records",L"Missions",L"Courses",L"Restart the song"}; ///< What the shortcuts are called in the window.
inline constexpr const wchar_t* kActionKeys[shortcuts::ACTIONS]={L"Esc",L"",L"",L"F3",L"F7",L"F1",L"F2",L"F4",L"F6",L"F5"}; ///< The keys that always do the same.
/**
 * Everything that is held now, as controls of a shortcut.
 * @param m     The mapping.
 * @param all   The connected controllers.
 * @param keys  The keys that are held, by their codes.
 * @return The controls. What is bound to a booster is given as that booster's.
 */
inline shortcuts::Combo heldParts(const Mapping& m,const std::vector<Controller>& all,const std::array<bool,256>& keys){
    using shortcuts::Part;
    shortcuts::Combo out;
    for(int side=0;side<2;++side){
        const auto& k=m[size_t(side)].keys;
        const bool there=k.device&&size_t(k.device)<=all.size();
        unsigned bits=there?held(k,all[size_t(k.device)-1]):0;
        for(size_t i=0;i<5;++i)if(k.keyboard[i]&&keys[k.keyboard[i]])bits|=1u<<i;
        for(int i=0;i<5;++i)if(bits>>i&1)out.push_back({Part::booster,side,i});
        if(!there||(side&&m[0].keys.device==k.device))continue;            // both on one controller: its other buttons once
        const auto& s=all[size_t(k.device)-1].state;
        const auto bound=[&](int n){
            for(auto& b:m)if(b.keys.device==k.device&&std::find(b.keys.buttons.begin(),b.keys.buttons.end(),unsigned(n))!=b.keys.buttons.end())return true;
            return false;
        };
        for(int n=1;n<=128;++n)if(s.rgbButtons[n-1]&128&&!bound(n))out.push_back({Part::button,side,n});
        for(int pad=0;pad<4;++pad){
            bool mine=false;
            for(auto& b:m)mine|=b.keys.device==k.device&&b.keys.hat==pad+1;
            if(!mine)for(int way=0;way<4;++way)if(shortcuts::padHolds(s.rgdwPOV[pad],way))out.push_back({Part::pad,side,pad*4+way});
        }
    }
    for(int n=1;n<256;++n)if(keys[size_t(n)]&&freeKey(unsigned(n))&&
        std::none_of(m.begin(),m.end(),[&](const Booster& b){return std::find(b.keys.keyboard.begin(),b.keys.keyboard.end(),unsigned(n))!=b.keys.keyboard.end();}))
        out.push_back({Part::key,0,n});
    std::sort(out.begin(),out.end());
    return out;
}
/**
 * Takes a shortcut from the player: everything that he holds at the same time, until he lets go of all of it.
 *
 * What is held at the beginning only counts after it was let go.
 */
class ChordListener {
    bool running=false;            ///< Somebody is asked.
    int action=0;                  ///< For which shortcuts::Action.
    shortcuts::Combo rest,         ///< Held since before.
        taken;                     ///< Held together so far.
public:
    /** What came of a call of feed(). */
    enum class Result {
        waiting,                   ///< Nothing new.
        more,                      ///< Another control is held, see soFar().
        needed,                    ///< The game needs that by itself, see shortcuts::NEEDED. It asks again.
        faster,                    ///< See shortcuts::FASTER. It asks again.
        many,                      ///< More than shortcuts::kMost. It asks again.
        done                       ///< See soFar().
    };
    /** Whether somebody is asked now. */
    bool active()const{return running;}
    /** The action that it is for. */
    int what()const{return action;}
    /** What is taken so far. */
    const shortcuts::Combo& soFar()const{return taken;}
    /** Ends without a result. */
    void stop(){running=false;}
    /** Begins to ask. @param a The action. @param now What heldParts() says. */
    void begin(int a,shortcuts::Combo now){running=true;action=a;rest=std::move(now);taken.clear();}
    /**
     * Looks at what is held. Called again and again while active().
     * @param now  What heldParts() says.
     * @return What happened.
     */
    Result feed(const shortcuts::Combo& now){
        if(!running)return Result::waiting;
        std::erase_if(rest,[&](auto& p){return std::find(now.begin(),now.end(),p)==now.end();});
        bool any=false,fresh=false;
        for(auto& p:now){
            if(std::find(rest.begin(),rest.end(),p)!=rest.end())continue;
            any=true;
            if(std::find(taken.begin(),taken.end(),p)==taken.end()){taken.push_back(p);fresh=true;}
        }
        if(fresh){std::sort(taken.begin(),taken.end());return Result::more;}
        if(any||taken.empty())return Result::waiting;
        const auto wrong=taken.size()>shortcuts::kMost?Result::many:shortcuts::check(taken)==shortcuts::NEEDED?Result::needed:
            shortcuts::check(taken)==shortcuts::FASTER?Result::faster:Result::done;
        if(wrong==Result::done)running=false;
        else taken.clear();
        return wrong;
    }
};
/**
 * What the player should know about the shortcuts of a mapping.
 * @param m    The mapping.
 * @param all  The connected controllers.
 * @return A sentence about the first thing, empty if there is nothing.
 */
inline std::wstring shortcutConflict(const Mapping& m,const std::vector<Controller>& all){
    using namespace shortcuts;
    for(int a=0;a<ACTIONS;++a)for(int b=a+1;b<ACTIONS;++b)if(!m.shortcuts[size_t(a)].empty()&&m.shortcuts[size_t(a)]==m.shortcuts[size_t(b)])
        return std::wstring(L"The same shortcut is used twice: ")+kActionNames[a]+L", "+kActionNames[b]+L".";
    for(int a=0;a<ACTIONS;++a)for(auto& p:m.shortcuts[size_t(a)]){
        const auto n=unsigned(p.number);
        bool twice=false;
        for(auto& b:m){
            const auto& k=b.keys;
            twice|=p.kind==Part::button&&k.device&&k.device==m[size_t(p.side)].keys.device&&std::find(k.buttons.begin(),k.buttons.end(),n)!=k.buttons.end();
            twice|=p.kind==Part::key&&std::find(k.keyboard.begin(),k.keyboard.end(),n)!=k.keyboard.end();
        }
        if(twice)return partName(p,m,all)+L" belongs to a booster and to \""+kActionNames[a]+L"\". Press that shortcut again to set it.";
    }
    const auto& again=m.shortcuts[RESTART];
    if(!again.empty()&&onlyBoosters(again))return L"\"Restart the song\" needs another button: in a song the boosters only play.";
    return {};
}
/**
 * Finds a control that does two things.
 * @param m    The mapping.
 * @param all  The connected controllers.
 * @return A sentence about the first one, empty if there is none.
 */
inline std::wstring conflict(const Mapping& m,const std::vector<Controller>& all){
    const auto &l=m[0].keys,&r=m[1].keys;
    const bool shared=l.device&&l.device==r.device;
    for(size_t side=0;side<2;++side)for(size_t i=0;i<5;++i){
        const auto& b=m[side].keys;
        const unsigned n=b.buttons[i];
        if(!b.device||!n)continue;
        const bool twice=std::count(b.buttons.begin(),b.buttons.end(),n)>1||
            (shared&&std::count(m[1-side].keys.buttons.begin(),m[1-side].keys.buttons.end(),n));
        if(twice){
            const bool xbox=size_t(b.device)<=all.size()&&all[size_t(b.device)-1].xinput;
            return buttonName(n,xbox)+L" is used twice.";
        }
    }
    std::vector<unsigned> keys;
    for(auto& b:m)for(unsigned n:b.keys.keyboard)if(n){
        if(std::find(keys.begin(),keys.end(),n)!=keys.end())return L"The key \""+keyName(n)+L"\" is used twice.";
        keys.push_back(n);
    }
    if(!shared)return {};
    if(l.hat&&l.hat==r.hat)return L"Both boosters use the same direction pad.";
    for(int a:{l.axisX,l.axisY})if(a&&(a==r.axisX||a==r.axisY))return L"Both boosters use the same stick.";
    return {};
}

/** The files of the profiles. */
class Profiles {
    fs::path folder;               ///< Where they are.
public:
    /**
     * Makes nothing on the disk yet.
     * @param where  The folder of the profiles.
     */
    explicit Profiles(fs::path where):folder(std::move(where)){}
    /**
     * The file of a profile.
     * @param name  The profile's name.
     * @return Its path. The file may not exist.
     */
    fs::path file(const std::wstring& name)const{return folder/(name+L".ini");}
    /**
     * Whether a profile is saved.
     * @param name  The profile's name.
     * @return True if there is a file.
     */
    bool has(const std::wstring& name)const{std::error_code e;return !name.empty()&&fs::is_regular_file(file(name),e);}
    /** The names of all saved profiles, sorted. */
    std::vector<std::wstring> names()const{
        std::vector<std::wstring> out;
        std::error_code e;
        for(fs::directory_iterator it(folder,e),end;!e&&it!=end;it.increment(e))
            if(std::error_code bad;it->is_regular_file(bad)&&!_wcsicmp(it->path().extension().c_str(),L".ini"))
                out.push_back(it->path().stem().wstring());
        std::sort(out.begin(),out.end(),[](auto& a,auto& b){return _wcsicmp(a.c_str(),b.c_str())<0;});
        return out;
    }
    /**
     * Finds a name that no profile has.
     * @param name  The wish.
     * @return The same, with a number behind it if it is taken.
     */
    std::wstring unused(const std::wstring& name)const{
        auto out=name;
        for(int i=2;has(out);++i)out=name+L" "+std::to_wstring(i);
        return out;
    }
    /**
     * Finds a profile that does the same as a mapping.
     * @param m      The mapping.
     * @param count  Number of connected controllers.
     * @return The first one's name, empty if there is none.
     */
    std::wstring like(const Mapping& m,int count)const{
        for(auto& n:names())if(same(read(file(n),count),m))return n;
        return {};
    }
    /**
     * Saves a profile. Makes the folder if needed.
     * @param name  Its name.
     * @param m     Its mapping.
     * @return 0, or the error of Windows.
     */
    DWORD save(const std::wstring& name,const Mapping& m)const{
        std::error_code e;
        fs::create_directories(folder,e);
        return e?DWORD(e.value()):write(file(name),m,name);
    }
};
/**
 * Checks a name that the player typed, which becomes the name of a file.
 * @param name  The name, without spaces at its ends.
 * @return What is wrong with it, empty if nothing is.
 */
inline std::wstring wrongName(const std::wstring& name){
    if(name.empty())return L"Type a name.";
    if(name.size()>40)return L"At most 40 letters.";
    if(name.find_first_of(L"\\/:*?\"<>|;=[]")!=name.npos||std::any_of(name.begin(),name.end(),[](wchar_t c){return c<32;}))
        return L"Not allowed: \\ / : * ? \" < > | ; = [ ]";
    if(name.back()==L'.'||name.front()==L'.'||name.back()==L' '||name.front()==L' ')
        return L"No dot or space at the beginning or end.";
    const auto stem=name.substr(0,name.find(L'.'));
    for(auto* s:{L"CON",L"PRN",L"AUX",L"NUL"})if(!_wcsicmp(stem.c_str(),s))return L"Windows does not allow this name.";
    if(stem.size()==4&&(!_wcsnicmp(stem.c_str(),L"COM",3)||!_wcsnicmp(stem.c_str(),L"LPT",3))&&iswdigit(stem[3]))
        return L"Windows does not allow this name.";
    return {};
}

/** What the player is asked for. The order is that of the buttons in the window. */
enum class Want {
    button,                        ///< The booster's button.
    across,                        ///< The stick, to the right.
    upright,                       ///< The stick, up.
    pad,                           ///< A direction pad, in any direction.
    up,                            ///< A button for up.
    down,                          ///< A button for down.
    left,                          ///< A button for left.
    right                          ///< A button for right.
};
/** One control of a controller. */
struct Input {
    /** The kinds of controls. */
    enum Kind {
        nothing,                   ///< No control.
        key,                       ///< A button, or a trigger of an Xbox controller.
        axis,                      ///< An axis of a stick.
        hat                        ///< A direction pad.
    } kind=nothing;                ///< What it is.
    int number=0;                  ///< Which one, from 1.
    bool positive=false;           ///< An axis went to its positive end.
};
/**
 * Waits for the player to press a control and puts it into a booster's controls.
 *
 * Either for one control on the booster's controller, or step by step for all, on any controller. Where keys are taken
 * too, a booster without a controller is asked for a key, and step by step the first control decides: a key, then the
 * rest are keys, or a button, then the rest are on that controller.
 */
class Listener {
    bool running=false,            ///< Somebody is asked.
        guided=false,              ///< Step by step.
        keyed=false,               ///< Keys are asked for, not a controller.
        either=false,              ///< The first step takes a key too.
        releasing=false;           ///< The control of the last step must be released first.
    size_t booster=0;              ///< 0 for the left booster, 1 for the right one.
    Want wanted=Want::button;      ///< What is asked for.
    Booster draft,                 ///< The controls so far.
        before;                    ///< The controls at the beginning.
    Input last;                    ///< The control of the last step.
    std::vector<DIJOYSTATE2> rest; ///< What each controller reported at rest. Only changes from there count.
    /**
     * An axis in a state.
     * @param s  A controller's state.
     * @param i  The axis, from 0.
     * @return Its value, -1000 to 1000, for reading and writing.
     */
    static LONG& axis(DIJOYSTATE2& s,int i){
        LONG* const all[]{&s.lX,&s.lY,&s.lZ,&s.lRx,&s.lRy,&s.lRz,&s.rglSlider[0],&s.rglSlider[1]};
        return *all[i];
    }
    /**
     * Whether the present step takes a kind of control.
     * @param kind  The kind.
     * @return True if so.
     */
    bool takes(Input::Kind kind)const{
        switch(wanted){
        case Want::pad:return kind==Input::hat;
        case Want::across:return kind==Input::axis||guided;
        case Want::upright:return kind==Input::axis||(guided&&kind==Input::key);
        default:return kind==Input::key;
        }
    }
    /**
     * Finds a control that was pressed since the rest, and forgets what was released.
     * @param c              The controller.
     * @param[in,out] still  Its state at rest.
     * @return The control, Input::nothing if there is none that the step takes.
     */
    Input pressed(const Controller& c,DIJOYSTATE2& still)const{
        Input found;
        auto now=c.state;
        for(int i=0;i<4;++i){
            if(now.rgdwPOV[i]>=36000)still.rgdwPOV[i]=0xffffffffu;
            else if(still.rgdwPOV[i]>=36000&&takes(Input::hat)&&!found.kind)found={Input::hat,i+1,false};
        }
        for(int i=0;i<128;++i){
            if(!(now.rgbButtons[i]&128))still.rgbButtons[i]=0;
            else if(!(still.rgbButtons[i]&128)&&takes(Input::key)&&!found.kind)found={Input::key,i+1,false};
        }
        for(int i=0;i<8;++i){
            if(!c.axes[size_t(i)]||(c.xinput&&i==2))continue;              // axis 3 of an Xbox controller is its triggers
            const LONG v=axis(now,i);
            LONG& s=axis(still,i);
            if(std::abs(v)<std::abs(s))s=v;
            const bool taken=guided&&wanted==Want::upright&&i+1==draft.keys.axisX;
            if(takes(Input::axis)&&!found.kind&&!taken&&std::abs(v)>=600&&std::abs(v-s)>=500)
                found={Input::axis,i+1,v>0};
        }
        return found;
    }
    /**
     * Whether a control is still pressed.
     * @param c  The controller.
     * @return True until it is released. A stick counts as released below 35 percent.
     */
    bool down(const Controller& c)const{
        auto now=c.state;
        if(last.kind==Input::hat)return now.rgdwPOV[last.number-1]<36000;
        if(last.kind==Input::key)return (now.rgbButtons[last.number-1]&128)!=0;
        return last.kind==Input::axis&&std::abs(axis(now,last.number-1))>=350;
    }
    /**
     * Puts a control into #draft.
     * @param in  The control. It fits what is asked for.
     */
    void take(const Input& in){
        auto& k=draft.keys;
        const auto n=unsigned(in.number);
        if(in.kind==Input::hat){k.hat=in.number;return;}
        if(in.kind==Input::axis){
            if(wanted==Want::across){k.axisX=in.number;k.flipX=!in.positive;}      // asked for right, which is positive
            else{k.axisY=in.number;k.flipY=in.positive;}                           // asked for up, which is negative
            return;
        }
        switch(wanted){
        case Want::button:k.buttons[4]=n;break;
        case Want::up:case Want::upright:k.buttons[0]=n;break;
        case Want::down:k.buttons[1]=n;break;
        case Want::left:k.buttons[2]=n;break;
        default:k.buttons[3]=n;break;
        }
    }
    /**
     * Goes to the next step after a control was taken.
     * @return False if that was the last one.
     */
    bool advance(){
        const auto& b=draft.keys.buttons;
        if(!guided)return false;
        switch(wanted){
        case Want::button:wanted=Want::across;return true;
        case Want::across:wanted=Want::upright;return last.kind!=Input::hat;       // a pad has all four directions
        case Want::upright:
            if(b[3]){wanted=Want::left;return true;}
            [[fallthrough]];
        case Want::left:
            if(b[0]){wanted=Want::down;return true;}
            [[fallthrough]];
        default:return false;
        }
    }
public:
    /** What came of a call of feed(). */
    enum class Result {
        waiting,                   ///< Nothing new.
        elsewhere,                 ///< A control of another controller was pressed. It does not count.
        reserved,                  ///< That key belongs to the game or to Windows, see freeKey().
        repeated,                  ///< That key was taken in a step before.
        next,                      ///< Something was taken, and another step follows.
        done                       ///< All is there, see result().
    };
    /** Whether somebody is asked now. */
    bool active()const{return running;}
    /** The booster that is asked for: 0 left, 1 right. */
    size_t side()const{return booster;}
    /** What is asked for. */
    Want want()const{return wanted;}
    /** Whether it goes step by step. */
    bool steps()const{return guided;}
    /** Whether a key is asked for. */
    bool forKey()const{return keyed;}
    /** Whether a key or a controller will do. */
    bool forEither()const{return either;}
    /** Whether the player must let go first. */
    bool letGo()const{return releasing;}
    /** The controls with what was taken. */
    const Booster& result()const{return draft;}
    /** Ends without a result. */
    void stop(){running=false;}
    /**
     * Begins to ask.
     * @param side   The booster: 0 left, 1 right.
     * @param what   What to ask for. Step by step begins with Want::button.
     * @param now    The booster's controls.
     * @param all    The connected controllers.
     * @param steps  Ask for everything. The old controls are forgotten, except how far a stick must be moved, and the
     *               keys if it becomes a controller.
     * @param keys   Take keys of the keyboard too, see key().
     */
    void begin(size_t side,Want what,const Booster& now,const std::vector<Controller>& all,bool steps,bool keys=false){
        running=true;guided=steps;releasing=false;
        keyed=keys&&!steps&&!now.keys.device;either=keys&&steps;
        booster=side;wanted=steps?Want::button:what;
        draft=before=now;last={};
        if(steps){
            draft={};
            draft.keys.threshold=now.keys.threshold;
            draft.keys.keyboard=now.keys.keyboard;
        }
        rest.clear();
        for(auto& c:all)rest.push_back(c.state);
    }
    /**
     * Looks at the controllers. Called again and again while active().
     * @param all  The connected controllers, the same as in begin().
     * @return What happened.
     */
    Result feed(const std::vector<Controller>& all){
        if(!running||keyed||all.size()!=rest.size())return Result::waiting;
        const size_t mine=size_t(draft.keys.device);                       // from 1, 0 while any will do
        if(releasing){
            if(mine&&mine<=all.size()&&down(all[mine-1]))return Result::waiting;
            releasing=false;
            for(size_t i=0;i<all.size();++i)rest[i]=all[i].state;
            return Result::next;
        }
        bool other=false;
        for(size_t i=0;i<all.size();++i){
            const Input in=pressed(all[i],rest[i]);
            if(!in.kind)continue;
            if(mine&&mine!=i+1){other=true;continue;}
            if(!mine){
                draft.keys.device=int(i)+1;
                draft.name=all[i].name;draft.id=all[i].id;draft.type=all[i].type;
            }
            take(in);
            last=in;
            either=false;
            running=releasing=advance();
            return running?Result::next:Result::done;
        }
        if(other)return Result::elsewhere;
        return Result::waiting;
    }
    /**
     * Takes a key of the keyboard. Called when one goes down, not when it repeats.
     * @param code  Its code.
     * @return What happened. Result::waiting if no key is asked for.
     */
    Result key(unsigned code){
        if(!running||!(keyed||either))return Result::waiting;
        if(!freeKey(code))return Result::reserved;
        if(either){                                                        // the keyboard was chosen
            either=false;keyed=true;
            draft=before;
            draft.keys.device=0;draft.keys.keyboard={};
            draft.name.clear();draft.id.clear();draft.type.clear();
        }
        auto& k=draft.keys.keyboard;
        if(guided&&std::find(k.begin(),k.end(),code)!=k.end())return Result::repeated;
        switch(wanted){
        case Want::button:k[4]=code;wanted=Want::right;break;
        case Want::right:k[3]=code;wanted=Want::up;break;
        case Want::up:k[0]=code;wanted=Want::left;break;
        case Want::left:k[2]=code;wanted=Want::down;break;
        default:k[1]=code;running=false;
        }
        running=running&&guided;
        return running?Result::next:Result::done;
    }
};
}
