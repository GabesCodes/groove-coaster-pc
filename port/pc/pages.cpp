/**
 * @file
 * Runs the panels, see `pages.hpp`.
 */
#include "theme.hpp"
#include "pages.hpp"
#include "hold.hpp"
#include "sides.hpp"
#include "wide.hpp"
#include "cast.hpp"
#include "jump.hpp"
#include "shortcuts.hpp"
#include "store.hpp"
#include "../../decomp/src/input.h"
#include "../../decomp/src/tune.h"
#include "../../decomp/src/sound.h"
#include "../../decomp/src/voice.h"
#include <utility>
#include <xinput.h>

namespace pc {
namespace {
std::vector<std::unique_ptr<Page>> pages; ///< The open pages, the uppermost one last.
std::unique_ptr<Sheet> sheet;      ///< What they are drawn into. Made with the first page.
std::vector<DrawnPane> parts;      ///< The parts of the uppermost page in a wide window. Empty when it has none.
unsigned drawing=0,                ///< Counts the times that something was drawn.
    versions=0;                    ///< Counts the pictures of parts.
const Page* shownOf=nullptr;       ///< The page that #parts belong to.
SIZE drawnFor{};                   ///< Size of the window at that time.
bool drawnWide=false;              ///< See wideNow(), at that time.
bool stays=false;                  ///< The last page is closed, but still shown, see Page::lasts().
double took=0,                     ///< Milliseconds for drawing pages.
    longest=0;                     ///< The most for one.
bool changed=false,                ///< #sheet is new and not yet on the graphics card.
    closing=false,                 ///< The uppermost page closes after this frame.
    leaving=false,                 ///< All pages are closed. The player has to let go of the buttons, then the game goes on.
    counting=false;                ///< It counts down before that.
int count=0;                       ///< Frames left of the countdown.
std::function<void()> after;       ///< What closePanel() was given.
bool held=false,                   ///< The game is held.
    alive=false;                   ///< The song is drawn in every frame, see Page::overSong().
constexpr int kStep=40;            ///< Frames for each number of the countdown.
std::string orders;                ///< What is left of setPanelOrders().
int wait=0,                        ///< Frames until the next of them.
    holds=0;                       ///< A stick is held by them, see Moves::held.

WNDPROC before=nullptr;            ///< What handled the window's messages until now.
bool menu=false;                   ///< The key for the menu was pressed.
int function=0;                    ///< The last function key.
std::wstring typed;                ///< Letters since the last frame.
bool arrows[5]{};                  ///< Up, down, left, right and Enter since the last frame, for pages with text.
/** Handles the window's messages, before the game's own function. */
LRESULT CALLBACK listen(HWND h,UINT m,WPARAM w,LPARAM l){
    if(m==WM_KEYDOWN){
        if(w==VK_ESCAPE){if(!(l&0x40000000))menu=true;return 0;}
        if(w>=VK_F1&&w<=VK_F7&&!(l&0x40000000))function=int(w);
        const WPARAM keys[]={VK_UP,VK_DOWN,VK_LEFT,VK_RIGHT,VK_RETURN};
        const bool booster=flow::boosterKey(unsigned(l>>16&255)|(l&0x1000000?128u:0u)); // those count in moves() already
        for(int i=0;i<5;++i)if(!booster&&w==keys[i]&&(i<4||!(l&0x40000000)))arrows[i]=true;
    }
    if(m==WM_DEVICECHANGE)controllersChange();
    if((m==WM_KEYDOWN&&w==VK_F11)||(m==WM_SYSKEYDOWN&&w==VK_RETURN)){      // the game remembers it, however it was changed
        const auto done=CallWindowProcW(before,h,m,w,l);
        set("window.full",!(GetWindowLongW(h,GWL_STYLE)&WS_CAPTION));
        return done;
    }
    if(m==WM_PAINT&&paintSides(h))return 0;
    if(m==WM_CHAR&&w==22){typed+=clipboardText();return 0;}               // Ctrl+V
    if(m==WM_CHAR&&(w>=32||w==8)){typed+=wchar_t(w);return 0;}
    return CallWindowProcW(before,h,m,w,l);
}
/** Whether Start or Back of an Xbox controller has gone down. */
bool startButton(){
    using Read=DWORD(WINAPI*)(DWORD,XINPUT_STATE*);
    static const Read read=[]{
        for(auto* name:{L"xinput1_4.dll",L"xinput9_1_0.dll"})
            if(const HMODULE dll=LoadLibraryExW(name,nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32))
                if(const auto f=reinterpret_cast<Read>(reinterpret_cast<void*>(GetProcAddress(dll,"XInputGetState"))))return f;
        return Read(nullptr);
    }();
    static bool there[XUSER_MAX_COUNT]={true,true,true,true},was=false;
    static int turn=0;
    if(!read||GetForegroundWindow()!=flow::window)return false;
    // Asking for a controller that is not there is slow, so only one of those is asked now and then.
    if(++turn%120==0)there[(turn/120)%XUSER_MAX_COUNT]=true;
    bool down=false;
    for(DWORD user=0;user<XUSER_MAX_COUNT;++user){
        if(!there[user])continue;
        XINPUT_STATE now{};
        if(read(user,&now)!=ERROR_SUCCESS){there[user]=false;continue;}
        down|=(now.Gamepad.wButtons&startButtons())!=0;
    }
    const bool pressed=down&&!was;
    was=down;
    return pressed;
}
/** Whether any switch of the boosters is held. */
bool anyDown(){for(int n=0;n<10;++n)if(SwitchDown(SWITCH_LEFT+n))return true;return false;}
/** What the player does in this frame. */
Moves moves(bool key){
    Moves m{};
    const bool text=!pages.empty()&&pages.back()->types();
    // Keys that type letters do not move anything meanwhile: W, A, S, D and the space bar, or those that were chosen.
    // The arrows always do, also when no booster has them.
    const unsigned typing=text?flow::typingBits():0;
    const auto may=[&](int n){return !(typing>>n&1);};
    const auto by=[&](int n){
        return (SwitchRepeated(SWITCH_LEFT+n)&&may(n))||(SwitchRepeated(SWITCH_LEFT+5+n)&&may(5+n))||(text&&arrows[n]);
    };
    m.up=by(0);
    m.down=by(1);
    m.left=by(2);
    m.right=by(3);
    const bool one=SwitchPressed(SWITCH_LEFT+4)&&may(4),two=SwitchPressed(SWITCH_LEFT+9)&&may(9);
    m.button=one||two||arrows[4];
    m.second=two&&!one;
    const auto down=[&](int n){return (SwitchDown(SWITCH_LEFT+n)&&may(n))||(SwitchDown(SWITCH_LEFT+5+n)&&may(5+n));};
    m.held=int(down(3))-int(down(2));
    m.back=key;
    m.typed.swap(typed);
    std::fill(std::begin(arrows),std::end(arrows),false);
    if(wait>1&&holds)m.held=holds;
    else holds=0;
    if(!orders.empty()&&--wait<=0){
        const char c=orders[0];
        orders.erase(0,1);
        wait=8;
        switch(c){
        case 'U':m.up=true;break;
        case 'D':m.down=true;break;
        case 'L':m.left=true;break;
        case 'R':m.right=true;break;
        case 'B':m.button=true;break;
        case 'E':m.button=m.second=true;break;
        case '<':m.left=true;holds=m.held=-1;wait=40;break;
        case '>':m.right=true;holds=m.held=1;wait=40;break;
        case 'M':m.back=true;break;
        default:m.typed+=wchar_t(c);
        }
    }
    return m;
}
/** Draws the uppermost page again. */
void redraw(){
    if(flow::noPicture)return;
    LARGE_INTEGER rate,from,to;
    QueryPerformanceFrequency(&rate);QueryPerformanceCounter(&from);
    ++drawing;
    const SIZE size=wideWindow();
    const float width=pageWidth(),scale=std::clamp(float(size.cy)/1280,.5f,2.f);
    auto wanted=!pages.empty()&&width>720?pages.back()->panes(width):std::vector<Pane>{};
    if(!wanted.empty()){
        const auto* top=pages.back().get();
        // Title band and footer go on from edge to edge, without a seam where the page's own picture ends.
        const auto title=pages.back()->wideHeading();
        wanted.insert(wanted.begin(),{{-width/2,0,width,119,title,[=](Sheet& s){theme::header(s,width,title);}},
            {-width/2,1155,width,125,L"footer",[=](Sheet& s){theme::footer(s,width);}}});
        const bool same=shownOf==top&&drawnFor.cx==size.cx&&drawnFor.cy==size.cy&&!parts.empty();
        auto before=std::move(parts);
        if(!same)before.clear();
        parts.clear();
        const auto take=[&](auto fits){                                // one of the last picture that nobody needs any more
            const auto at=std::find_if(before.begin(),before.end(),[&](auto& p){return p.sheet&&fits(p);});
            return at==before.end()?DrawnPane{}:std::move(*at);
        };
        for(auto& w:wanted){
            auto p=take([&](auto& o){return o.w==w.w&&o.h==w.h&&o.shows==w.shows;});
            p.x=w.x;p.y=w.y;p.w=w.w;p.h=w.h;
            parts.push_back(std::move(p));
        }
        for(size_t i=0;i<wanted.size();++i)if(auto& p=parts[i];!p.sheet){
            auto& w=wanted[i];
            p.sheet=take([&](auto& o){return o.w==w.w&&o.h==w.h;}).sheet;
            if(!p.sheet)p.sheet=std::make_unique<Sheet>(w.w,w.h,scale);
            p.shows=std::move(w.shows);
            p.version=++versions;
            p.sheet->clear();
            p.sheet->startAt(w.y);
            w.draw(*p.sheet);
        }
        if(!same){
            sheet->clear();
            theme::page(*sheet,L"",true);
            changed=true;
        }
        shownOf=top;
    }else{
        parts.clear();
        shownOf=nullptr;
        sheet->clear();
    }
    drawnFor=size;
    drawnWide=wideNow();
    if(!parts.empty()){}
    else if(!pages.empty())pages.back()->draw(*sheet);
    else if(counting){
        const auto number=std::to_wstring((count+kStep-1)/kStep);
        theme::count(*sheet,number);
    }
    if(parts.empty())changed=true;
    QueryPerformanceCounter(&to);
    const double ms=double(to.QuadPart-from.QuadPart)*1000/double(rate.QuadPart);
    took+=ms;longest=std::max(longest,ms);
}
/** Lets the game go on. */
void resume(){
    held=leaving=counting=stays=false;
    parts.clear();
    shownOf=nullptr;
    dropPictures();
    runSound();
    runClock();
    const auto what=std::move(after);
    after={};
    if(what)what();
}
}
void beep(const char* name){GuideVoice()->Start(SOUND_EFFECT,name,false,0,0,NULL);}

Menu::Menu(std::wstring h,std::function<std::vector<Row>()> m,bool overlay):pause(overlay),heading(std::move(h)),make(std::move(m)),rows(make()){}
bool Menu::update(const Moves& m){
    const int many=int(rows.size());
    if(m.back){beep("SE_CANCEL");closePage();return true;}
    if(m.up||m.down){at=(at+(m.up?many-1:1))%many;beep("SE_MOVE");}
    else if((m.left||m.right)&&rows[size_t(at)].change){rows[size_t(at)].change(m.left?-1:1);beep("SE_MOVE");}
    else if(m.button&&rows[size_t(at)].press){beep("SE_KETTEI");const auto press=rows[size_t(at)].press;press();}
    else return false;
    rows=make();
    at=std::min(at,int(rows.size())-1);
    return true;
}
void Menu::draw(Sheet& s){
    theme::menu(s,heading,rows,at,pause);
}

void openPage(std::unique_ptr<Page> page){
    alive=page->overSong();
    if(!held){
        held=true;
        leaving=counting=closing=stays=false;
        stopClock();
        // A menu may go on playing its music. A song has to stand still.
        if(Tune()&&Tune()->Step()==STEP_PLAY)stopSound();
        keepPicture();
        if(!sheet)sheet=std::make_unique<Sheet>();
        typed.clear();
        wait=8;
    }
    pages.push_back(std::move(page));
    redraw();
}
void closePage(){closing=true;}
void closePanel(std::function<void()> then,bool countdown){
    after=std::move(then);
    leaving=true;
    counting=countdown;
    count=countdown?3*kStep:0;
}
bool panelOpen(){return held;}
void panelFrame(bool key){
    if(!leaving){
        const auto m=moves(key);
        const SIZE size=wideWindow();
        const bool other=size.cx!=drawnFor.cx||size.cy!=drawnFor.cy||wideNow()!=drawnWide; // the window has another size, or lost its wide picture
        if(!pages.empty()&&(pages.back()->update(m)||other)&&!closing&&!leaving)redraw();
        if(closing){
            closing=false;
            const bool last=!pages.empty()&&pages.back()->lasts();
            if(!pages.empty())pages.pop_back();
            if(pages.empty()){closePanel({},flow::hasTask("CGameMainTask"));stays=last;}
            if(!stays)redraw();
        }
        if(leaving){pages.clear();if(!stays)redraw();}
    }else if(counting){
        moves(false);
        if(--count%kStep==0)redraw();
        if(count<=0)resume();
    }else if(!anyDown())resume();      // the game must not see the press that closed the menu
    if(held)SoundDevice()->Update();   // refills the preview of the song list
}
bool panelShows(){return held||alive;}
void showPanel(){
    if(alive){
        drawSongAgain();
        flow::drawTasks();
        if(!held)alive=false;
    }else showPicture(pages.empty()&&!stays?0.f:.35f);
    if(!pages.empty()||counting||stays)showSheet(*sheet,changed);
    changed=false;
    spritesLater(!parts.empty());
    if(!pages.empty())pages.back()->drawLive();
}

const std::vector<DrawnPane>& pageParts(){return parts;}
float pageWidth(){
    if(!wideNow())return 720;
    const SIZE size=wideWindow();
    return 1280*float(size.cx)/float(size.cy);
}
void dropPanel(){
    if(drawing)flow::note("Pages were drawn %u times, %.1f ms each, %.1f at most",drawing,took/drawing,longest);
    pages.clear();sheet.reset();parts.clear();dropCast();dropPictures();held=false;}

std::wstring clipboardText(){
    std::wstring out;
    if(!OpenClipboard(flow::window))return out;
    if(const HANDLE h=GetClipboardData(CF_UNICODETEXT))if(const auto* p=static_cast<const wchar_t*>(GlobalLock(h))){
        const size_t most=GlobalSize(h)/sizeof(wchar_t);
        for(size_t i=0;i<most&&p[i]&&out.size()<2000;++i)if(p[i]>=32)out+=p[i];
        GlobalUnlock(h);
    }
    CloseClipboard();
    return out;
}
bool toClipboard(const std::string& text){
    const HGLOBAL h=GlobalAlloc(GMEM_MOVEABLE,(text.size()+1)*sizeof(wchar_t));
    if(!h)return false;
    if(auto* p=static_cast<wchar_t*>(GlobalLock(h))){
        std::copy(text.begin(),text.end(),p);
        p[text.size()]=0;
        GlobalUnlock(h);
    }
    bool good=false;
    if(OpenClipboard(flow::window)){
        EmptyClipboard();
        good=SetClipboardData(CF_UNICODETEXT,h)!=nullptr;              // the clipboard owns it now
        CloseClipboard();
    }
    if(!good)GlobalFree(h);
    return good;
}
void watchWindow(){
    if(!before)before=reinterpret_cast<WNDPROC>(SetWindowLongPtrW(flow::window,GWLP_WNDPROC,LONG_PTR(listen)));
}
bool menuKey(){
    const bool start=startButton();
    return std::exchange(menu,false)||start;
}
int shortKey(){return std::exchange(function,0);}
void pressMenuKey(){menu=true;}
void pressShortKey(int key){function=key;}
void setPanelOrders(const std::string& letters){orders=letters;}
}
