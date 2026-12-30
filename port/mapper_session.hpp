/** @file
 * Controller discovery, guided binding and profile operations shared by both native windows. */
#pragma once
#include "mapper.hpp"
#include <memory>
namespace {
using mapper::Want;
using Microsoft::WRL::ComPtr;
namespace fs=std::filesystem;
constexpr wchar_t title[]=L"Groove Coaster Controls"; ///< Title of mapper dialogs.
// Display callbacks provided by each host.
/** Refresh the input indicator.
 * @param side Booster number, starting at zero.
 */
void redrawStick(size_t side);
/** Show the current capture prompt. */
void showStatus();
/** Refresh the comparison with the active file. */
void compare();
/** Show all bindings. */
void showMapping();
/** Show currently connected controllers. */
void showControllers();
/** Refresh the profile and its bindings. */
void showAll();
/** The connected controllers, as the game finds them. */
class Controllers {
    /** Type of `XInputGetState`. */
    using GetTriggers=DWORD(WINAPI*)(DWORD,XINPUT_STATE*);
    GetTriggers getTriggers=nullptr; ///< That function, NULL if Windows has no XInput.
    ComPtr<IDirectInput8W> api;    ///< DirectInput.
    HWND window{};                 ///< The program's window.
    std::vector<ComPtr<IDirectInputDevice8W>> handles; ///< The devices of #all.
    /** What foundAxis() works on. */
    struct Opening {
        IDirectInputDevice8W* device; ///< The device.
        mapper::Controller* to;    ///< Gets its axes.
    };
    /**
     * Called by DirectInput for each axis of a controller. Sets its range to -1000 to 1000.
     * @param axis     The axis.
     * @param context  The Opening.
     * @return Always `DIENUM_CONTINUE`.
     */
    static BOOL CALLBACK foundAxis(const DIDEVICEOBJECTINSTANCEW* axis,VOID* context){
        auto& now=*static_cast<Opening*>(context);
        DIPROPRANGE range{};
        range.diph={sizeof(range),sizeof(DIPROPHEADER),axis->dwType,DIPH_BYID};
        range.lMin=-1000;range.lMax=1000;
        if(SUCCEEDED(now.device->SetProperty(DIPROP_RANGE,&range.diph))&&axis->dwOfs<32&&axis->dwOfs%4==0)
            now.to->axes[axis->dwOfs/4]=true;
        return DIENUM_CONTINUE;
    }
    /**
     * Called by DirectInput for each controller. Opens it and adds it to #all, if the game would.
     * @param info     The controller.
     * @param context  This object.
     * @return `DIENUM_STOP` once there are eight, the most that the game takes, else `DIENUM_CONTINUE`.
     */
    static BOOL CALLBACK found(const DIDEVICEINSTANCEW* info,VOID* context){
        auto& self=*static_cast<Controllers*>(context);
        ComPtr<IDirectInputDevice8W> device;
        // In the background too: the window shows what is pressed, and must not miss it while a list is open.
        if(FAILED(self.api->CreateDevice(info->guidInstance,&device,nullptr))||
           FAILED(device->SetDataFormat(&c_dfDIJoystick2))||
           FAILED(device->SetCooperativeLevel(self.window,DISCL_BACKGROUND|DISCL_NONEXCLUSIVE)))return DIENUM_CONTINUE;
        mapper::Controller c;
        c.name=info->tszInstanceName;
        c.id=guid(info->guidInstance);
        c.type=guid(info->guidProduct);
        DIPROPGUIDANDPATH where{};
        where.diph={sizeof(where),sizeof(where.diph),0,DIPH_DEVICE};
        if(SUCCEEDED(device->GetProperty(DIPROP_GUIDANDPATH,&where.diph))){
            std::wstring path=where.wszPath;
            for(auto& letter:path)letter=wchar_t(towupper(letter));
            if(path.find(L"&IG_")!=path.npos){                         // so Windows marks the Xbox controllers
                c.xinput=1;
                for(auto& other:self.all)c.xinput+=other.xinput>0;
            }
        }
        Opening now{device.Get(),&c};
        device->EnumObjects(foundAxis,&now,DIDFT_AXIS);
        self.handles.push_back(device);
        self.all.push_back(std::move(c));
        return self.all.size()==8?DIENUM_STOP:DIENUM_CONTINUE;
    }
    /**
     * Writes a GUID as text.
     * @param g  The GUID.
     * @return It in braces.
     */
    static std::wstring guid(const GUID& g){
        wchar_t out[40]{};
        (void)StringFromGUID2(g,out,40);
        return out;
    }
public:
    std::vector<mapper::Controller> all; ///< The controllers in the game's order.
    /**
     * Looks for controllers. Can be called again.
     * @param hwnd  The program's window.
     * @return False if there is no DirectInput.
     */
    bool open(HWND hwnd){
        window=hwnd;
        if(!getTriggers)for(auto* name:{L"xinput1_4.dll",L"xinput9_1_0.dll"})
            if(const HMODULE dll=LoadLibraryExW(name,nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32)){
                getTriggers=reinterpret_cast<GetTriggers>(reinterpret_cast<void*>(GetProcAddress(dll,"XInputGetState")));
                if(getTriggers)break;
            }
        for(auto& h:handles)h->Unacquire();
        handles.clear();all.clear();
        if(!api&&FAILED(DirectInput8Create(GetModuleHandleW(nullptr),DIRECTINPUT_VERSION,IID_IDirectInput8W,
              reinterpret_cast<void**>(api.GetAddressOf()),nullptr)))return false;
        api->EnumDevices(DI8DEVCLASS_GAMECTRL,found,this,DIEDFL_ATTACHEDONLY);
        read();
        return true;
    }
    /** Reads all controllers. One that does not answer has nothing pressed. */
    void read(){
        for(size_t i=0;i<all.size();++i){
            auto& state=all[i].state;
            auto* device=handles[i].Get();
            state={};
            device->Poll();
            if(FAILED(device->GetDeviceState(sizeof(state),&state))){
                state={};
                if(FAILED(device->Acquire())||FAILED(device->Poll())||FAILED(device->GetDeviceState(sizeof(state),&state))){
                    state={};
                    for(auto& hat:state.rgdwPOV)hat=0xffffffffu;
                }
            }
            int number=all[i].xinput;
            if(getTriggers&&number)for(DWORD user=0;user<XUSER_MAX_COUNT;++user){
                XINPUT_STATE now{};
                if(getTriggers(user,&now)!=ERROR_SUCCESS||--number)continue;
                auto on=[](BYTE v){return BYTE(v>XINPUT_GAMEPAD_TRIGGER_THRESHOLD?128:0);};
                state.rgbButtons[devices::leftTrigger-1]=on(now.Gamepad.bLeftTrigger);
                state.rgbButtons[devices::rightTrigger-1]=on(now.Gamepad.bRightTrigger);
                break;
            }
        }
    }
};

HWND window;                       ///< The window.
fs::path folder;                   ///< Folder of the program, which is the game's.
std::unique_ptr<mapper::Profiles> profiles; ///< The saved profiles.
Controllers pads;                  ///< The controllers.
mapper::Mapping mapping;           ///< What the window shows.
std::wstring profile;              ///< Name of the profile that it shows.
mapper::Listener listener;         ///< Asks the player for a control.
mapper::ChordListener chord;       ///< Asks him for a shortcut.
bool touched=false,                ///< The player has changed something and not saved it.
    saved=false,                   ///< Profile and `controls.ini` are as the window shows.
    foreign=false,                 ///< The step before was pressed on another controller.
    lastStep=false,                ///< #chord asks for the menu at the end of the guided setup.
    takesKeys=false;               ///< The program lets the player choose keys too, and calls pressKey().
std::wstring refused;              ///< Why the last key was not taken. Empty if it was.
std::wstring message;              ///< What to tell the player until the next change. Empty for nothing.
std::array<bool,256> keysDown{};   ///< The keys that are held, by their codes. Only while #takesKeys.
std::array<unsigned,2> lit{};      ///< What each booster holds, as in mapper::held().
std::array<POINT,2> stick{};       ///< Where each stick is, -1000 to 1000.

/** The file that the game reads. */
fs::path gameFile(){return folder/L"controls.ini";}
/** Number of connected controllers. */
int count(){return int(pads.all.size());}
/**
 * The connected controller of a booster.
 * @param side  0 left, 1 right.
 * @return The controller, NULL if there is none.
 */
const mapper::Controller* controller(size_t side){
    const int n=mapping[side].keys.device;
    return n&&n<=count()?&pads.all[size_t(n)-1]:nullptr;
}
/**
 * An error of Windows in words.
 * @param error  The error.
 * @return Its text.
 */
std::wstring reason(DWORD error){
    wchar_t out[300]{};
    FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM|FORMAT_MESSAGE_IGNORE_INSERTS,nullptr,error,0,out,300,nullptr);
    return out;
}
/**
 * Tells the player that something failed, and waits for OK.
 * @param s  The text.
 */
