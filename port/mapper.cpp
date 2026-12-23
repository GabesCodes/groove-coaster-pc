/**
 * @file
 * Controls.exe, the program that sets `controls.ini`: the player picks a controller for each booster and presses what
 * it should use. An idea of our own, the original has nothing like it. The game does not know it and need not run.
 *
 * What it knows about controls and profiles is in `mapper.hpp`, this is the window. It asks DirectInput for the
 * controllers in the same way as the game (`devices.hpp`), because their order gives them their numbers.
 */
/** Makes the constants of `windows.h` fit the functions for UTF-16. */
#define UNICODE
/** Keeps `min` and `max` of `windows.h` away. */
#define NOMINMAX
#include "mapper.hpp"
#include <commctrl.h>
#include <dbt.h>
#include <objidl.h>
namespace Gdiplus {using std::min;using std::max;}
#include <gdiplus.h>
#include <cmath>
#include <memory>
#pragma comment(linker,"/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' \
processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

namespace {
using mapper::Want;
using Microsoft::WRL::ComPtr;
namespace fs=std::filesystem;
constexpr wchar_t title[]=L"Groove Coaster Controls"; ///< Title of the window and of messages.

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

/** Numbers of the controls in the window. Those of a booster are added to #LEFT or #RIGHT. */
enum Id:int {
    STATUS=20,                     ///< The text at the bottom.
    SAVE,                          ///< Save profile and `controls.ini`.
    PROFILE=100,                   ///< List of profiles.
    NEW,                           ///< New profile.
    COPY,                          ///< Copy of the profile.
    RENAME,                        ///< Rename the profile.
    REMOVE,                        ///< Delete the profile.
    LEFT=200,                      ///< First number of the left booster.
    RIGHT=300,                     ///< First number of the right booster.
    DEVICE=0,                      ///< List of controllers.
    STEPS,                         ///< Step by step.
    MAP=10,                        ///< Buttons for the eight things of mapper::Want.
    CLEAR=20,                      ///< Buttons that clear them. All four directions have the one of Want::up.
    TRAVEL=30,                     ///< Slider for how far to push the stick.
    PERCENT                        ///< The text beside it.
};
constexpr int WIDTH=820,           ///< Width of the window's inside, in units of 1/96 inch like all sizes here.
    HEIGHT=582,                    ///< Its height.
    CARD=390,                      ///< Width of a booster's part.
    CARD_TOP=56,                   ///< Upper edge of the boosters' parts.
    CARD_HEIGHT=450,               ///< Their height.
    PICTURE_TOP=140,               ///< Upper edge of the pictures of the boosters.
    PICTURE_HEIGHT=116;            ///< Their height.
constexpr UINT_PTR LIVE=1,         ///< Timer that reads the controllers.
    PLUGGED=2;                     ///< Timer that runs out when no more devices come or go.
constexpr COLORREF paper=RGB(255,255,255), ///< Background of a booster's part.
    desk=RGB(240,242,246);         ///< Background of the window.
const wchar_t* const sideName[]{L"Left booster",L"Right booster"}; ///< Names of the boosters.

HWND window;                       ///< The window.
HFONT font,                        ///< Font of all texts.
    heading;                       ///< Font of the boosters' names.
HBRUSH paperBrush,                 ///< Brush with the color #paper.
    deskBrush;                     ///< Brush with the color #desk.
int dpi=96;                        ///< Dots per inch of the screen.
fs::path folder;                   ///< Folder of the program, which is the game's.
std::unique_ptr<mapper::Profiles> profiles; ///< The saved profiles.
Controllers pads;                  ///< The controllers.
mapper::Mapping mapping;           ///< What the window shows.
std::wstring profile;              ///< Name of the profile that it shows.
mapper::Listener listener;         ///< Asks the player for a control.
bool touched=false,                ///< The player has changed something and not saved it.
    saved=false,                   ///< Profile and `controls.ini` are as the window shows.
    foreign=false;                 ///< The step before was pressed on another controller.
std::wstring message;              ///< What to tell the player until the next change. Empty for nothing.
std::array<unsigned,2> lit{};      ///< What each booster holds, as in mapper::held().
std::array<POINT,2> stick{};       ///< Where each stick is, -1000 to 1000.

/** The file that the game reads. */
fs::path gameFile(){return folder/L"controls.ini";}
/** Number of connected controllers. */
int count(){return int(pads.all.size());}
/**
 * Brings a size to the screen's resolution.
 * @param v  Units of 1/96 inch.
 * @return Pixels.
 */
int px(int v){return MulDiv(v,dpi,96);}
/**
 * A control of the window.
 * @param id  Its number.
 * @return Its handle.
 */
HWND item(int id){return GetDlgItem(window,id);}
/**
 * The first number of a booster's controls.
 * @param side  0 left, 1 right.
 * @return #LEFT or #RIGHT.
 */
int base(size_t side){return side?RIGHT:LEFT;}
/**
 * The place of a booster's picture.
 * @param side  0 left, 1 right.
 * @return The rectangle in pixels.
 */
RECT picture(size_t side){
    const int x=side?WIDTH-16-CARD:16;
    return {px(x+8),px(PICTURE_TOP),px(x+CARD-8),px(PICTURE_TOP+PICTURE_HEIGHT)};
}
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
 * Sets a control's text if it is another one, so that nothing flickers.
 * @param id  The control.
 * @param s   The text.
 */
void setText(int id,const std::wstring& s){
    wchar_t old[512]{};
    GetWindowTextW(item(id),old,512);
    if(s!=old)SetWindowTextW(item(id),s.c_str());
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

/** What the player is asked to do now. */
std::wstring question(){
    if(listener.letGo())return L"Good. Now let go.";
    const std::wstring who=listener.side()?L"RIGHT booster: ":L"LEFT booster: ";
    const bool all=listener.steps();
    std::wstring what;
    switch(listener.want()){
    case Want::button:what=all?L"press the button to hit notes with, on the controller you want.":
        L"press the button to hit notes with.";break;
    case Want::across:what=all?L"push the stick to the RIGHT, or press the button for right.":
        L"push the stick to the RIGHT.";break;
    case Want::upright:what=all?L"push it UP, or press the button for up.":L"push the stick UP.";break;
    case Want::pad:what=L"press any direction on the direction pad.";break;
    case Want::up:what=L"press the button for UP.";break;
    case Want::down:what=L"press the button for DOWN.";break;
    case Want::left:what=L"press the button for LEFT.";break;
    case Want::right:what=L"press the button for RIGHT.";break;
    }
    if(foreign)what+=L"\nThat was another controller. This booster uses number "+
        std::to_wstring(listener.result().keys.device)+L". Choose the other one in the list above to change that.";
    return who+what;
}
/** Shows the text at the bottom, and which buttons can be used. */
void showStatus(){
    std::wstring s;
    std::error_code e;
    if(listener.active())s=question();
    else if(!message.empty())s=message;
    else if(!fs::exists(folder/L"gc471_arcade.exe",e))
        s=L"The game is not in this folder. Put Controls.exe beside gc471_arcade.exe, both use the same controls.ini.";
    else if(pads.all.empty())
        s=L"No controller found. Plug one in and it appears here. The keyboard always works.";
    else{
        s=saved?L"Saved. The game uses these controls the next time it starts.":
            L"Not saved yet. The game still uses the old controls.";
        if(auto twice=mapper::conflict(mapping,pads.all);!twice.empty())
            s+=L"\n"+twice+L" That works, but is it what you want?";
    }
    setText(STATUS,s);
    const bool idle=!listener.active();
    EnableWindow(item(SAVE),idle&&!saved);
    ShowWindow(item(IDCANCEL),idle?SW_HIDE:SW_SHOW);
    std::error_code bad;
    EnableWindow(item(REMOVE),profiles->names().size()>1||(!profiles->has(profile)&&!profiles->names().empty()));
}
/**
 * Compares the window with the files and shows the result.
 *
 * Also after other programs may have changed the files, so nothing about them is remembered.
 */
void compare(){
    auto equal=[&](const fs::path& file){
        const auto there=mapper::read(file,count());
        for(size_t side=0;side<2;++side)if(!mapping[side].id.empty()&&mapping[side].id!=there[side].id)return false;
        return mapper::same(there,mapping);
    };
    std::error_code e;
    // No name: a file from before this program, which happens to be the same as a profile.
    const auto used=mapper::text(gameFile(),L"Profile",L"Name");
    saved=profiles->has(profile)&&equal(profiles->file(profile))&&fs::exists(gameFile(),e)&&equal(gameFile())&&
        (used==profile||used.empty());
    showStatus();
}
/** Writes the names of all controls of both boosters into their buttons. */
void showMapping(){
    for(size_t side=0;side<2;++side){
        const auto& k=mapping[side].keys;
        const auto* c=controller(side);
        const int id=base(side);
        const bool xbox=c&&c->xinput;
        auto axis=[&](int n,bool flip){
            return mapper::axisName(n,flip)+(c&&n&&!c->axes[size_t(n)-1]?L" (it has none)":L"");
        };
        setText(id+MAP+int(Want::button),mapper::buttonName(k.buttons[4],xbox));
        setText(id+MAP+int(Want::across),axis(k.axisX,k.flipX));
        setText(id+MAP+int(Want::upright),axis(k.axisY,k.flipY));
        setText(id+MAP+int(Want::pad),k.hat?L"Direction pad"+(k.hat>1?L" "+std::to_wstring(k.hat):L""):L"None");
        for(int i=0;i<4;++i){
            constexpr wchar_t arrows[]{0x2191,0x2193,0x2190,0x2192};
            const unsigned n=k.buttons[size_t(i)];
            const std::wstring what=!n?L"\x2013":xbox&&n==devices::leftTrigger?L"LT":xbox&&n==devices::rightTrigger?L"RT":
                std::to_wstring(n);
            setText(id+MAP+int(Want::up)+i,std::wstring(1,arrows[i])+L" "+what);
        }
        SendMessageW(item(id+TRAVEL),TBM_SETPOS,TRUE,k.threshold);
        setText(id+PERCENT,std::to_wstring((k.threshold+5)/10)+L" %");
    }
    compare();
}
/** Fills the lists of controllers and selects those of the boosters. */
void showControllers(){
    for(size_t side=0;side<2;++side){
        const HWND box=item(base(side)+DEVICE);
        const auto& b=mapping[side];
        SendMessageW(box,CB_RESETCONTENT,0,0);
        auto add=[&](const std::wstring& s,int number){
            const auto row=SendMessageW(box,CB_ADDSTRING,0,LPARAM(s.c_str()));
            SendMessageW(box,CB_SETITEMDATA,WPARAM(row),number);
            if(number==b.keys.device)SendMessageW(box,CB_SETCURSEL,WPARAM(row),0);
        };
        add(L"None, only the keyboard",0);
        for(int i=1;i<=count();++i)add(std::to_wstring(i)+L": "+pads.all[size_t(i)-1].name,i);
        if(b.keys.device>count())
            add(std::to_wstring(b.keys.device)+L": "+(b.name.empty()?L"":b.name+L" ")+L"(not connected)",b.keys.device);
    }
}
/** Fills the list of profiles and selects the present one. */
void showProfiles(){
    const HWND box=item(PROFILE);
    SendMessageW(box,CB_RESETCONTENT,0,0);
    auto names=profiles->names();
    if(!profiles->has(profile))names.push_back(profile);
    for(auto& n:names){
        const auto row=SendMessageW(box,CB_ADDSTRING,0,LPARAM(n.c_str()));
        if(!_wcsicmp(n.c_str(),profile.c_str()))SendMessageW(box,CB_SETCURSEL,WPARAM(row),0);
    }
}
/** Shows everything anew. */
void showAll(){showProfiles();showControllers();showMapping();}
/** Notes that the player changed the mapping, and shows it. */
void change(){touched=true;message.clear();showMapping();}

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
    listener.stop();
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
        POINT at{};
        if(c){
            auto k=mapping[side].keys;
            bits=mapper::held(k,*c);
            const auto& s=c->state;
            const LONG raw[]{s.lX,s.lY,s.lZ,s.lRx,s.lRy,s.lRz,s.rglSlider[0],s.rglSlider[1]};
            auto value=[&](int n,bool flip){return !n||!c->axes[size_t(n)-1]?0:flip?-raw[n-1]:raw[n-1];};
            at={value(k.axisX,k.flipX),value(k.axisY,k.flipY)};
            const DWORD hat=k.hat?s.rgdwPOV[k.hat-1]:0xffffffffu;
            if(hat<36000)at={(bits&8?1000:0)-(bits&4?1000:0),(bits&2?1000:0)-(bits&1?1000:0)};
        }
        if(bits==lit[side]&&at.x==stick[side].x&&at.y==stick[side].y)continue;
        lit[side]=bits;
        stick[side]=at;
        const RECT r=picture(side);
        InvalidateRect(window,&r,FALSE);
    }
    if(!listener.active())return;
    const auto result=listener.feed(pads.all);
    if(result==mapper::Listener::Result::waiting)return;
    foreign=result==mapper::Listener::Result::elsewhere;
    if(result!=mapper::Listener::Result::done){showStatus();return;}
    mapping[listener.side()]=listener.result();
    showControllers();
    change();
}
/**
 * Asks the player for a control.
 * @param side   The booster: 0 left, 1 right.
 * @param what   What to ask for.
 * @param steps  Ask for everything, step by step.
 */
