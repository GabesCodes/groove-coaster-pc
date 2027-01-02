/**
 * @file
 * Draws the editor with Direct2D: a plain dark application, with the game's pink for what matters. Places are points, one pixel at 100 % scaling.
 */
#pragma once
#include "icons.hpp"
#include <d2d1_1.h>
#include <d2d1helper.h>
#include <dwrite.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <cmath>
#include <map>
#include <string>
#include <tuple>
#include <vector>
namespace editor {
using Microsoft::WRL::ComPtr;
/** Colors of the game. */
namespace color {
constexpr unsigned levels[4]={0xff76dbff,0xffffdf70,0xffff8878,0xffc697ff}; ///< Of the four difficulties.
}
/** Colors of the window. */
namespace ui {
constexpr unsigned back=0xff121316,    ///< Behind everything.
    bar=0xff17181c,                    ///< The menu.
    panel=0xff1a1b20,                  ///< Lists and settings.
    control=0xff25272e,                ///< Buttons.
    hover=0xff31343d,                  ///< The same under the pointer.
    field=0xff131418,                  ///< Where something is typed.
    lane=0xff15161a,                   ///< The track of the notes.
    edge=0xff2a2c33,                   ///< Between parts of the window.
    line=0xff3a3d47,                   ///< Around controls.
    text=0xffe8e9ed,dim=0xffa0a3ae,faint_=0xff6c707c,
    accent=0xffff4f96,accentDim=0xff5b2940,
    warn=0xffffb23e,good=0xff5fd39a,
    wave=0xff6f7c98,                   ///< The music.
    head=0xffffffff;                   ///< The playhead.
}
/** A color with another opacity. */
constexpr unsigned faint(unsigned c,double a){return (c&0xffffff)|unsigned(a*255+.5)<<24;}
/** Where a text stands. */
enum Align {LEFT,MIDDLE,RIGHT};
/** Draws. */
class Paint {
    ComPtr<ID2D1Factory> factory;      ///< Makes shapes.
    ComPtr<IDWriteFactory> writer;     ///< Makes text.
    std::map<std::tuple<int,int,int>,ComPtr<IDWriteTextFormat>> fonts; ///< By face, size in tenths and weight.
    std::map<std::string,std::vector<std::pair<const IconLayer*,ComPtr<ID2D1PathGeometry>>>> icons; ///< The symbols.
    ComPtr<ID2D1StrokeStyle> round;    ///< Lines with round ends.
    std::map<std::tuple<std::wstring,int,int,int,int,int>,ComPtr<IDWriteTextLayout>> layouts; ///< Text that was measured already.
public:
    ComPtr<IWICImagingFactory> images; ///< Reads and writes pictures.
    ID2D1RenderTarget* t=nullptr;      ///< Where it is drawn.
    ComPtr<ID2D1SolidColorBrush> brush; ///< The one brush for plain colors.
    /** Prepares everything that does not depend on a window. */
    void begin(){
        D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,factory.GetAddressOf());
        DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,__uuidof(IDWriteFactory),reinterpret_cast<IUnknown**>(writer.GetAddressOf()));
        CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&images));
        factory->CreateStrokeStyle(D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND,D2D1_CAP_STYLE_ROUND,D2D1_CAP_STYLE_ROUND,D2D1_LINE_JOIN_ROUND),nullptr,0,&round);
        for(const auto& l:kIcons)icons[l.name].push_back({&l,parse(l.path)});
    }
    ID2D1Factory* shapes(){return factory.Get();}
    /** Begins to draw somewhere else. */
    void use(ID2D1RenderTarget* to){if(t==to&&brush)return;t=to;brush.Reset();if(t)t->CreateSolidColorBrush(D2D1::ColorF(0),&brush);}
    static D2D1_COLOR_F rgb(unsigned c){return D2D1::ColorF(c&0xffffff,float(c>>24)/255);}
    ID2D1Brush* plain(unsigned c){brush->SetColor(rgb(c));return brush.Get();}
    // ---- Shapes
    /** A closed shape through points. */
    ComPtr<ID2D1PathGeometry> shape(std::initializer_list<D2D1_POINT_2F> p){
        ComPtr<ID2D1PathGeometry> g;
        ComPtr<ID2D1GeometrySink> s;
        factory->CreatePathGeometry(&g);g->Open(&s);
        const auto* q=p.begin();
        s->BeginFigure(*q,D2D1_FIGURE_BEGIN_FILLED);s->AddLines(q+1,UINT32(p.size()-1));s->EndFigure(D2D1_FIGURE_END_CLOSED);s->Close();
        return g;
    }
    void box(float x,float y,float w,float h,unsigned c){t->FillRectangle({x,y,x+w,y+h},plain(c));}
    void frame(float x,float y,float w,float h,unsigned c,float width=1){t->DrawRectangle({x,y,x+w,y+h},plain(c),width);}
    void rounded(float x,float y,float w,float h,float r,unsigned fill,unsigned edge=0,float width=1){const D2D1_ROUNDED_RECT q{{x,y,x+w,y+h},r,r};if(fill)t->FillRoundedRectangle(q,plain(fill));if(edge)t->DrawRoundedRectangle(q,plain(edge),width);}
    void line(float x1,float y1,float x2,float y2,unsigned c,float width=1){t->DrawLine({x1,y1},{x2,y2},plain(c),width);}
    void dot(float x,float y,float r,unsigned c){t->FillEllipse({{x,y},r,r},plain(c));}
    void ring(float x,float y,float r,unsigned c,float width=1){t->DrawEllipse({{x,y},r,r},plain(c),width);}
    void fill(ID2D1Geometry* g,unsigned c){t->FillGeometry(g,plain(c));}
    // ---- Text
    IDWriteTextFormat* font(bool digits,float size,int weight){
        auto& f=fonts[{digits,int(size*10),weight}];
        if(!f){
            writer->CreateTextFormat(digits?L"Bahnschrift":L"Segoe UI",nullptr,DWRITE_FONT_WEIGHT(weight),DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,size,L"",&f);
            f->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
            f->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            ComPtr<IDWriteInlineObject> dots;
            writer->CreateEllipsisTrimmingSign(f.Get(),&dots);
            const DWRITE_TRIMMING cut{DWRITE_TRIMMING_GRANULARITY_CHARACTER,0,0};
            f->SetTrimming(&cut,dots.Get());
        }
        return f.Get();
    }
    ComPtr<IDWriteTextLayout> layout(const std::wstring& s,float w,float h,float size,int weight,bool digits=false,Align a=LEFT,bool wraps=false){
        if(layouts.size()>3000)layouts.clear();
        auto& l=layouts[{s,int(w*4),int(h*4),int(size*10),weight,int(digits)|int(a)<<1|int(wraps)<<3}];
        if(l)return l;
        writer->CreateTextLayout(s.c_str(),UINT32(s.size()),font(digits,size,weight),std::max(1.f,w),std::max(1.f,h),&l);
        if(l){l->SetTextAlignment(a==LEFT?DWRITE_TEXT_ALIGNMENT_LEADING:a==MIDDLE?DWRITE_TEXT_ALIGNMENT_CENTER:DWRITE_TEXT_ALIGNMENT_TRAILING);if(wraps)l->SetWordWrapping(DWRITE_WORD_WRAPPING_WRAP);}
        return l;
    }
    /** Text in a box, in the middle of its height. */
    void text(const std::wstring& s,float x,float y,float w,float h,float size,unsigned c,int weight=600,Align a=LEFT,bool digits=false,bool wraps=false){
        if(s.empty())return;
        if(const auto l=layout(s,w,h,size,weight,digits,a,wraps))t->DrawTextLayout({x,y},l.Get(),plain(c),D2D1_DRAW_TEXT_OPTIONS_CLIP);
    }
    /** Numbers. */
    void digits(const std::wstring& s,float x,float y,float w,float h,float size,unsigned c,Align a=LEFT,int weight=500){text(s,x,y,w,h,size,c,weight,a,true);}
    float widthOf(const std::wstring& s,float size,int weight=600,bool digits=false){const auto l=layout(s,10000,100,size,weight,digits);DWRITE_TEXT_METRICS m{};if(l)l->GetMetrics(&m);return m.widthIncludingTrailingWhitespace;}
    // ---- Symbols and pictures
    /** A symbol in a square. With another color than 0 all its lines and insides have that. */
    void icon(const std::string& name,float x,float y,float size,unsigned c=0,double opacity=1){
        const auto it=icons.find(name);
        if(it==icons.end())return;
        D2D1_MATRIX_3X2_F old;
        t->GetTransform(&old);
        t->SetTransform(D2D1::Matrix3x2F::Scale(size/24,size/24)*D2D1::Matrix3x2F::Translation(x,y)*old);
        for(auto& [l,g]:it->second){
            if(l->fill)t->FillGeometry(g.Get(),plain(faint(c?c:l->fill,opacity)));
            if(l->stroke)t->DrawGeometry(g.Get(),plain(faint(c?c:l->stroke,opacity)),l->width,round.Get());
        }
        t->SetTransform(old);
    }
    /** A picture from bytes, no larger than `most` points. NULL when it cannot be read. */
    ComPtr<IWICFormatConverter> read(const void* bytes,size_t size,UINT most=0){
        ComPtr<IWICStream> stream;ComPtr<IWICBitmapDecoder> decoder;ComPtr<IWICBitmapFrameDecode> frame;ComPtr<IWICFormatConverter> out;ComPtr<IWICBitmapSource> from;
        if(!images||FAILED(images->CreateStream(&stream))||FAILED(stream->InitializeFromMemory(static_cast<BYTE*>(const_cast<void*>(bytes)),DWORD(size)))||
           FAILED(images->CreateDecoderFromStream(stream.Get(),nullptr,WICDecodeMetadataCacheOnLoad,&decoder))||FAILED(decoder->GetFrame(0,&frame)))return {};
        from=frame;
        UINT w=0,h=0;
        frame->GetSize(&w,&h);
        if(!w||!h||w>16384||h>16384)return {};
        if(most&&std::max(w,h)>most){
            ComPtr<IWICBitmapScaler> s;
            const double k=double(most)/std::max(w,h);
            if(SUCCEEDED(images->CreateBitmapScaler(&s))&&SUCCEEDED(s->Initialize(frame.Get(),std::max(1u,UINT(w*k)),std::max(1u,UINT(h*k)),WICBitmapInterpolationModeFant)))from=s;
        }
        if(FAILED(images->CreateFormatConverter(&out))||FAILED(out->Initialize(from.Get(),GUID_WICPixelFormat32bppPBGRA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom)))return {};
        return out;
    }
    ComPtr<ID2D1Bitmap> bitmap(IWICBitmapSource* s){ComPtr<ID2D1Bitmap> b;if(s&&t)t->CreateBitmapFromWicBitmap(s,nullptr,&b);return b;}
    /** Draws the middle of a picture into a place, without changing its shape. */
    void picture(ID2D1Bitmap* b,float x,float y,float w,float h,float opacity=1){
        if(!b)return;
        const auto s=b->GetSize();
        const float k=std::max(w/s.width,h/s.height),pw=w/k,ph=h/k,px=(s.width-pw)/2,py=(s.height-ph)/2;
        t->DrawBitmap(b,{x,y,x+w,y+h},opacity,D2D1_BITMAP_INTERPOLATION_MODE_LINEAR,{px,py,px+pw,py+ph});
    }
