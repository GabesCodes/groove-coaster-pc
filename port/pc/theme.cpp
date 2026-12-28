/** @file The PC menu backgrounds, lettering and selection strips. */
#include "theme.hpp"
#include "wide.hpp"
#include <objidl.h>
namespace Gdiplus{using std::max;using std::min;}
#include <gdiplus.h>

namespace pc::theme {
namespace {
using namespace Gdiplus;
/**
 * One gradient, optionally clipped to a polygon.
 * @param s  Sheet to draw on.
 * @param x  Horizontal position in pixels.
 * @param y  Vertical position in pixels.
 * @param w  Width in pixels.
 * @param h  Height in pixels.
 * @param a  First ARGB color.
 * @param b  Last ARGB color.
 * @param vertical  Blend downwards instead of across.
 * @param points  Polygon corners or empty for a rectangle.
 * @param border  ARGB outline or zero for none.
 * @param thickness  Width of outline.
 */
void band(Sheet& s,float x,float y,float w,float h,unsigned a,unsigned b,bool vertical=false,
          std::initializer_list<PointF> points={},unsigned border=0,float thickness=1){
    LinearGradientBrush brush(PointF(x-1,y-1),vertical?PointF(x-1,y+h+1):PointF(x+w+1,y-1),Color(a),Color(b));
    auto& g=s.graphics();
    if(!points.size()){g.FillRectangle(&brush,x,y,w,h);return;}
    g.FillPolygon(&brush,points.begin(),int(points.size()));
    if(border){
        Pen pen(Color(border),thickness);
        pen.SetLineJoin(LineJoinRound);
        g.DrawPolygon(&pen,points.begin(),int(points.size()));
    }
}
/** The game's score typeface, private to the menus. Keep the bytes for the lifetime of the family. */
struct Numerals {
    std::vector<char> data;        ///< Original typeface in memory.
    PrivateFontCollection fonts;   ///< Never installed in Windows.
    FontFamily face;               ///< Empty if unavailable.
    /** Read once, on entering Records. */
    Numerals(){
        int found=0;
        if(flow::readFile("data/font/topspeed2.ttf",data)&&!data.empty()&&
           fonts.AddMemoryFont(data.data(),int(data.size()))==Ok)fonts.GetFamilies(1,&face,&found);
    }
};
/**
 * Center the capitals on the given line. Compress long captions only as far as is legible.
 * @param s  Sheet to draw on.
 * @param text  Caption to draw.
 * @param x  Horizontal position in pixels.
 * @param y  Vertical position in pixels.
 * @param size  Size in pixels.
 * @param width  Available width in pixels.
 * @param color  ARGB tint.
 * @param side  Alignment about x.
 * @param stroke  Width of the white keyline.
 * @param light  Use the thin heading face.
 * @param custom  Optional typeface for numbers.
 */
void label(Sheet& s,const std::wstring& text,float x,float y,float size,float width,unsigned color,
           Side side=SIDE_LEFT,float stroke=0,bool light=false,const FontFamily* custom=nullptr){
    if(text.empty())return;
    static const FontFamily normal(L"Segoe UI"),thin(L"Segoe UI Light"),jp(L"Yu Gothic UI");
    const bool japanese=std::any_of(text.begin(),text.end(),[](wchar_t c){return c>=0x2e80;});
    const auto* family=custom?custom:japanese?&jp:light?&thin:&normal;
    const int style=light||custom?FontStyleRegular:FontStyleBold;
    if(!family->IsAvailable())family=FontFamily::GenericSansSerif();
    GraphicsPath path,capital;
    const auto* format=StringFormat::GenericTypographic();
    path.AddString(text.c_str(),-1,family,style,size,PointF(0,0),format);
    capital.AddString(custom?L"0":L"H",-1,family,style,size,PointF(0,0),format);
    RectF bounds,cap;
    path.GetBounds(&bounds);
    capital.GetBounds(&cap);
    if(bounds.Width<=0||bounds.Width>width*1.6f){
        s.write(text,x,y-size*.65f,size,color,side,!light,width);
        return;
    }
    const float scale=std::min(light?1.13f:1.f,width/bounds.Width);
    const float offset=side==SIDE_LEFT?0:side==SIDE_RIGHT?1:.5f;
    Matrix move(scale,0,0,1,x-(bounds.X+offset*bounds.Width)*scale,y-cap.Y-cap.Height/2);
    path.Transform(&move);
    if(stroke){
        Pen pen(Color(PAINT_WHITE),stroke*2);
        pen.SetLineJoin(LineJoinRound);
        s.graphics().DrawPath(&pen,&path);
    }
    SolidBrush brush{Color(color)};
    s.graphics().FillPath(&brush,&path);
}
/** Uppercase Latin headings. */
std::wstring capitals(std::wstring text){
    for(auto& c:text)if(c>=L'a'&&c<=L'z')c=wchar_t(c-L'a'+L'A');
    return text;
}
/**
 * The white rosette behind the cursor.
 * @param s  Sheet to draw on.
 * @param x  Horizontal position in pixels.
 * @param y  Vertical position in pixels.
 * @param size  Size in pixels.
 */
void orbit(Sheet& s,float x,float y,float size){
    auto& g=s.graphics();
    const auto state=g.Save();
    g.TranslateTransform(x,y);
    Pen pen(Color(0x48ffffff),.85f);
    for(int i=0;i<18;++i){
        g.DrawEllipse(&pen,-size,-size*.62f,size*2,size*1.24f);
        g.RotateTransform(10);
    }
    g.Restore(state);
}
/**
 * Alternating blue and purple lines of the title.
 * @param s  Sheet to draw on.
 * @param x  Horizontal position in pixels.
 * @param y  Vertical position in pixels.
 * @param w  Width in pixels.
 * @param h  Height in pixels.
 */
void stripes(Sheet& s,float x,float y,float w,float h){
    for(int i=0;i<9;++i)band(s,x,y+h*i/9,w,h/9+1,i%2?0xff303099:0xff4110ac,i%2?0xff22216b:0xff27065d);
    band(s,x,y+h/3,w,h/3,0x00190765,0xff0c073f);
}
/**
 * The page behind the lists. Draw only once, including the fine lines.
 * @param s  Sheet to draw on.
 */
void backdrop(Sheet& s){
    // All of it reaches over the edges, whose outermost pixels would otherwise be half transparent.
    band(s,-2,0,724,1280,0xff322797,0xffdf6082,true);
    s.box(-2,-2,724,4,0xff4110ac);s.box(-2,1278,724,4,0xffc23778);
    orbit(s,390,546,235);
    stripes(s,-2,0,724,119);
    band(s,-2,1155,724,125,0xff43134a,0xffc23778,true);
    for(int i=0;i<5;++i)s.box(-2,1162.f+i*23,724,11,0x30200944);
    s.box(-2,1155,724,1,PAINT_WHITE);
}
/**
 * A white-edged orange cursor tip.
 * @param s  Sheet to draw on.
 * @param x  Horizontal position in pixels.
 * @param y  Vertical position in pixels.
 * @param direction  One for down or minus one for up.
 */
void pointer(Sheet& s,float x,float y,float direction){
    band(s,x-12,y-14,24,28,0xffff7200,0xffffbd56,true,{{x-12,y},{x+12,y},{x,y+direction*13}},PAINT_WHITE,1.6f);
}
/**
 * A row of the arcade menu, with a pointed luminous frame for the selection.
 * @param s  Sheet to draw on.
 * @param x  Horizontal position in pixels.
 * @param y  Vertical position in pixels.
 * @param w  Width in pixels.
 * @param h  Height in pixels.
 * @param selected  Whether this row has the cursor.
 */
void ribbon(Sheet& s,float x,float y,float w,float h,bool selected){
    const float end=x+w,bottom=y+h,tip=selected?28.f:0.f;
    const std::initializer_list<PointF> shape={{x,y},{end-tip,y},{end,y+h/2},{end-tip,bottom},{x,bottom}};
    if(selected){
        for(float glow:{13.f,8.f,5.f})band(s,x,y,w,h,0,0,false,shape,0x44ff4dab,glow);
    }
    band(s,x,y,w,h,selected?0xffffeff9:0xd2c07dfd,selected?0xffcb2cff:0xd4e0d4ea,false,shape,PAINT_WHITE,selected?2.f:1.f);
    band(s,x,y,w,h,0x48ffffff,0x08ffffff,false,{{x,y},{x+w*.34f,y},{x+w*.34f+h*.79f,bottom},{x,bottom}});
    if(!selected)return;
    band(s,x,y,w,h,0x88ff9dde,0x66ff8ccd,false,{{x,y+h*.48f},{end-15,y+h*.48f},{end-2,y+h/2},{end-29,bottom-2},{x,bottom-2}});
    s.box(x,y+3,w-tip,2,0xfffc44ac);
    s.box(x,bottom-5,w-tip,2,0xfffc44ac);
    pointer(s,x+w*.78f,y-6,-1);
    pointer(s,x+w*.78f,bottom+6,1);
}
bool withFigure=false;             ///< See figureWanted().
/** Seine with her normal eyes and mouth, as in NavigatorWindow::Draw() for navigator 33. NULL without her files. */
Bitmap* seine(){
    static const auto portrait=[]{
        std::vector<char> base,face;
        // These two original surfaces use uncompressed BGRA, one level, with a 128-byte DDS header.
        const auto load=[](const char* path,std::vector<char>& bytes,int size){
            if(!flow::readFile(path,bytes)||bytes.size()!=128+size_t(size)*size*4||memcmp(bytes.data(),"DDS ",4))return false;
            unsigned header[32];
            memcpy(header,bytes.data(),128);
            return header[3]==unsigned(size)&&header[4]==unsigned(size)&&header[22]==32&&header[23]==0xff0000;
        };
        if(!load("data/2d_boost/navigator/034_seine/base.dds",base,512)||
           !load("data/2d_boost/navigator/034_seine/face.dds",face,1024))return std::unique_ptr<Bitmap>{};
        Bitmap body(512,512,2048,PixelFormat32bppARGB,reinterpret_cast<BYTE*>(base.data()+128));
        Bitmap expressions(1024,1024,4096,PixelFormat32bppARGB,reinterpret_cast<BYTE*>(face.data()+128));
        auto result=std::make_unique<Bitmap>(512,512,PixelFormat32bppPARGB);
        Graphics g(result.get());
        g.DrawImage(&body,0,0,512,512);
        const Rect place(493-(720-512),805-(1280-512),180,180);
        g.DrawImage(&expressions,place,0,360,180,180,UnitPixel);
        g.DrawImage(&expressions,place,180,180,180,180,UnitPixel);
        return result;
    }();
    return portrait.get();
}
/**
 * Draws her in the corner of a page. In a wide window she stands at its edge instead.
 * @param s  Sheet to draw on.
 */
void navigator(Sheet& s){
    withFigure=true;
    if(!wideNow()&&seine())s.graphics().DrawImage(seine(),344,904,376,376);
}
}
const std::vector<unsigned>& figure(int& size){
    size=512;
    static const auto dots=[]{
        std::vector<unsigned> out;
        BitmapData from{};
        const Rect all(0,0,512,512);
        if(!seine()||seine()->LockBits(&all,ImageLockModeRead,PixelFormat32bppPARGB,&from)!=Ok)return out;
        out.resize(512*512);
        for(int y=0;y<512;++y)memcpy(&out[size_t(y)*512],static_cast<const char*>(from.Scan0)+y*from.Stride,512*4);
        seine()->UnlockBits(&from);
        return out;
    }();
    return dots;
}
bool figureWanted(){return withFigure;}
void page(Sheet& s,const std::wstring& title){
    static Sheet background;
    static const bool ready=(backdrop(background),true);
    (void)ready;
    s.copyFrom(background);
    withFigure=false;
    label(s,capitals(title),694,59,34,665,PAINT_WHITE,SIDE_RIGHT,0,true);
}
void strip(Sheet& s,float y,float h,bool focus,float x,float w){
    const float end=x+w;
    band(s,x,y,w,h,focus?0xff8d166f:0xec21134d,focus?0xff53219c:0xd82b1657,false,
        {{x,y},{end-15,y},{end,y+h*.5f},{end-15,y+h},{x,y+h}},focus?0xffffa3dc:0x99e3dcff,focus?2.f:1.f);
    if(focus){
        s.box(x,y,6,h,pink);
        band(s,x-23,y,18,h,0xffff8200,0xffffb84d,true,{{x-23,y+h/2-12},{x-23,y+h/2+12},{x-8,y+h/2}},PAINT_WHITE,2);
    }
}
void tabs(Sheet& s,std::initializer_list<const wchar_t*> names,int current,bool focus){
    const float step=675/float(names.size());
    int i=0;
    for(auto name:names){
        const bool active=i==current;
        const float x=12+i*step;
        band(s,x,120,step,45,active?0xffffffff:0x558572ce,active?0xfffff2ff:0x55bb9bff,false,
             {{x+23,121},{x+step+18,121},{x+step-5,164},{x,164}},PAINT_WHITE,1.4f);
        label(s,capitals(name),x+step/2+9,143,24,step-33,active?pink:PAINT_WHITE,SIDE_MIDDLE,0,!active);
        if(active&&focus)pointer(s,x+step/2+9,116,-1);
        ++i;
    }
}
void tag(Sheet& s,float x,float y,float width,const std::wstring& text,unsigned color){
    band(s,x,y,width,36,color,color,false,{{x+19,y},{x+width+16,y},{x+width-3,y+36},{x,y+36}});
    label(s,capitals(text),x+width/2+8,y+18,18,width-23,ink,SIDE_MIDDLE);
}
void button(Sheet& s,float x,float y,float width,const std::wstring& text,const std::wstring& value,bool focus,bool possible,const std::wstring& symbol){
    const float grow=focus?10.f:0.f,h=buttonHeight+(focus?6.f:0.f),left=x-grow,w=width+2*grow,top=y-(focus?3.f:0.f);
    ribbon(s,left,top,w,h,focus);
    auto name=text;
    if(!name.empty()&&name.back()==L'…')name.pop_back();
    icon(s,symbol.empty()?name:symbol,left+46,top+h/2,focus?40.f:36.f);
    const unsigned color=possible?ink:0x99241348;
    label(s,name,left+86,top+h/2,focus?26.f:24.f,w-(value.empty()?125.f:270.f),color);
    label(s,value,left+w-(focus?36.f:18.f),top+h/2,focus?24.f:22.f,150,possible?pink:0x99ff2199,SIDE_RIGHT,2);
}
void lettering(Sheet& s,const std::wstring& text,float x,float middle,float size,float width,unsigned color,Side side,float stroke){label(s,text,x,middle,size,width,color,side,stroke);}
void score(Sheet& s,const std::wstring& value,float x,float middle,float size,float width,unsigned color,Side side){
    static Numerals numbers;
    const bool plain=value.find_first_not_of(L"0123456789,")==std::wstring::npos;
    label(s,value,x,middle,size,width,color,side,0,false,plain&&numbers.face.IsAvailable()?&numbers.face:nullptr);
}
void digits(Sheet& s,const std::wstring& value,float x,float middle){
    static Numerals numbers;
    const bool plain=value.find_first_not_of(L"0123456789,")==std::wstring::npos;
    label(s,value,x,middle,22,94,PAINT_WHITE,SIDE_RIGHT,0,false,plain&&numbers.face.IsAvailable()?&numbers.face:nullptr);
}
void award(Sheet& s,float y,const std::wstring& title,const std::wstring& detail,const std::wstring& song,bool best){
    band(s,10,y,700,68,0xfff3e8ff,0xffc998ec,false,{{35,y},{710,y},{685,y+68},{10,y+68}},PAINT_WHITE,1.5f);
    icon(s,best?L"Star":L"Crown",55,y+34,34);
    label(s,title,86,y+22,19,220,ink);
    label(s,detail,86,y+47,17,220,ink);
    s.write(song,310,y+17,23,ink,SIDE_LEFT,true,365);
}
void controls(Sheet& s,bool settings,bool adjust){
    const float x=settings?94.f:186.f;
    booster(s,x,1204,false,!settings);
    label(s,settings?L"Select":L"Change view",x,1253,20,160,ink,SIDE_MIDDLE,1.5f);
    if(settings)booster(s,x+164,1204,!adjust,adjust);
    else icon(s,L"Back",x+310,1204,45);
    label(s,settings?adjust?L"Adjust":L"Confirm":L"Esc / Start",x+(settings?164:310),1253,20,160,ink,SIDE_MIDDLE,1.5f);
}
void count(Sheet& s,const std::wstring& number){
    orbit(s,360,440,126);
    label(s,number,360,440,164,185,pink,SIDE_MIDDLE,5);
}

void menu(Sheet& s,const std::wstring& title,const std::vector<Row>& rows,int at,bool pause){
    const bool options=title==L"Options";
    const float step=options?62.f:pause?90.f:92.f;
    const float extra=pause?43.f:46.f;
    const float height=step*float(rows.size())+extra;
    float y=options?204.f:(1160-height)/2+(pause?114.f:65.f);
    if(pause){
        orbit(s,360,665,195);
        stripes(s,60,y-84,600,47);
        label(s,L"PAUSE",594,y-60,32,400,PAINT_WHITE,SIDE_RIGHT,0,true);
        for(int i=0;i<2;++i)s.box(616.f+i*14,y-73,6,25,PAINT_WHITE);
    }else page(s,title);
    for(int i=0;i<int(rows.size());++i){
        const auto& row=rows[size_t(i)];
        const bool on=at==i;
        const float h=(options?50.f:58.f)+(on?extra:0);
        const float x=pause?61.f:on?13.f:26.f;
        const float w=pause?on?621.f:594.f:on?698.f:650.f;
        ribbon(s,x,y,w,h,on);
        auto name=row.name;
        if(!name.empty()&&name.back()==L'…')name.pop_back();
        icon(s,name,pause?152.f:85.f,y+h/2,pause?on?58.f:46.f:42.f);
        const float mid=y+(on&&!row.help.empty()?h*.34f:h*.5f);
        if(pause)label(s,name,628,mid,on?37.f:31.f,430,pink,SIDE_RIGHT,2.5f);
        else{
            label(s,name,142,mid,on?29.f:26.f,row.value.empty()?475.f:303.f,ink);
            const auto value=on&&row.change?L"‹ "+row.value+L" ›":row.value;
            label(s,value,650,mid,on?29.f:26.f,192,pink,SIDE_RIGHT,2);
        }
        if(on&&!row.help.empty())
            label(s,row.help,pause?628.f:142.f,y+h*.70f,pause?19.f:18.f,pause?442.f:504.f,ink,pause?SIDE_RIGHT:SIDE_LEFT,pause?1.5f:0);
        y+=step+(on?extra:0);
    }
    if(!pause){
        controls(s,true,!!rows[size_t(at)].change);
        navigator(s);
    }
}
}
