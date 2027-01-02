/**
 * @file
 * Editor.exe makes custom songs: out of a music file, with notes, a stage and a live picture of the game itself. It lies beside Play.exe and writes the
 * `.gcsong` files that the game plays, see `port/custom/package.hpp`. An idea of our own, the original has nothing like it.
 *
 *     Editor                          opens the window
 *     Editor <song or music>          and a file
 *     Editor --mcp                    started by an AI program: lets it work in the editor that is open, see `editor/mcp.hpp`
 *     Editor --script <file>          for tests: does what the file says without anybody, see Script
 */
/** Selects the wide functions of Windows. */
#define UNICODE
/** Keeps the macros min and max of Windows out of the standard library. */
#define NOMINMAX
#include <windows.h>
#include <shlwapi.h>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <thread>
#include <utility>
#include <vector>
#include "editor/agent.hpp"
namespace editor {
void App::render(ID2D1RenderTarget* to,float w,float h){
    if(p.t!=to){forget();p.use(to);}
    scale=dpi*uiZoom;
    scale=std::min({scale,w/1180,h/660});                              // a small window shows everything smaller
    wideNow=w/scale;highNow=h/scale;
    to->SetTransform(D2D1::Matrix3x2F::Scale(scale,scale));
    drawPage();
    to->SetTransform(D2D1::Matrix3x2F::Identity());
}
void App::mouse(UINT m,float x,float y){
    if(std::abs(x-mx)+std::abs(y-my)>1)restedSince=GetTickCount64();
    mx=x;my=y;again=true;
    const auto find=[&]()->Target*{for(size_t i=targets.size();i--;)if(targets[i].has(x,y))return &targets[i];return nullptr;};
    if(m==WM_LBUTTONDOWN){
        restedSince=0;
        if(!busy.empty())return;
        if(!menu.items.empty()&&!(x>=menu.x&&x<menu.x+menu.w&&y>=menu.y&&y<menu.y+menu.h)){menu={};return;}
        auto* t=find();
        if(!field.id.empty()&&!(t&&t->cursor==IDC_IBEAM)){if(!commitField())return;}
        if(!t)return;
        held=*t;holds=true;
        const auto f=held.down;
        if(f)f(x,y);
    }else if(m==WM_MOUSEMOVE){if(holds&&held.move){const auto f=held.move;f(x,y);}}
    else if(m==WM_LBUTTONUP&&holds){
        holds=false;
        const auto t=std::exchange(held,Target{});
        if(t.up)t.up();
        if(t.click&&t.has(x,y))t.click();
    }else if(m==WM_RBUTTONDOWN&&busy.empty()&&!modal){if(auto* t=find();t&&t->right){const auto f=t->right;f();}}
}
void App::wheel(int by,bool aside){
    if(modal)return;
    again=true;
    for(size_t i=zones.size();i--;)if(const auto& z=zones[i];mx>=z.x&&my>=z.y&&mx<z.x+z.w&&my<z.y+z.h){z.roll->at=std::clamp(z.roll->at-float(by)*72,0.f,z.roll->most);return;}
    if(page==START||my<highNow-lowHigh)return;
    if(ctrl&&!aside){zoomBy(by>0?1.25f:.8f,std::clamp(mx,laneX,laneX+laneW));return;}
    scrollAt-=by*laneW/unit*.1;holdScroll();
}
void App::letter(wchar_t c){
    if(field.id.empty()||c<32||c==127)return;
    const size_t a=std::min(field.caret,field.mark),b=std::max(field.caret,field.mark);
    field.text.replace(a,b-a,1,c);field.caret=field.mark=a+1;field.wrong=false;again=true;
}
void App::key(int k,bool down,bool repeat){
    again=true;
    if(recording){
        if(k==VK_ESCAPE&&down){play(false);return;}
        if(!repeat)tap(k,down);
        return;
    }
    if(!down||!busy.empty())return;
    if(!dialog.buttons.empty()){
        if(k==VK_ESCAPE||k==VK_RETURN){const auto d=std::exchange(dialog,{});const auto f=k==VK_RETURN?d.buttons.front().second:d.buttons.back().second;f();}
        return;
    }
    if(!menu.items.empty()){if(k==VK_ESCAPE)menu={};return;}
    if(!field.id.empty()){
        const size_t n=field.text.size(),a=std::min(field.caret,field.mark),b=std::max(field.caret,field.mark);
        const auto to=[&](size_t at){field.caret=at;if(!shift)field.mark=at;};
        const auto cut=[&](size_t from,size_t end){field.text.erase(from,end-from);field.caret=field.mark=from;field.wrong=false;};
        if(k==VK_ESCAPE)field={};
        else if(k==VK_RETURN||k==VK_TAB)commitField();
        else if(k==VK_LEFT)to(field.caret?field.caret-1:0);
        else if(k==VK_RIGHT)to(std::min(n,field.caret+1));
        else if(k==VK_HOME)to(0);
        else if(k==VK_END)to(n);
        else if(k==VK_BACK){if(a!=b)cut(a,b);else if(a)cut(a-1,a);}
        else if(k==VK_DELETE){if(a!=b)cut(a,b);else if(a<n)cut(a,a+1);}
        else if(ctrl&&k=='A'){field.mark=0;field.caret=n;}
        else if(ctrl&&(k=='C'||k=='X')&&a!=b&&OpenClipboard(window)){
            const auto s=field.text.substr(a,b-a);
            EmptyClipboard();
            if(const auto g=GlobalAlloc(GMEM_MOVEABLE,(s.size()+1)*2)){std::memcpy(GlobalLock(g),s.c_str(),(s.size()+1)*2);GlobalUnlock(g);SetClipboardData(CF_UNICODETEXT,g);}
            CloseClipboard();
            if(k=='X')cut(a,b);
        }else if(ctrl&&k=='V'&&OpenClipboard(window)){
            if(const auto g=GetClipboardData(CF_UNICODETEXT)){std::wstring s=static_cast<const wchar_t*>(GlobalLock(g));GlobalUnlock(g);std::erase_if(s,[](wchar_t c){return c<32;});s.resize(std::min<size_t>(s.size(),200));field.text.replace(a,b-a,s);field.caret=field.mark=a+s.size();}
            CloseClipboard();
        }
        return;
    }
    if(ctrl){
        if(k=='N')chooseMusic();
        if(k=='O')chooseSong();
        if(!open)return;
        if(k=='S')save();
        if(k=='Z'){if(shift)step(false);else step(true);}
        if(k=='Y')step(false);
        if(k=='K')splitHere();
        if(k=='0')fitAll();
        if(k==VK_OEM_PLUS||k==VK_ADD)zoomBy(1.4f,-1);
        if(k==VK_OEM_MINUS||k==VK_SUBTRACT)zoomBy(1/1.4f,-1);
        if(k=='A'){if(tab!=TAB_NOTES)openTab(TAB_NOTES);effect=-1;for(auto& n:notes())chosen.insert(n.at);side=SIDE_PICKED;}
        if((k=='C'||k=='X')&&!chosen.empty()){copyChosen();effectCopied.reset();}
        else if((k=='C'||k=='X')&&effect>=0&&effect<int(song.moments.size())){effectCopied=song.moments[size_t(effect)];say(L"Effect copied.");}
        if(k=='X')removePicked();
        if(k=='V'){
            if(effectCopied&&!song.keeps()){auto m=*effectCopied;m.at=onGrid(head);change([&]{song.moments.push_back(m);sortMoments();});for(size_t i=0;i<song.moments.size();++i)if(song.moments[i]==m)effect=int(i);}
            else paste();
        }
        return;
    }
    if(k==VK_F1){help();return;}
    if(page==START){if(k==VK_RETURN&&!recent.empty())openAny(recent[0].file);return;}
    if(k==VK_SPACE&&!repeat)play(!player.playing());
    if(k==VK_HOME){go(0);scrollAt=0;}
    if(k==VK_END){go(song.end);scrollTo(int(song.place(head)));}
    if(k==VK_F5&&!repeat)testPlay();
    if(k=='T'&&!repeat&&side==SIDE_SONG)tapTempo();
    if(k=='L'&&!repeat)toggleLoop();
    if(tab==TAB_NOTES&&k>='0'&&k<='9'){tool=k=='0'?9:k-'1';if(!chosen.empty())retool();}
    if(k==VK_DELETE||k==VK_BACK)removePicked();
    if(k=='M')mirror();
    if(k=='R'&&!repeat){if(tab!=TAB_NOTES)openTab(TAB_NOTES);startRecording();}
    if(k==VK_ESCAPE){chosen.clear();effect=-1;}
    if(k==VK_LEFT||k==VK_RIGHT){
        const int g=(k==VK_LEFT?-1:1)*(tab==TAB_NOTES||effect>=0||!chosen.empty()?kGrids[grid].step:shift?kBeat:kBar);
        if(!chosen.empty())nudge(g);
        else if(effect>=0&&effect<int(song.moments.size()))editMoment([g](Moment& m){m.at=std::max(0,m.at+g);});
        else{go(song.seconds(std::max(0,onGrid(head)+g)));scrollTo(int(song.place(head)));}
    }
    if(k==VK_UP||k==VK_DOWN){go(head+(k==VK_UP?-4:4)*song.bar());scrollTo(int(song.place(head)));}
}
/** For tests: does what a file says, a command in each line. Nobody has to be there, and the window is never in front. */
class Script {
    std::vector<std::vector<std::string>> lines; ///< The words of each line.
    size_t at=0;                       ///< The next line.
    ULONGLONG until=0;                 ///< It waits so long.
    FILE* log=nullptr;                 ///< What came of it, `<file>.log`.
public:
    bool on=false;                     ///< There is one, so nobody is at the mouse.
    /**
     * Reads one.
     * @param file  The file with a command in each line.
     */
    void open(const wchar_t* file){
        std::ifstream in{fs::path(file)};
        for(std::string l;std::getline(in,l);){
            while(!l.empty()&&(l.back()=='\r'||l.back()==' '))l.pop_back();
            if(l.empty()||l[0]=='#')continue;
            std::vector<std::string> w;
            std::string one;
            bool quote=false;
            for(char c:l){if(c=='"')quote=!quote;else if(c==' '&&!quote){if(!one.empty())w.push_back(std::exchange(one,{}));}else one+=c;}
            if(!one.empty())w.push_back(one);
            lines.push_back(w);
        }
        on=true;
        _wfopen_s(&log,(std::wstring(file)+L".log").c_str(),L"w");
    }
    /**
     * Draws the page into a file, whatever the window shows.
     * @param a   The editor.
     * @param to  The file, a PNG.
     * @param w   Width of the picture.
     * @param h   Its height.
     */
    static void shot(App& a,const fs::path& to,int w,int h){
        ComPtr<IWICBitmap> b;ComPtr<ID2D1RenderTarget> t;
        a.p.images->CreateBitmap(UINT(w),UINT(h),GUID_WICPixelFormat32bppPBGRA,WICBitmapCacheOnLoad,&b);
        a.p.shapes()->CreateWicBitmapRenderTarget(b.Get(),D2D1::RenderTargetProperties(),&t);
        t->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
        for(int i=0;i<2;++i){                                          // the second time with the small pictures that the first one asked for
            t->BeginDraw();a.render(t.Get(),float(w),float(h));t->EndDraw();
            for(int k=0;k<300&&a.booth.left();++k)Sleep(10);
        }
        a.forget();
        ComPtr<IWICStream> s;ComPtr<IWICBitmapEncoder> e;ComPtr<IWICBitmapFrameEncode> f;
        WICPixelFormatGUID k=GUID_WICPixelFormat24bppBGR;
        a.p.images->CreateStream(&s);s->InitializeFromFilename(to.c_str(),GENERIC_WRITE);a.p.images->CreateEncoder(GUID_ContainerFormatPng,nullptr,&e);e->Initialize(s.Get(),WICBitmapEncoderNoCache);e->CreateNewFrame(&f,nullptr);
        f->Initialize(nullptr);f->SetSize(UINT(w),UINT(h));f->SetPixelFormat(&k);
        ComPtr<IWICFormatConverter> c;a.p.images->CreateFormatConverter(&c);c->Initialize(b.Get(),k,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom);
        f->WriteSource(c.Get(),nullptr);f->Commit();e->Commit();
    }
    /**
     * Does the next things.
     * @param a            The editor.
     * @param[out] result  Set to 1 when something is not as the script expects it.
     * @return False when the program shall end.
     */
    bool run(App& a,int& result){
        while(at<lines.size()){
            if(!a.busy.empty()||GetTickCount64()<until)return true;
            const auto& w=lines[at];
            const auto n=[&](size_t i){return i<w.size()?float(atof(w[i].c_str())):0.f;};
            const auto s=[&](size_t i){return i<w.size()?w[i]:std::string();};
            const auto draw=[&]{ComPtr<IWICBitmap> b;ComPtr<ID2D1RenderTarget> t;a.p.images->CreateBitmap(1600,900,GUID_WICPixelFormat32bppPBGRA,WICBitmapCacheOnLoad,&b);a.p.shapes()->CreateWicBitmapRenderTarget(b.Get(),D2D1::RenderTargetProperties(),&t);t->BeginDraw();a.render(t.Get(),1600,900);t->EndDraw();a.forget();};
            // the place with a name: `name`, or the one that begins with it
            const auto named=[&](const std::wstring& name)->std::optional<std::pair<float,float>>{
                draw();
                for(int part=0;part<2;++part)for(size_t i=a.targets.size();i--;){
                    const auto& q=a.targets[i];
                    if(part?q.name.rfind(name,0)!=0||name.empty():q.name!=name)continue;
                    const float l=std::max(q.x,q.cx),u=std::max(q.y,q.cy),x=(l+std::min(q.x+q.w,q.cx+q.cw))/2,y=(u+std::min(q.y+q.h,q.cy+q.ch))/2;
                    if(q.has(x,y))return std::pair{x,y};
                }
                return {};
            };
            const auto press=[&](float x,float y){a.mouse(WM_MOUSEMOVE,x,y);draw();a.mouse(WM_LBUTTONDOWN,x,y);draw();a.mouse(WM_LBUTTONUP,x,y);draw();};
            const auto fail=[&](const std::string& why){fprintf(log,"FAIL line %u: %s\n",unsigned(at+1),why.c_str());fflush(log);result=1;};
            if(s(0)=="live"){                                           // waits until the live picture shows the song
                static ULONGLONG began=0;
                if(!began)began=GetTickCount64();
                if(!a.live.current()&&GetTickCount64()-began<60000)return true;
                if(!a.live.current())fail("no live picture: "+a.live.says());
                fprintf(log,"live after %u ms\n",unsigned(GetTickCount64()-began));
                began=0;
            }else if(s(0)=="trial"){static ULONGLONG began=0;if(!began)began=GetTickCount64();if(a.trial&&GetTickCount64()-began<ULONGLONG(n(1)))return true;fprintf(log,"test play %s after %u ms\n",a.trial?"still runs":"over",unsigned(GetTickCount64()-began));began=0;if(a.trial){TerminateProcess(a.trial,0);}}
            else if(s(0)=="open")a.openAny(fs::path(std::u8string(w[1].begin(),w[1].end())));
            else if(s(0)=="wait")until=GetTickCount64()+ULONGLONG(n(1));
            else if(s(0)=="until"){std::error_code e;if(!fs::exists(fs::path(s(1)),e))return true;} // a file is there
            else if(s(0)=="click"||s(0)=="ctrlclick"||s(0)=="shiftclick"){a.ctrl=s(0)[0]=='c'&&s(0)[1]=='t';a.shift=s(0)[0]=='s';draw();press(n(1),n(2));a.ctrl=a.shift=false;}
            else if(s(0)=="press"||s(0)=="shiftpress"){a.shift=s(0)[0]=='s';if(const auto q=named(wide(s(1))))press(q->first,q->second);else fail("nothing is called "+s(1));a.shift=false;}
            else if(s(0)=="monkey"){                                    // seed, count: somebody who presses anything
                static int left=-1;
                static std::mt19937 dice;
                if(left<0){left=int(n(2));dice.seed(unsigned(n(1)));}
                while(left>0&&a.busy.empty()){
                    --left;
                    draw();
                    if(a.targets.empty()||a.page==START){if(a.page==START&&!a.dialog.buttons.empty())a.key(VK_ESCAPE,true,false);else if(a.page==START&&!a.open)return true;}
                    const auto& q=a.targets[dice()%a.targets.size()];
                    const float l=std::max(q.x,q.cx),u=std::max(q.y,q.cy),x=l+(std::min(q.x+q.w,q.cx+q.cw)-l)*float(dice()%100)/100,y=u+(std::min(q.y+q.h,q.cy+q.ch)-u)*float(dice()%100)/100;
                    if(q.name==L"Close the song"||q.name==L"Recent songs"||q.name==L"Open..."||q.name==L"Discard")continue;
                    a.shift=dice()%12==0;a.ctrl=dice()%12==0;
                    switch(dice()%8){
                    case 0:a.mouse(WM_MOUSEMOVE,x,y);a.mouse(WM_RBUTTONDOWN,x,y);break;
                    case 1:a.mouse(WM_MOUSEMOVE,x,y);a.wheel(int(dice()%7)-3);break;
                    case 2:{const int k=std::array{VK_DELETE,VK_LEFT,VK_RIGHT,VK_UP,VK_DOWN,VK_ESCAPE,VK_RETURN,int('M'),int('1'),int('9'),int('L'),VK_HOME,VK_END,VK_TAB,int('Z'),int('Y'),int('C'),int('V'),int('K'),int('0'),int('A')}[dice()%21];if(k>='A'&&k!='M'&&k!='L')a.ctrl=true;a.key(k,true,false);break;}
                    case 3:for(int i=0;i<4;++i)a.letter(wchar_t(L"0123456789abcxyz:.|"[dice()%19]));break;
                    case 4:{a.mouse(WM_MOUSEMOVE,x,y);draw();a.mouse(WM_LBUTTONDOWN,x,y);for(int i=0;i<4;++i){draw();a.mouse(WM_MOUSEMOVE,x+float(int(dice()%400)-200),y+float(int(dice()%120)-60));}draw();a.mouse(WM_LBUTTONUP,x+20,y);break;}
                    default:press(x,y);
                    }
                    a.shift=a.ctrl=false;
                    if(a.recording)a.stopRecording();
                    for(auto& k:a.song.sections)if(k.bar<0||k.bar>=a.song.bars()){fail("a section lies outside of the song");left=0;}
                    for(size_t k=1;k<a.song.sections.size();++k)if(a.song.sections[k].bar<=a.song.sections[k-1].bar){fail("the sections are not in order");left=0;}
                    if(a.song.sections.empty()||a.song.sections[0].bar){fail("the song does not begin with a section");left=0;}
                }
                if(left>0)return true;
                left=-1;
            }
            else if(s(0)=="there"){if(!named(wide(s(1))))fail("nothing is called "+s(1));}
            else if(s(0)=="lane"||s(0)=="lanedrag"||s(0)=="laneright"){  // note|effect|section|ruler, from place, to place, shift|up|frame: presses or drags in the timeline
                draw();
                const float y=s(1)=="note"?a.noteY+a.noteH/2:s(1)=="effect"?a.noteY-26:s(1)=="section"?a.noteY-55:a.noteY-120,x=a.X(n(2));
                if(s(0)=="lane")press(x,y);
                else if(s(0)=="laneright"){a.mouse(WM_MOUSEMOVE,x,y);draw();a.mouse(WM_RBUTTONDOWN,x,y);draw();}
                else{
                    const float to=a.X(n(3)),y0=s(4)=="frame"?y+34:y,y1=s(4)=="frame"?y-34:s(4)=="up"?y-50:y;
                    a.shift=s(4)=="shift";
                    draw();a.mouse(WM_MOUSEMOVE,x,y0);draw();a.mouse(WM_LBUTTONDOWN,x,y0);
                    for(int i=1;i<=8;++i){draw();a.mouse(WM_MOUSEMOVE,x+(to-x)*float(i)/8,y0+(y1-y0)*float(i)/8);}
                    draw();a.mouse(WM_LBUTTONUP,to,y1);a.shift=false;draw();
                }
            }else if(s(0)=="stock"){                                    // takes all small pictures that are missing: scenes, objects, or arcade <passage>
                static ULONGLONG began=0;
                if(!began){
                    began=GetTickCount64();a.booth.allowed=true;
                    std::vector<std::string> k;
                    if(s(1)=="scenes")for(int i=0;i<kSceneCount;++i)k.push_back("s:"+std::to_string(i));
                    else if(s(1)=="only")k.assign(w.begin()+2,w.end());
                    else if(s(1)=="objects")for(auto& o:kObjects)k.push_back("o:"+std::string(o.name));
                    else for(auto& q:kArcade)k.push_back("a:"+std::string(q.chart)+":"+std::to_string(q.takes[std::clamp(int(n(2)),0,2)]));
                    a.booth.stock(k);
                }
                if(a.booth.left())return true;
                fprintf(log,"stock %s after %u ms, %s\n",s(1).c_str(),unsigned(GetTickCount64()-began),a.booth.told.c_str());began=0;
            }
            else if(s(0)=="zoom"){a.setZoom(n(1));draw();}
            else if(s(0)=="right"){draw();a.mouse(WM_RBUTTONDOWN,n(1),n(2));draw();}
            else if(s(0)=="drag"||s(0)=="shiftdrag"){a.shift=s(0)[0]=='s';draw();a.mouse(WM_MOUSEMOVE,n(1),n(2));draw();a.mouse(WM_LBUTTONDOWN,n(1),n(2));for(int i=1;i<=8;++i){draw();a.mouse(WM_MOUSEMOVE,n(1)+(n(3)-n(1))*float(i)/8,n(2)+(n(4)-n(2))*float(i)/8);}draw();a.mouse(WM_LBUTTONUP,n(3),n(4));a.shift=false;draw();}
            else if(s(0)=="key"||s(0)=="ctrl"||s(0)=="keydown"||s(0)=="keyup"){const int k=s(1).size()==1?std::toupper(s(1)[0]):atoi(s(1).c_str());a.ctrl=s(0)=="ctrl";if(s(0)!="keyup")a.key(k,true,false);if(s(0)!="keydown")a.key(k,false,false);a.ctrl=false;draw();}
            else if(s(0)=="type"){for(wchar_t c:wide(s(1)))a.letter(c);}
            else if(s(0)=="wheel"){a.mouse(WM_MOUSEMOVE,n(1),n(2));a.ctrl=s(4)=="ctrl";a.wheel(int(n(3)));a.ctrl=false;draw();}
            else if(s(0)=="turn")a.turn(Page(int(n(1))));
            else if(s(0)=="level"){a.level=int(n(1));a.refreshClicks();}
            else if(s(0)=="go"){a.go(n(1));draw();a.scrollTo(int(a.song.place(a.head)));}
            else if(s(0)=="saveas"){a.file=fs::path(std::u8string(w[1].begin(),w[1].end()));a.save();}
            else if(s(0)=="shot")shot(a,fs::path(s(1)),w.size()>2?int(n(2)):1600,w.size()>3?int(n(3)):900);
            else if(s(0)=="speed"){                                     // how long a picture takes in a window
                ComPtr<ID2D1HwndRenderTarget> t;
                RECT q{};GetClientRect(a.window,&q);
                a.p.shapes()->CreateHwndRenderTarget(D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT,D2D1::PixelFormat(),96,96),D2D1::HwndRenderTargetProperties(a.window,D2D1::SizeU(UINT(q.right),UINT(q.bottom)),D2D1_PRESENT_OPTIONS_IMMEDIATELY),&t);
                LARGE_INTEGER b,e,f;
                QueryPerformanceFrequency(&f);
                for(int i=0;i<10;++i){t->BeginDraw();a.render(t.Get(),float(q.right),float(q.bottom));t->EndDraw();}
                QueryPerformanceCounter(&b);
                for(int i=0;i<100;++i){t->BeginDraw();a.render(t.Get(),float(q.right),float(q.bottom));t->EndDraw();}
                QueryPerformanceCounter(&e);
                fprintf(log,"page %d, %ld x %ld: %.2f ms a picture, %d small ones\n",a.page,q.right,q.bottom,double(e.QuadPart-b.QuadPart)*10/double(f.QuadPart),int(std::count_if(a.shots.begin(),a.shots.end(),[](auto& s){return s.second!=nullptr;})));
                a.forget();
            }else if(s(0)=="guard"){a.guardNext=0;a.guardSong();}
            else if(s(0)=="play")a.play(n(1)>0);
            else if(s(0)=="rate"){a.speed=n(1);a.player.speed=n(1);}
            else if(s(0)=="clock"){LARGE_INTEGER b,f;QueryPerformanceCounter(&b);QueryPerformanceFrequency(&f);fprintf(log,"clock %.4f head %.4f playing %d\n",double(b.QuadPart)/double(f.QuadPart),a.player.now(),a.player.playing());}
            else if(s(0)=="game")a.intoGame();
            else if(s(0)=="test")a.testPlay();
            else if(s(0)=="say"){                                       // what there is, for the tests
                fprintf(log,"page %d, title \"%s\", tempo %g, first %.4f, shift %.4f, head %.3f, sections %u, chosen %u, undo %u, redo %u, dirty %d, effects %u, scroll %.1f, dialog \"%s\", notice \"%s\", live \"%s\"\n",a.page,a.song.title.c_str(),a.song.tempo,a.song.first,a.song.shift(),a.head,unsigned(a.song.sections.size()),unsigned(a.chosen.size()),unsigned(a.past.size()),unsigned(a.future.size()),a.dirty,unsigned(a.song.moments.size()),a.scrollAt,utf8(a.dialog.title+L": "+a.dialog.text).c_str(),utf8(a.notice).c_str(),a.live.says().c_str());
                for(int d=0;d<4;++d)fprintf(log,"  %s %d: %d notes, %u problems\n",kLevelNames[d],levelOf(a.song,d),countNotes(a.song.notes[d]),unsigned(a.problems[d].size()));
            }else if(s(0)=="notes")fprintf(log,"notes %s\n",notesText(a.song.notes[a.level]).c_str());
            else if(s(0)=="project")fprintf(log,"project %s\n",projectText(a.song,a.sound).c_str());
            else if(s(0)=="expect"){                                    // expect notes|chosen|sections|undo <number>, expect text <part of the notes>
                const double want=atof(s(2).c_str());
                const std::string what=s(1);
                const double have=what=="notes"?countNotes(a.song.notes[a.level]):what=="chosen"?double(a.chosen.size()):what=="sections"?double(a.song.sections.size()):what=="effects"?double(a.song.moments.size()):what=="effect"?double(a.effect):what=="section"?double(a.sectionA):what=="undo"?double(a.past.size()):what=="problems"||what=="hints"?double(std::count_if(a.problems[a.level].begin(),a.problems[a.level].end(),[&](auto& q){return q.stops==(what=="problems");})):what=="page"?a.page:what=="tempo"?a.song.tempo:what=="dirty"?a.dirty:what=="dialog"?double(!a.dialog.buttons.empty()):0;
                if(what=="text"){if((" "+notesText(a.song.notes[a.level])+" ").find(" "+s(2)+" ")==std::string::npos)fail("no note "+s(2)+" in "+notesText(a.song.notes[a.level]).substr(0,300));}
                else if(std::abs(have-want)>1e-3)fail(what+" is "+num(have)+", not "+num(want));
            }else fail("what is "+s(0)+"?");
            fprintf(log,"done %u %s\n",unsigned(at+1),s(0).c_str());fflush(log);
            ++at;
        }
        if(!a.busy.empty())return true;
        fprintf(log,"END\n");fclose(log);log=nullptr;
        return false;
    }
};
App app;                               ///< The editor.
Agent agent(app);                      ///< What an AI program does in it.
Script script;                         ///< What a test wants from it.
/**
 * Handles the messages of the window.
 * @param h  The window.
 * @param m  The message.
 * @param w  Its first value.
 * @param l  Its second one.
 * @return What Windows wants to know.
 */