void complain(const std::wstring& s){MessageBoxW(window,s.c_str(),title,MB_OK|MB_ICONERROR);}

/** Whether the player is asked for something. */
bool asking(){return listener.active()||chord.active();}
/** Ends that without a result. */
void stopAsking(){listener.stop();chord.stop();}
/** What the player is asked to do now. */
std::wstring question(){
    if(chord.active()){
        std::wstring out=lastStep?L"Last step: press the button that opens the menu, such as the one in the middle. No button left? Just save.":
            std::wstring(L"\"")+mapper::kActionNames[chord.what()]+L"\": press a button, or hold several controls together. Then let go.";
        if(!chord.soFar().empty())out=L"Let go to keep it:  "+mapper::chordName(chord.soFar(),mapping,pads.all);
        return refused.empty()?out:out+L"\n"+refused;
    }
    if(listener.letGo())return L"Good. Now let go.";
    const std::wstring who=listener.side()?L"RIGHT booster: ":L"LEFT booster: ";
    const bool all=listener.steps(),key=listener.forKey();
    std::wstring what;
    switch(listener.want()){
    case Want::button:what=key?L"press the key to hit notes with.":listener.forEither()?
        L"press the button to hit notes with, on the controller or keyboard you want.":all?L"press the button to hit notes with, on the controller you want.":
        L"press the button to hit notes with.";break;
    case Want::across:what=all?L"push the stick to the RIGHT, or press the button for right.":
        L"push the stick to the RIGHT.";break;
    case Want::upright:what=all?L"push it UP, or press the button for up.":L"push the stick UP.";break;
    case Want::pad:what=L"press any direction on the direction pad.";break;
    case Want::up:what=key?L"press the key for UP.":L"press the button for UP.";break;
    case Want::down:what=key?L"press the key for DOWN.":L"press the button for DOWN.";break;
    case Want::left:what=key?L"press the key for LEFT.":L"press the button for LEFT.";break;
    case Want::right:what=key?L"press the key for RIGHT.":L"press the button for RIGHT.";break;
    }
    if(!refused.empty())what+=L"\n"+refused;
    if(foreign)what+=L"\nThat was another controller. This booster uses number "+
        std::to_wstring(listener.result().keys.device)+L". Choose the other one in the list above to change that.";
    return who+what;
}
/** Notes that the player changed the mapping, and shows it. */
void change(){touched=true;message.clear();showMapping();}
/**
 * Clears a key.
 * @param side  The booster: 0 left, 1 right.
 * @param at    Which one: 0 to 3 up, down, left, right, 4 the button.
 */