private:
    /** Makes a shape of a path of SVG, with large letters only. */
    ComPtr<ID2D1PathGeometry> parse(const char* p){
        ComPtr<ID2D1PathGeometry> g;
        ComPtr<ID2D1GeometrySink> s;
        factory->CreatePathGeometry(&g);g->Open(&s);
        D2D1_POINT_2F at{},start{},control{};
        bool open=false;
        char what=0,last=0;
        const auto number=[&]{
            while(*p==' '||*p==',')++p;
            const char* b=p;
            if(*p=='-'||*p=='+')++p;
            bool point=false;
            while((*p>='0'&&*p<='9')||(*p=='.'&&!point)){point|=*p=='.';++p;}
            return float(atof(std::string(b,p).c_str()));
        };
        const auto flag=[&]{while(*p==' '||*p==',')++p;return *p++=='1';};
        while(*p){
            while(*p==' '||*p==',')++p;
            if(!*p)break;
            if(*p>='A'&&*p<='Z')what=*p++;
            switch(what){
            case 'M':{const float x=number(),y=number();if(open)s->EndFigure(D2D1_FIGURE_END_OPEN);at=start={x,y};s->BeginFigure(at,D2D1_FIGURE_BEGIN_FILLED);open=true;last='M';what='L';continue;}
            case 'L':{const float x=number(),y=number();at={x,y};s->AddLine(at);break;}
            case 'H':at.x=number();s->AddLine(at);break;
            case 'V':at.y=number();s->AddLine(at);break;
            case 'Q':case 'T':{
                if(what=='Q'){const float x=number(),y=number();control={x,y};}else control=last=='Q'||last=='T'?D2D1::Point2F(2*at.x-control.x,2*at.y-control.y):at;
                const float x=number(),y=number();at={x,y};s->AddQuadraticBezier({control,at});break;}
            case 'C':{const float a=number(),b=number(),c=number(),d=number(),x=number(),y=number();at={x,y};s->AddBezier({{a,b},{c,d},at});break;}
            case 'A':{
                const float rx=number(),ry=number(),turn=number();const bool big=flag(),sweep=flag();const float x=number(),y=number();
                at={x,y};s->AddArc({at,{rx,ry},turn,sweep?D2D1_SWEEP_DIRECTION_CLOCKWISE:D2D1_SWEEP_DIRECTION_COUNTER_CLOCKWISE,big?D2D1_ARC_SIZE_LARGE:D2D1_ARC_SIZE_SMALL});break;}
            case 'Z':if(open)s->EndFigure(D2D1_FIGURE_END_CLOSED);open=false;at=start;break;
            default:++p;
            }
            last=what;
            if(!open&&*p&&what=='Z'){while(*p==' ')++p;if(*p&&*p!='M'){s->BeginFigure(at,D2D1_FIGURE_BEGIN_FILLED);open=true;}}
        }
        if(open)s->EndFigure(D2D1_FIGURE_END_OPEN);
        s->Close();
        return g;
    }
};
}
