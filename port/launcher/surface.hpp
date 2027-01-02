/** @file
 * Drawing and keyboard/mouse targets for the launcher, in logical pixels. */
#pragma once
namespace launch {
using namespace Gdiplus;
using Action=std::function<void()>;
constexpr int Width=1000,Height=686; ///< Client size before fitting the display.
constexpr DWORD bg=0x191821,panel=0x22212c,field=0x1c1b25,edge=0x464451,muted=0xbdb9cc,
    text=0xf6f3fb,accent=0xe2b4ee,ink=0x211827,good=0x89e5bd,warn=0xffc895; ///< Theme.
float scale=1;                     ///< System scale, capped at the work area.
int page=0;                        ///< Current tab, with 5 for artwork, 6 for updates and 7 for custom songs and 8 for IC cards.
int hover=-1,focus=-1,pressed=-1;  ///< Pointer and keyboard feedback.
std::unique_ptr<Bitmap> banner;     ///< Decoded header, owned until shutdown.
/** A focusable area. Optional step action supports left and right on numeric values. */
struct Target {
    RectF area;                    ///< Hit rectangle.
    Action run;                    ///< Activate with mouse, Space or Enter.
    std::function<void(int)> step; ///< Keyboard adjustment.
};
std::vector<Target> targets;       ///< Rebuilt on each draw.
/** Read the embedded PNG. Keep its stream until the source has been rendered. */
void loadBanner(){
    auto module=GetModuleHandleW(nullptr);
    auto res=FindResourceW(module,MAKEINTRESOURCEW(101),RT_RCDATA);
    if(!res)return;
    auto data=static_cast<const BYTE*>(LockResource(LoadResource(module,res)));
    ComPtr<IStream> stream;
    stream.Attach(SHCreateMemStream(data,SizeofResource(module,res)));
    if(!stream)return;
    Bitmap image(stream.Get());
    if(!image.GetHeight())return;
    int w=int(Width*scale),h=int(129*scale);
    banner=std::make_unique<Bitmap>(w,h,PixelFormat32bppPARGB);
    Graphics draw(banner.get());
    draw.SetInterpolationMode(InterpolationModeHighQualityBicubic);
    const int crop=int(image.GetHeight());
    draw.DrawImage(&image,Rect(0,0,w,h),0,(int(image.GetHeight())-crop)*42/100,int(image.GetWidth()),crop,UnitPixel);
}
/** Find the control at a client point. */
int hit(int x,int y){
    for(size_t i=0;i<targets.size();++i)if(targets[i].area.Contains(x/scale,y/scale))return int(i);
    return -1;
}
/** Request a repaint. */
void refresh(){InvalidateRect(window,nullptr,FALSE);}
/** Activate a tab. Cancel any partially captured gesture. */
void navigate(int to){
    stopAsking();
    page=to;
    hover=pressed=focus=-1;
    refresh();
}
/** The tab that a page belongs to.
 * @param at  The page.
 * @return The number of its tab. */
int tabOf(int at){return at==5?1:at==6||at==8?0:at;}
constexpr int Tabs[]={0,1,2,3,7,4};  ///< The pages of the tabs, from left to right.
/** Opaque RGB. */
Color color(DWORD c){return Color(0xff000000|c);}
/** Immediate drawing with GDI+; each call also registers the matching interactive region. */
struct View {
    Graphics& g;                   ///< Back buffer.
    /** Single-line text, ellipsized at the end. */
    void label(const Text& value,int x,int y,int w,int h,int size=16,DWORD c=text,bool bold=false,
               bool center=false,const wchar_t* face=L"Segoe UI"){
        Font f(face,float(size),bold?FontStyleBold:FontStyleRegular,UnitPixel);
        SolidBrush brush(color(c));
        StringFormat fmt(StringFormatFlagsNoWrap);
        fmt.SetLineAlignment(StringAlignmentCenter);
        fmt.SetAlignment(center?StringAlignmentCenter:StringAlignmentNear);
        fmt.SetTrimming(StringTrimmingEllipsisCharacter);
        g.DrawString(value.c_str(),-1,&f,RectF(float(x),float(y),float(w),float(h)),&fmt,&brush);
    }
    /** Text of several lines, broken at words. What does not fit is cut off, with dots at the end. */
    void paragraph(const Text& value,int x,int y,int w,int h,int size,DWORD c=text,bool middle=false){
        Font f(L"Segoe UI",float(size),FontStyleRegular,UnitPixel);
        SolidBrush brush(color(c));
        StringFormat fmt(StringFormatFlagsLineLimit);
        fmt.SetLineAlignment(middle?StringAlignmentCenter:StringAlignmentNear);
        fmt.SetTrimming(StringTrimmingEllipsisWord);
        g.DrawString(value.c_str(),-1,&f,RectF(float(x),float(y),float(w),float(h)),&fmt,&brush);
    }
    /** Segoe MDL2 glyphs supplied by Windows. */
    void icon(wchar_t ch,int x,int y,int w,int h,int size=20,DWORD c=muted){
        label(Text(1,ch),x,y,w,h,size,c,false,true,L"Segoe MDL2 Assets");
    }
    /** Rectangle with optional rounded outline. */
    void box(int x,int y,int w,int h,DWORD fill,int r=0,DWORD border=0){
        SolidBrush brush(color(fill));
        if(!r){g.FillRectangle(&brush,x,y,w,h);return;}
        GraphicsPath path;
        const int d=r*2;
        path.AddArc(x,y,d,d,180,90);path.AddArc(x+w-d,y,d,d,270,90);
        path.AddArc(x+w-d,y+h-d,d,d,0,90);path.AddArc(x,y+h-d,d,d,90,90);
        path.CloseFigure();
        g.FillPath(&brush,&path);
        if(border){Pen pen(color(border),1.f);g.DrawPath(&pen,&path);}
    }
    /** Filled dot for input indicators and switch knobs. */
    void dot(int x,int y,int radius,DWORD fill){
        SolidBrush brush(color(fill));
        g.FillEllipse(&brush,x-radius,y-radius,radius*2,radius*2);
    }
    /** Register a target; return whether it is highlighted. */
    bool target(int x,int y,int w,int h,Action a,std::function<void(int)> adjust={}){
        const int i=int(targets.size());
        targets.push_back({RectF(float(x),float(y),float(w),float(h)),std::move(a),std::move(adjust)});
        return i==hover||i==focus;
    }
    /** Standard button. */
    void button(const Text& s,int x,int y,int w,int h,Action action,bool primary=false,int size=15){
        bool hot=target(x,y,w,h,std::move(action));
        box(x,y,w,h,primary?(hot?0xf4d6ff:accent):(hot?0x393344:panel),5,hot?accent:primary?0:edge);
        label(s,x+2,y,w-4,h,size,primary?ink:text,primary,true);
    }
    /** Toggle switch. */
    void toggle(int x,int y,bool on,Action a,bool enabled=true){
        bool hot=enabled&&target(x-6,y-7,64,40,std::move(a));
        box(x,y,52,26,enabled?(on?accent:edge):panel,13,hot?text:enabled?0:edge);
        dot(x+(on?39:13),y+13,10,enabled?text:edge);
    }
    /** An option that has several mutually exclusive values. */
    void segments(int x,int y,int w,int h,std::vector<Text> labels,int current,std::function<void(int)> select){
        int n=int(labels.size());
        for(int i=0;i<n;++i){
            int xx=x+i*w/n,ww=(i+1)*w/n-i*w/n;
            bool hot=target(xx,y,ww,h,[select,i]{select(i);});
            bool chosen=i==current;
            box(xx,y,ww-3,h,chosen?accent:hot?0x393344:field,5,hot?text:chosen?0:edge);
            label(labels[i],xx,y,ww-3,h,16,chosen?ink:text,chosen,true);
        }
    }
    /** A stepper with a value bar. Click on the track to set, or use arrows for fine changes. */
    void meter(int x,int y,int w,int value,int low,int high,int by,const Text& suffix,std::function<void(int)> change){
        auto add=[=](int sign){change(std::clamp(value+sign*by,low,high));};
        button(L"−",x,y,32,30,[add]{add(-1);},false,18);
        button(L"+",x+w-32,y,32,30,[add]{add(1);},false,18);
        const int length=w-176,left=x+48;
        const int amount=std::clamp((value-low)*length/(high-low),0,length);
        const bool hot=target(left-6,y,length+12,30,[=]{
            POINT pt{};GetCursorPos(&pt);ScreenToClient(window,&pt);
            int n=int(std::lround((pt.x/scale-left)*(high-low)/length));
            change(std::clamp(low+n,low,high));
        },add);
        box(left,y+13,length,4,edge);
        if(amount)box(left,y+13,amount,4,accent);
        dot(left+amount,y+15,hot?8:6,hot?text:accent);
        label(std::to_wstring(value)+suffix,x+w-117,y,84,30,15,text,true,true);
    }
    /** Render page-specific contents. */
    void overview();
    /** Picture options, including startup-only flags. */
    void picture();
    /** Optional local artwork. */
    void artwork();
    /** Output, volumes and delays. */
    void audio();
    /** Menus and focus preferences. */
    void gameplay();
    /** Integrated controller editor. */
    void controls();
    /** Its second view: what single buttons and combinations open. */
    void shortcutRows();
    /** The player's IC cards. */
    void icCards();
    /** The newest build on GitHub. */
    void updates();
    /** Custom songs. */
    void songs();
    /** Header, tabs, selected page and footer. */
    void draw();
    /** One boolean preference. */
    void option(int y,const Text& caption,const Text& hint,const std::string& key,bool enabled=true){
        label(caption,40,y,290,45,17,enabled?text:muted,true);
        label(hint,334,y,534,45,15,muted);
        toggle(906,y+10,enabled&&options[key],[key]{setOption(key,!options[key]);},enabled);
    }
};
}