void clearKey(size_t side,size_t at){mapping[side].keys.keyboard[at]=0;change();}

/**
 * Asks the player for a shortcut.
 * @param action  The shortcuts::Action.
 * @param last    It is the end of the guided setup.
 */
void askShortcut(int action,bool last=false){
    listener.stop();
    refused.clear();
    message.clear();
    lastStep=last;
    chord.begin(action,mapper::heldParts(mapping,pads.all,keysDown));
    showStatus();
}
/** Sets a shortcut. @param action The shortcuts::Action. @param to Its controls, empty for none. */
void setShortcut(int action,shortcuts::Combo to){mapping.shortcuts[size_t(action)]=std::move(to);change();}
/** The controls of a booster are complete. After a guided setup a controller without a Start button is asked for one that opens the menu. */
void taken(){
    const bool steps=listener.steps();
    mapping[listener.side()]=listener.result();
    showControllers();
    change();
    const auto* c=controller(listener.side());
    if(takesKeys&&steps&&mapping.shortcuts[shortcuts::MENU].empty()&&!(c&&c->xinput))askShortcut(shortcuts::MENU,true);
}

/** Looks for the controllers of the mapping again and tells the player if one has another number now. */
void findAgain(){
    if(!mapper::resolve(mapping,pads.all))return;
    touched=true;
    message=L"The controllers have other numbers than before. The boosters follow them, save to tell the game.";
}
/**
 * Takes a mapping from a saved profile.
 * @param name  The profile.
 */