void ask(size_t side,Want what,bool steps){
    if(pads.all.empty()){
        message=L"Plug in a controller first. The keys of the keyboard are fixed in the game.";
        showStatus();
        return;
    }
    if(!steps&&mapping[side].keys.device&&!controller(side)){
        message=L"This booster's controller is not connected. Choose another one in its list, or plug it in.";
        showStatus();
        return;
    }
    foreign=false;
    message.clear();
    listener.begin(side,what,mapping[side],pads.all,steps);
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

/** Makes all controls of the window. */
void build(){
    auto add=[](const wchar_t* type,const wchar_t* s,DWORD style,int x,int y,int w,int h,int id){
        const HWND made=CreateWindowExW(0,type,s,WS_CHILD|WS_VISIBLE|style,px(x),px(y),px(w),px(h),window,
                                        HMENU(INT_PTR(id)),GetModuleHandleW(nullptr),nullptr);
        SendMessageW(made,WM_SETFONT,WPARAM(font),TRUE);
        return made;
    };
    constexpr DWORD list=CBS_DROPDOWNLIST|WS_VSCROLL|WS_TABSTOP,push=BS_PUSHBUTTON|WS_TABSTOP,label=SS_NOPREFIX;
    add(L"STATIC",L"Profile",label,16,19,56,20,-1);
    add(L"COMBOBOX",L"",list,76,15,284,300,PROFILE);
    add(L"BUTTON",L"New...",push,372,14,80,27,NEW);
    add(L"BUTTON",L"Copy...",push,458,14,80,27,COPY);
    add(L"BUTTON",L"Rename...",push,544,14,90,27,RENAME);
    add(L"BUTTON",L"Delete...",push,640,14,80,27,REMOVE);
    for(size_t side=0;side<2;++side){
        const int x=side?WIDTH-16-CARD:16,y=CARD_TOP,id=base(side);
        add(L"BUTTON",L"Set up step by step",push,x+CARD-166,y+12,150,28,id+STEPS);
        add(L"STATIC",L"Controller",label,x+16,y+54,90,20,-1);
        add(L"COMBOBOX",L"",list,x+110,y+50,CARD-126,300,id+DEVICE);
        int row=y+210;
        auto line=[&](const wchar_t* s,Want what){
            add(L"STATIC",s,label,x+16,row+5,94,20,-1);
            add(L"BUTTON",L"",push,x+110,row,228,27,id+MAP+int(what));
            add(L"BUTTON",L"\x2715",push,x+344,row,30,27,id+CLEAR+int(what));
            row+=33;
        };
        line(L"Button",Want::button);
        line(L"Stick, sideways",Want::across);
        line(L"Stick, up/down",Want::upright);
        line(L"Direction pad",Want::pad);
        add(L"STATIC",L"Or buttons",label,x+16,row+5,94,20,-1);
        for(int i=0;i<4;++i)add(L"BUTTON",L"",push,x+110+58*i,row,54,27,id+MAP+int(Want::up)+i);
        add(L"BUTTON",L"\x2715",push,x+344,row,30,27,id+CLEAR+int(Want::up));
        row+=37;
        add(L"STATIC",L"Stick reacts at",label,x+16,row+3,94,20,-1);
        const HWND slider=add(TRACKBAR_CLASSW,L"",TBS_HORZ|TBS_NOTICKS|WS_TABSTOP,x+104,row,214,27,id+TRAVEL);
        SendMessageW(slider,TBM_SETRANGE,FALSE,MAKELPARAM(1,1000));
        SendMessageW(slider,TBM_SETPAGESIZE,0,50);
        SendMessageW(slider,TBM_SETLINESIZE,0,10);
        add(L"STATIC",L"",label,x+326,row+3,50,20,id+PERCENT);
        row+=32;
        add(L"STATIC",side?L"Keyboard: arrow keys and right Ctrl. Always on, fixed in the game.":
            L"Keyboard: W, A, S, D and Space. Always on, fixed in the game.",label,x+16,row+3,CARD-32,20,-1);
    }
    add(L"STATIC",L"",label,16,CARD_TOP+CARD_HEIGHT+14,WIDTH-250,54,STATUS);
    add(L"BUTTON",L"Cancel",push,WIDTH-222,CARD_TOP+CARD_HEIGHT+20,90,34,IDCANCEL);
    add(L"BUTTON",L"Save",push,WIDTH-126,CARD_TOP+CARD_HEIGHT+20,110,34,SAVE);
}
/**
 * Draws a booster: its stick with the directions and its button. What is pressed is bright.
 * @param g     Where to draw.
 * @param side  0 left, 1 right.
 */
void drawBooster(Gdiplus::Graphics& g,size_t side){
    using namespace Gdiplus;
    const RECT r=picture(side);
    const float k=dpi/96.f,cy=(r.top+r.bottom)/2.f,cx=float(r.left)+118*k,bx=float(r.left)+262*k,ring=36*k;
    const Color on=side?Color(255,232,62,124):Color(255,20,132,232),off(255,214,219,228),line(255,150,158,172);
    const unsigned bits=lit[side];
    SolidBrush bright(on),dull(off),white(Color(255,255,255,255));
    Pen edge(line,1.5f*k);
    g.FillEllipse(&white,cx-ring,cy-ring,2*ring,2*ring);
    g.DrawEllipse(&edge,cx-ring,cy-ring,2*ring,2*ring);
    constexpr float ways[4][2]{{0,-1},{0,1},{-1,0},{1,0}};
    for(int i=0;i<4;++i){
        const float dx=ways[i][0],dy=ways[i][1],tip=ring+17*k,foot=ring+6*k,half=9*k;
        const PointF arrow[]{{cx+dx*tip,cy+dy*tip},{cx+dx*foot+dy*half,cy+dy*foot+dx*half},
            {cx+dx*foot-dy*half,cy+dy*foot-dx*half}};
        g.FillPolygon(bits>>i&1?&bright:&dull,arrow,3);
    }
    float x=std::clamp(stick[side].x/1000.f,-1.f,1.f),y=std::clamp(stick[side].y/1000.f,-1.f,1.f);
    if(const float length=std::sqrt(x*x+y*y);length>1){x/=length;y/=length;}
    const float knob=13*k,reach=ring-knob;
    g.FillEllipse(bits&15?&bright:&dull,cx+x*reach-knob,cy+y*reach-knob,2*knob,2*knob);
    g.DrawEllipse(&edge,cx+x*reach-knob,cy+y*reach-knob,2*knob,2*knob);
    const float big=30*k;
    g.FillEllipse(bits&16?&bright:&dull,bx-big,cy-big,2*big,2*big);
    g.DrawEllipse(&edge,bx-big,cy-big,2*big,2*big);
}
/**
 * Draws the background, the boosters' parts and pictures.
 * @param to    Where to draw.
 * @param area  The part of the window that is needed.
 */
void paint(HDC to,const RECT& area){
    const int w=area.right-area.left,h=area.bottom-area.top;
    if(w<1||h<1)return;
    const HDC dc=CreateCompatibleDC(to);
    const HBITMAP bitmap=CreateCompatibleBitmap(to,w,h);
    const auto old=SelectObject(dc,bitmap);
    SetViewportOrgEx(dc,-area.left,-area.top,nullptr);
    FillRect(dc,&area,deskBrush);
    {
        Gdiplus::Graphics g(dc);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        for(size_t side=0;side<2;++side){
            RECT card{px(side?WIDTH-16-CARD:16),px(CARD_TOP),0,px(CARD_TOP+CARD_HEIGHT)};
            card.right=card.left+px(CARD);
            FillRect(dc,&card,paperBrush);
            drawBooster(g,side);
        }
    }
    SetBkMode(dc,TRANSPARENT);
    SelectObject(dc,heading);
    for(size_t side=0;side<2;++side){
        RECT r{px((side?WIDTH-16-CARD:16)+16),px(CARD_TOP+12),px((side?WIDTH-16-CARD:16)+220),px(CARD_TOP+40)};
        DrawTextW(dc,sideName[side],-1,&r,DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX);
    }
    SetViewportOrgEx(dc,0,0,nullptr);
    BitBlt(to,area.left,area.top,w,h,dc,0,0,SRCCOPY);
    SelectObject(dc,old);
    DeleteObject(bitmap);
    DeleteDC(dc);
}
/**
 * Does what a control of the window asks for.
 * @param id    The control.
 * @param code  What happened to it.
 */
void command(int id,int code){
    if(id==IDCANCEL){
        if(listener.active()){listener.stop();showStatus();}
        return;
    }
    const bool list=id==PROFILE||id==LEFT+DEVICE||id==RIGHT+DEVICE;
    if(code!=(list?int(CBN_SELCHANGE):int(BN_CLICKED)))return;
    if(listener.active()){listener.stop();showStatus();}
    if(id==PROFILE){
        const auto row=SendMessageW(item(id),CB_GETCURSEL,0,0);
        if(row<0)return;
        std::wstring name(size_t(SendMessageW(item(id),CB_GETLBTEXTLEN,WPARAM(row),0))+1,0);
        SendMessageW(item(id),CB_GETLBTEXT,WPARAM(row),LPARAM(name.data()));
        name.pop_back();
        if(name!=profile&&leave()&&profiles->has(name)){load(name);touched=true;}
        showAll();
        return;
    }
    switch(id){
    case SAVE:save();return;
    case NEW:makeProfile(false);return;
    case COPY:makeProfile(true);return;
    case RENAME:renameProfile();return;
    case REMOVE:removeProfile();return;
    }
    if(id<LEFT)return;
    const size_t side=id>=RIGHT;
    const int what=id-base(side);
    if(what==DEVICE){
        const auto row=SendMessageW(item(id),CB_GETCURSEL,0,0);
        const int number=int(SendMessageW(item(id),CB_GETITEMDATA,WPARAM(row),0));
        auto& b=mapping[side];
        if(row<0||number>count())return;
        b.keys.device=number;
        const auto* c=controller(side);
        b.name=c?c->name:L"";b.id=c?c->id:L"";b.type=c?c->type:L"";
        change();
    }else if(what==STEPS)ask(side,Want::button,true);
    else if(what>=MAP&&what<MAP+8)ask(side,Want(what-MAP),false);
    else if(what>=CLEAR&&what<CLEAR+8)clear(side,Want(what-CLEAR));
}
/**
 * The window's messages.
 * @param h  The window.
 * @param m  The message.
 * @param w  Its first value.
 * @param l  Its second value.
 * @return What Windows expects for the message.
 */
LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){
    switch(m){
    case WM_COMMAND:command(LOWORD(w),HIWORD(w));return 0;
    case WM_HSCROLL:
        for(size_t side=0;side<2;++side)if(HWND(l)==item(base(side)+TRAVEL)){
            mapping[side].keys.threshold=int(SendMessageW(HWND(l),TBM_GETPOS,0,0));
            change();
        }
        return 0;
    case WM_TIMER:
        if(w==LIVE)live();
        else{KillTimer(h,PLUGGED);devicesChanged();}
        return 0;
    case WM_DEVICECHANGE:          // comes several times for one controller, and before it can be opened
        if(w==DBT_DEVNODES_CHANGED)SetTimer(h,PLUGGED,700,nullptr);
        return TRUE;
    case WM_ACTIVATE:              // somebody may have changed the files meanwhile
        if(w!=WA_INACTIVE&&!listener.active()&&profiles&&item(SAVE))compare();
        break;
    case WM_CTLCOLORSTATIC:case WM_CTLCOLORBTN:{
        RECT r{};
        GetWindowRect(HWND(l),&r);
        MapWindowPoints(nullptr,h,reinterpret_cast<POINT*>(&r),2);
        const bool card=r.top>=px(CARD_TOP)&&r.top<px(CARD_TOP+CARD_HEIGHT);
        SetBkColor(HDC(w),card?paper:desk);
        return LRESULT(card?paperBrush:deskBrush);
    }
    case WM_ERASEBKGND:return 1;
    case WM_PAINT:{
        PAINTSTRUCT p;
        const HDC dc=BeginPaint(h,&p);
        paint(dc,p.rcPaint);
        EndPaint(h,&p);
        return 0;
    }
    case WM_PRINTCLIENT:{
        RECT r{};
        GetClientRect(h,&r);
        paint(HDC(w),r);
        return 0;
    }
    case WM_CLOSE:
        listener.stop();
        if(leave())DestroyWindow(h);
        else showStatus();
        return 0;
    case WM_DESTROY:PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(h,m,w,l);
}
}
/**
 * Opens the window and runs until it is closed. The parameters are not used, except the last one.
 * @param instance  The program.
 * @param show      How Windows wants the window to be shown.
 * @return 0, or 1 when the window or DirectInput does not work.
 */
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR,int show){
    SetProcessDPIAware();
    if(const HDC screen=GetDC(nullptr)){dpi=GetDeviceCaps(screen,LOGPIXELSX);ReleaseDC(nullptr,screen);}
    std::wstring path(32768,0);
    path.resize(GetModuleFileNameW(nullptr,path.data(),DWORD(path.size())));
    folder=fs::path(path).parent_path();
    profiles=std::make_unique<mapper::Profiles>(folder/L"control-profiles");
    const INITCOMMONCONTROLSEX controls{sizeof controls,ICC_STANDARD_CLASSES|ICC_BAR_CLASSES};
    InitCommonControlsEx(&controls);
    ULONG_PTR gdiplus=0;
    const Gdiplus::GdiplusStartupInput input;
    Gdiplus::GdiplusStartup(&gdiplus,&input,nullptr);
    auto letters=[](int size,int weight){
        return CreateFontW(-MulDiv(size,dpi,72),0,0,0,weight,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
    };
    font=letters(9,FW_NORMAL);
    heading=letters(13,FW_SEMIBOLD);
    paperBrush=CreateSolidBrush(paper);
    deskBrush=CreateSolidBrush(desk);
    WNDCLASSW type{};
    type.lpfnWndProc=proc;
    type.hInstance=instance;
    type.hIcon=LoadIconW(nullptr,IDI_APPLICATION);
    type.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    type.lpszClassName=L"GrooveCoasterControls";
    RegisterClassW(&type);
    constexpr DWORD style=WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX|WS_CLIPCHILDREN;
    RECT size{0,0,px(WIDTH),px(HEIGHT)};
    AdjustWindowRect(&size,style,FALSE);
    window=CreateWindowW(type.lpszClassName,title,style,CW_USEDEFAULT,CW_USEDEFAULT,size.right-size.left,
                         size.bottom-size.top,nullptr,nullptr,instance,nullptr);
    if(!window)return 1;
    if(!pads.open(window)){
        MessageBoxW(nullptr,L"DirectInput could not be started, so controllers cannot be read.",title,MB_OK|MB_ICONERROR);
        return 1;
    }
    begin();
    build();
    showAll();
    ShowWindow(window,show);
    SetTimer(window,LIVE,10,nullptr);
    MSG m;
    while(GetMessageW(&m,nullptr,0,0)>0)
        if(!IsDialogMessageW(window,&m)){TranslateMessage(&m);DispatchMessageW(&m);}
    Gdiplus::GdiplusShutdown(gdiplus);
    return 0;
}