LRESULT CALLBACK procedure(HWND h,UINT m,WPARAM w,LPARAM l){
    const auto px=[&](LPARAM v){return std::pair{float(GET_X_LPARAM(v))/app.scale,float(GET_Y_LPARAM(v))/app.scale};};
    if(script.on&&((m>=WM_MOUSEFIRST&&m<=WM_MOUSELAST)||(m>=WM_KEYFIRST&&m<=WM_KEYLAST)))return 0;
    switch(m){
    case WM_ERASEBKGND:return 1;
    case WM_PAINT:{PAINTSTRUCT s;BeginPaint(h,&s);EndPaint(h,&s);app.again=true;return 0;}
    case WM_SIZE:app.again=true;return 0;
    case WM_GETMINMAXINFO:{RECT r{0,0,1000,600};AdjustWindowRectEx(&r,WS_OVERLAPPEDWINDOW,FALSE,0);reinterpret_cast<MINMAXINFO*>(l)->ptMinTrackSize={r.right-r.left,r.bottom-r.top};return 0;}
    case WM_LBUTTONDOWN:SetCapture(h);[[fallthrough]];
    case WM_MOUSEMOVE:case WM_LBUTTONUP:case WM_RBUTTONDOWN:{
        app.shift=(w&MK_SHIFT)!=0;app.ctrl=(w&MK_CONTROL)!=0;
        if(m==WM_LBUTTONUP)ReleaseCapture();
        const auto [x,y]=px(l);
        app.mouse(m,x,y);
        if(m==WM_MOUSEMOVE){TRACKMOUSEEVENT t{sizeof t,TME_LEAVE,h,0};TrackMouseEvent(&t);}
        return 0;
    }
    case WM_MOUSELEAVE:app.mx=app.my=-1000;app.again=true;return 0;
    case WM_SETCURSOR:
        if(LOWORD(l)==HTCLIENT){
            const wchar_t* c=app.busy.empty()?IDC_ARROW:IDC_WAIT;
            if(app.holds)c=app.held.cursor;else for(size_t i=app.targets.size();i--;)if(app.targets[i].has(app.mx,app.my)){c=app.targets[i].cursor;break;}
            SetCursor(LoadCursorW(nullptr,c));
            return TRUE;
        }
        break;
    case WM_MOUSEHWHEEL:app.wheel(GET_WHEEL_DELTA_WPARAM(w)>0?-1:1,true);return 0;
    case WM_MOUSEWHEEL:app.ctrl=(w&MK_CONTROL)!=0;app.wheel(GET_WHEEL_DELTA_WPARAM(w)>0?std::max(1,GET_WHEEL_DELTA_WPARAM(w)/120):std::min(-1,GET_WHEEL_DELTA_WPARAM(w)/120));return 0;
    case WM_KEYDOWN:case WM_KEYUP:{
        app.shift=GetKeyState(VK_SHIFT)<0;app.ctrl=GetKeyState(VK_LCONTROL)<0;
        int k=int(w);
        if(k==VK_CONTROL&&(l>>24&1))k=VK_RCONTROL;
        app.key(k,m==WM_KEYDOWN,(l>>30&1)!=0);
        return 0;
    }
    case WM_CHAR:if(!(GetKeyState(VK_LCONTROL)<0&&GetKeyState(VK_RMENU)>=0))app.letter(wchar_t(w));return 0;
    case WM_SYSCOMMAND:if((w&0xfff0)==SC_KEYMENU&&!l)return 0;break;
    case WM_DROPFILES:{
        wchar_t f[2048]{};
        DragQueryFileW(HDROP(w),0,f,2048);DragFinish(HDROP(w));
        if(*f&&app.busy.empty()){app.menu={};app.dialog={};SetForegroundWindow(h);app.openAny(f);}
        return 0;
    }
    case App::WM_DONE:app.finishWork();return 0;
    case App::WM_RECENT:{std::lock_guard g(app.recentLock);app.recent=std::move(app.recentNew);app.recentNew.clear();app.again=true;return 0;}
    case App::WM_PICTURE:app.again=true;return 0;
    case App::WM_AGENT:return 0;                                       // the loop looks for it
    case WM_CLOSE:if(app.busy.empty())app.leave([]{app.quits=true;});return 0;
    case WM_DESTROY:app.quits=true;return 0;
    }
    return DefWindowProcW(h,m,w,l);
}
/**
 * Runs the editor.
 * @param instance  This program.
 * @param file      A song or a sound file to begin with, or NULL.
 * @param show      How Windows wants the window to be shown.
 * @return The exit code.
 */