void load(const std::wstring& name){
    profile=name;
    mapping=mapper::read(profiles->file(name),count());
    message.clear();
    findAgain();
}
/** Reads what the game uses now, and finds or makes up the profile that it belongs to. Called once at the start. */
void begin(){
    std::error_code e;
    const bool exists=fs::exists(gameFile(),e);
    mapping=exists?mapper::read(gameFile(),count()):mapper::standard(count());
    profile=exists?mapper::text(gameFile(),L"Profile",L"Name"):L"";
    if(!profiles->has(profile))profile=profiles->like(mapping,count());
    if(profile.empty())profile=profiles->unused(L"My controls");
    findAgain();
}
/**
 * Saves the profile and `controls.ini`.
 * @return False if a file could not be written. The player was told so.
 */
bool save(){
    std::error_code e;
    DWORD error=0;
    // Somebody's own controls.ini from before this program is kept as a profile, once.
    if(fs::exists(gameFile(),e)&&mapper::text(gameFile(),L"Profile",L"Name").empty()){
        const auto old=mapper::read(gameFile(),count());
        if(!mapper::same(old,mapping)&&profiles->like(old,count()).empty())
            error=profiles->save(profiles->unused(L"Old controls"),old);
    }
    for(size_t side=0;side<2;++side)if(const auto* c=controller(side);c&&mapping[side].id.empty()){
        mapping[side].name=c->name;mapping[side].id=c->id;mapping[side].type=c->type;
    }
    if(!error)error=profiles->save(profile,mapping);
    const wchar_t* what=L"The profile";
    if(!error){error=mapper::write(gameFile(),mapping,profile);what=L"controls.ini";}
    message.clear();
    if(!error)touched=false;
    showAll();
    if(!error)return true;
    complain(std::wstring(what)+L" could not be saved in\n"+folder.wstring()+L"\n\n"+reason(error));
    return false;
}
/**
 * Asks whether to save changes before they get lost.
 * @return False if the player wants to go back, or saving failed.
 */
bool leave(){
    if(!touched)return true;
    const int answer=MessageBoxW(window,(L"Save the changes to \""+profile+L"\" and use it in the game?").c_str(),title,
                                 MB_YESNOCANCEL|MB_ICONQUESTION);
    if(answer==IDYES)return save();
    if(answer==IDNO)touched=false;
    return answer==IDNO;
}

/** What the question for a name works on. */
struct Naming {
    std::wstring name,             ///< The name in the field, then the answer.
        own;                       ///< The name that may stay although there is such a profile. Empty for none.
};
/**
 * The messages of the question for a name.
 * @param h  The dialog.
 * @param m  The message.
 * @param w  Its first value.
 * @param l  Its second value. The Naming at the beginning.
 * @return Whether the message was used.
 */
INT_PTR CALLBACK nameProc(HWND h,UINT m,WPARAM w,LPARAM l){
    constexpr int field=10,fault=11;
    if(m==WM_INITDIALOG){
        SetWindowLongPtrW(h,GWLP_USERDATA,l);
        SetDlgItemTextW(h,field,reinterpret_cast<Naming*>(l)->name.c_str());
        SendDlgItemMessageW(h,field,EM_SETSEL,0,-1);
        SetFocus(GetDlgItem(h,field));
        return FALSE;
    }
    if(m!=WM_COMMAND)return FALSE;
    if(LOWORD(w)==IDCANCEL){EndDialog(h,0);return TRUE;}
    if(LOWORD(w)!=IDOK)return FALSE;
    auto& naming=*reinterpret_cast<Naming*>(GetWindowLongPtrW(h,GWLP_USERDATA));
    wchar_t typed[200]{};
    GetDlgItemTextW(h,field,typed,200);
    std::wstring name=typed;
    while(!name.empty()&&name.back()==L' ')name.pop_back();
    name.erase(0,std::min(name.find_first_not_of(L' '),name.size()));
    auto wrong=mapper::wrongName(name);
    if(wrong.empty()&&profiles->has(name)&&_wcsicmp(name.c_str(),naming.own.c_str()))
        wrong=L"There is such a profile already.";
    if(!wrong.empty()){SetDlgItemTextW(h,fault,wrong.c_str());return TRUE;}
    naming.name=name;
    EndDialog(h,1);
    return TRUE;
}
/**
 * Asks for the name of a profile.
 * @param wish  The name to begin with.
 * @param own   A name that may stay although there is such a profile.
 * @return The name, empty if the player cancels.
 */
std::wstring askName(const std::wstring& wish,const std::wstring& own={}){
    Naming naming{wish,own};
    return DialogBoxParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(1),window,nameProc,LPARAM(&naming))==1?naming.name:L"";
}
/**
 * Makes a new profile. It is on the disk once it is saved.
 * @param copy  Begin with the present controls, else with the game's own.
 */
void makeProfile(bool copy){
    if(!copy&&!leave())return;
    const auto name=askName(profiles->unused(copy?profile+L" copy":std::wstring(L"New profile")));
    if(name.empty()){compare();return;}
    if(!copy)mapping=mapper::standard(count());
    profile=name;
    message.clear();
    touched=true;
    showAll();
}
/** Gives the profile another name, also in `controls.ini` if the game uses it. */
void renameProfile(){
    const auto name=askName(profile,profile);
    if(name.empty()||name==profile)return;
    const bool used=mapper::text(gameFile(),L"Profile",L"Name")==profile;
    if(profiles->has(profile)){
        // Its own controls, not the changes in the window, which are not saved yet.
        if(!MoveFileW(profiles->file(profile).c_str(),profiles->file(name).c_str())){
            complain(L"The profile could not be renamed.\n\n"+reason(GetLastError()));
            return;
        }
        mapper::write(profiles->file(name),mapper::read(profiles->file(name),count()),name);
        if(used)mapper::write(gameFile(),mapper::read(gameFile(),count()),name);
    }
    profile=name;
    message.clear();
    showAll();
}
/** Deletes the profile after a question and shows another one. `controls.ini` stays as it is until the player saves. */
void removeProfile(){
    if(MessageBoxW(window,(L"Delete the profile \""+profile+L"\"?").c_str(),title,MB_YESNO|MB_ICONWARNING)!=IDYES)return;
    if(profiles->has(profile)&&!DeleteFileW(profiles->file(profile).c_str())){
        complain(L"The profile could not be deleted.\n\n"+reason(GetLastError()));
        return;
    }
    touched=false;
    const auto names=profiles->names();
    load(names.empty()?L"My controls":names[0]);
    showAll();
}