int run(HINSTANCE instance,const wchar_t* file,int show){
    app.game.find();
    ArcadeShelf::get().use(app.game.base,app.game.update);
    wchar_t dir[MAX_PATH];
    GetTempPathW(MAX_PATH,dir);
    app.temp=fs::path(dir)/(L"GC-Editor-"+std::to_wstring(GetCurrentProcessId()));
    app.p.begin();
    {                                                                  // folders of editors that did not end well
        std::error_code e;
        for(auto& f:fs::directory_iterator(dir,e)){
            const auto n=f.path().filename().wstring();
            if(n.rfind(L"GC-Editor-",0)!=0)continue;
            const HANDLE other=OpenProcess(SYNCHRONIZE,FALSE,DWORD(_wtoi(n.c_str()+10)));
            const bool runs=other&&WaitForSingleObject(other,0)==WAIT_TIMEOUT;
            if(other)CloseHandle(other);
            std::error_code x;
            if(!runs)fs::remove_all(f.path(),x);
        }
    }
    WNDCLASSEXW c{sizeof c};
    c.lpfnWndProc=procedure;c.hInstance=instance;c.lpszClassName=L"GC4MAX.PC.Editor";c.hIcon=LoadIconW(instance,MAKEINTRESOURCEW(102));c.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    RegisterClassExW(&c);
    RECT area{};
    SystemParametersInfoW(SPI_GETWORKAREA,0,&area,0);
    const float dpi=float(GetDpiForSystem())/96;
    if(!script.on)app.dpi=dpi;
    app.readView();
    RECT r{0,0,LONG(1600*dpi),LONG(900*dpi)};
    AdjustWindowRectEx(&r,WS_OVERLAPPEDWINDOW,FALSE,0);
    const int w=std::min(r.right-r.left,area.right-area.left),h=std::min(r.bottom-r.top,area.bottom-area.top);
    app.window=CreateWindowExW(script.on?WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW:0,c.lpszClassName,L"Song editor",WS_OVERLAPPEDWINDOW,area.left+(area.right-area.left-w)/2,area.top+(area.bottom-area.top-h)/2,w,h,nullptr,nullptr,instance,nullptr);
    if(!app.window)return 1;
    DragAcceptFiles(app.window,TRUE);
    app.live.begin(app.game,app.temp);
    app.booth.allowed=!script.on;
    app.booth.begin(app.game,app.temp,app.p.images.Get(),app.window,App::WM_PICTURE,app.live.job);
    agent.begin();
    app.player.silent=script.on;
    app.readRecent();
    app.guardBegin();
    if(!script.on){ShowWindow(app.window,show==SW_SHOWDEFAULT||show==SW_SHOWNORMAL?SW_SHOWMAXIMIZED:show);UpdateWindow(app.window);}
    ComPtr<ID2D1HwndRenderTarget> target;
    if(file&&*file)app.openAny(file);
    int result=0;
    LONG shown=0;
    while(!app.quits){
        MSG m;
        while(PeekMessageW(&m,nullptr,0,0,PM_REMOVE)){TranslateMessage(&m);DispatchMessageW(&m);}
        app.finishWork();
        if(app.quits)break;
        agent.step();
        if(app.trial&&WaitForSingleObject(app.trial,0)==WAIT_OBJECT_0){CloseHandle(app.trial);app.trial=nullptr;app.again=true;if(!script.on)SetForegroundWindow(app.window);}
        if(app.open){
            if(app.player.playing()){
                app.head=app.player.now();
                if((app.stopAt>0&&app.head>=app.stopAt)||app.head>=app.song.end){const bool stop=app.stopAt>0;app.play(false);if(!stop)app.head=app.song.end;}
                if(!app.holds)app.scrollTo(int(app.song.place(app.head)));
                app.again=true;
            }
            if(!app.trial)app.live.frame(app.level,app.peek?*app.peek:app.player.playing()?app.head:std::max(app.head,std::min(2.,app.song.end)),app.player.playing()); // the game begins with a white picture
            if(app.live.count()!=shown){shown=app.live.count();app.again=true;}
        }
        if(app.offers&&app.busy.empty()&&app.dialog.buttons.empty()){app.offers=false;app.rescue();} // also when it was started with a song, once that is open
        app.guardSong();
        if(!app.busy.empty()||!app.field.id.empty()||(app.noticeUntil&&GetTickCount64()<app.noticeUntil+100)||(app.restedSince&&GetTickCount64()-app.restedSince<700))app.again=true;
        static bool wasCurrent=false;
        if(const bool now=app.live.current();now!=wasCurrent){wasCurrent=now;app.again=true;}
        if(script.on){
            if(!script.run(app,result))break;
            MsgWaitForMultipleObjects(0,nullptr,FALSE,5,QS_ALLINPUT);
            continue;
        }
        if(app.again&&!IsIconic(app.window)){
            app.again=false;
            RECT q{};
            GetClientRect(app.window,&q);
            const auto size=D2D1::SizeU(UINT(std::max(1l,q.right)),UINT(std::max(1l,q.bottom)));
            if(!target&&FAILED(app.p.shapes()->CreateHwndRenderTarget(D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT,D2D1::PixelFormat(),96,96),D2D1::HwndRenderTargetProperties(app.window,size),&target))){Sleep(100);continue;}
            if(target->GetPixelSize().width!=size.width||target->GetPixelSize().height!=size.height)target->Resize(size);
            target->BeginDraw();
            app.render(target.Get(),float(size.width),float(size.height));
            if(target->EndDraw()==D2DERR_RECREATE_TARGET){app.forget();target.Reset();app.again=true;}
        }else MsgWaitForMultipleObjects(0,nullptr,FALSE,10,QS_ALLINPUT);
    }
    agent.end();
    app.player.pause();
    app.booth.end();
    app.live.end();
    if(!script.on||!app.dirty)app.unguard();else if(app.guard.joinable())app.guard.join();
    if(app.job.joinable())app.job.join();
    if(app.recentJob.joinable())app.recentJob.join();
    target.Reset();
    std::error_code e;
    for(int i=0;i<20&&fs::exists(app.temp,e);++i){fs::remove_all(app.temp,e);if(e)Sleep(50);}
    return result;
}
}
/**
 * Where Windows starts the program.
 * @param instance  This program.
 * @param show      How Windows wants the window to be shown.
 * @return The exit code.
 */
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR,int show){
    SetProcessDPIAware();
    (void)CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    int n=0;
    wchar_t** v=CommandLineToArgvW(GetCommandLineW(),&n);
    if(n>1&&!wcscmp(v[1],L"--mcp")){std::wstring rest;for(int i=2;i<n;++i)rest+=L" \""+std::wstring(v[i])+L"\"";ExitProcess(UINT(editor::Bridge().run(rest)));}
    const wchar_t* file=nullptr;
    if(n==3&&!wcscmp(v[1],L"--script"))editor::script.open(v[2]);
    else if(n>1)file=v[1];
    const int result=editor::run(instance,file,show);
    ExitProcess(UINT(result));                                         // without waiting for what Windows still has to clean up
}