/** Looks for controllers after something was plugged in or out. Nothing happens if they are the same. */
void devicesChanged(){
    std::vector<std::wstring> before,after;
    for(auto& c:pads.all)before.push_back(c.id);
    pads.open(window);
    for(auto& c:pads.all)after.push_back(c.id);
    if(before==after)return;
    stopAsking();
    message.clear();
    findAgain();
    showControllers();
    showMapping();
}
/** Reads the controllers, about 60 times a second: moves the pictures and listens for what the player presses. */
void live(){
    pads.read();
    for(size_t side=0;side<2;++side){
        const auto* c=controller(side);
        unsigned bits=0;
        for(size_t i=0;i<5;++i)if(const auto n=mapping[side].keys.keyboard[i];n&&keysDown[n])bits|=1u<<i;
        const bool typed=(bits&15)!=0;
        POINT at{(bits&8?1000:0)-(bits&4?1000:0),(bits&2?1000:0)-(bits&1?1000:0)};
        if(c){
            auto k=mapping[side].keys;
            bits|=mapper::held(k,*c);
            const auto& s=c->state;
            const LONG raw[]{s.lX,s.lY,s.lZ,s.lRx,s.lRy,s.lRz,s.rglSlider[0],s.rglSlider[1]};
            auto value=[&](int n,bool flip){return !n||!c->axes[size_t(n)-1]?0:flip?-raw[n-1]:raw[n-1];};
            if(!typed)at={value(k.axisX,k.flipX),value(k.axisY,k.flipY)};
            const DWORD hat=k.hat?s.rgdwPOV[k.hat-1]:0xffffffffu;
            if(hat<36000)at={(bits&8?1000:0)-(bits&4?1000:0),(bits&2?1000:0)-(bits&1?1000:0)};
        }
        if(bits==lit[side]&&at.x==stick[side].x&&at.y==stick[side].y)continue;
        lit[side]=bits;
        stick[side]=at;
        redrawStick(side);
    }
    if(chord.active()){
        using Result=mapper::ChordListener::Result;
        const auto now=mapper::heldParts(mapping,pads.all,keysDown);
        const auto result=chord.feed(now);
        if(now.empty())for(size_t i=0;i<pads.all.size();++i){
            const int n=int(i)+1;
            const auto& s=pads.all[i].state;
            if(n!=mapping[0].keys.device&&n!=mapping[1].keys.device&&std::any_of(std::begin(s.rgbButtons),std::end(s.rgbButtons),[](BYTE b){return (b&128)!=0;})&&refused.empty()){
                refused=L"No booster uses that controller. Choose it for one of them first.";
                showStatus();
            }
        }
        if(result==Result::waiting)return;
        refused=result==Result::needed?L"The game needs that by itself. Hold another control with it.":
            result==Result::faster?L"Both sticks the same way make the song list run faster. Take something else.":
            result==Result::many?L"Four controls at most.":L"";
        if(result==Result::done)setShortcut(chord.what(),chord.soFar());
        else showStatus();
        return;
    }
    if(!listener.active())return;
    const auto result=listener.feed(pads.all);
    if(result==mapper::Listener::Result::waiting)return;
    foreign=result==mapper::Listener::Result::elsewhere;
    refused.clear();
    if(result!=mapper::Listener::Result::done){showStatus();return;}
    taken();
}
/**
 * Notes that a key of the keyboard went down or up, and gives it to the booster that is asked for.
 * @param code   Its scan code, with 128 added for an extended key.
 * @param down   It is pressed.
 * @param again  It was down already.
 * @return Whether somebody was asked for a key, so that it must do nothing else.
 */
bool pressKey(unsigned code,bool down,bool again){
    if(code<keysDown.size())keysDown[code]=down;
    if(chord.active()){            // live() takes it
        if(down&&!again&&!mapper::freeKey(code)){refused=L"The game or Windows needs that key. Press another one.";showStatus();}
        return true;
    }
    if(!listener.active()||!(listener.forKey()||listener.forEither()))return false;
    if(!down||again)return true;
    using Result=mapper::Listener::Result;
    const auto result=listener.key(code);
    refused=result==Result::reserved?L"The game or Windows needs that key. Press another one.":
        result==Result::repeated?mapper::keyName(code)+L" is taken already. Press another key.":L"";
    if(result!=Result::done){showStatus();return true;}
    taken();
    return true;
}
/**
 * Asks the player for a control.
 * @param side   The booster: 0 left, 1 right.
 * @param what   What to ask for.
 * @param steps  Ask for everything, step by step.
 */
void ask(size_t side,Want what,bool steps){
    const bool keys=takesKeys&&(steps||!mapping[side].keys.device);
    if(pads.all.empty()&&!keys){
        message=L"Plug in a controller first. The keys of the keyboard are fixed in the game.";
        showStatus();
        return;
    }
    if(!steps&&mapping[side].keys.device&&!controller(side)){
        message=L"This booster's controller is not connected. Choose another one in its list, or plug it in.";
        showStatus();
        return;
    }
    chord.stop();
    foreign=false;
    refused.clear();
    message.clear();
    listener.begin(side,what,mapping[side],pads.all,steps,keys);
    showStatus();
}
/**
 * Clears a control.
 * @param side  The booster: 0 left, 1 right.
 * @param what  What to clear. Want::up clears the buttons of all four directions.
 */
void clear(size_t side,Want what){
    auto& k=mapping[side].keys;
    switch(what){
    case Want::button:k.buttons[4]=0;break;
    case Want::across:k.axisX=0;k.flipX=false;break;
    case Want::upright:k.axisY=0;k.flipY=false;break;
    case Want::pad:k.hat=0;break;
    default:for(size_t i=0;i<4;++i)k.buttons[i]=0;
    }
    change();
}

}
