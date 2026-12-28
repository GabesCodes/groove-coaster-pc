/**
 * @file
 * The pictures of the panels, see `paint.hpp`.
 */
#include "paint.hpp"
#include "display.hpp"
#include <objidl.h>
#include <map>
#include <wrl/client.h>
namespace Gdiplus{using std::max;using std::min;}
#include <gdiplus.h>
using Microsoft::WRL::ComPtr;

namespace pc {
namespace {
constexpr int kWidth=720,          ///< Width of the screen.
    kHeight=1280;                  ///< Its height.
ComPtr<IDirect3DTexture9> game,    ///< The kept picture of the game. Empty without one.
    panel;                         ///< The sheet that is shown.
std::map<const Sprite*,ComPtr<IDirect3DTexture9>> moving; ///< Textures of the sprites.
float gameRight=1,                 ///< Where the kept picture ends in its texture, 0 to 1.
    gameBottom=1;                  ///< The same downwards.
/** A corner of a rectangle, already in pixels of the screen. */
struct Corner {
    float x,y,z,w;                 ///< Its place. z is 0 and w is 1.
    D3DCOLOR color;                ///< Its color.
    float u,v;                     ///< Its place in the texture.
};
/**
 * Draws a rectangle.
 * @param texture  Its picture, or NULL for the color alone.
 * @param x        Left edge.
 * @param y        Upper edge.
 * @param w        Width.
 * @param h        Height.
 * @param color    Multiplied with the picture.
 * @param solid    The picture's own alpha means nothing.
 * @param right    Where it ends in the texture, 0 to 1.
 * @param bottom   The same downwards.
 * @param smooth   Mix the pixels, for a picture in another size.
 */
void draw(IDirect3DTexture9* texture,float x,float y,float w,float h,D3DCOLOR color,bool solid=false,float right=1,float bottom=1,bool smooth=false){
    auto* d=flow::device;
    flow::defaultStates();
    if(solid)d->SetRenderState(D3DRS_ALPHABLENDENABLE,FALSE);
    if(solid)d->SetRenderState(D3DRS_ALPHATESTENABLE,FALSE);
    for(DWORD s:{D3DSAMP_MINFILTER,D3DSAMP_MAGFILTER})d->SetSamplerState(0,D3DSAMPLERSTATETYPE(s),smooth?D3DTEXF_LINEAR:D3DTEXF_POINT);
    if(!texture){
        d->SetTextureStageState(0,D3DTSS_COLOROP,D3DTOP_SELECTARG2);
        d->SetTextureStageState(0,D3DTSS_ALPHAOP,D3DTOP_SELECTARG2);
    }
    const Corner corners[4]={{x-.5f,y-.5f,0,1,color,0,0},{x+w-.5f,y-.5f,0,1,color,right,0},{x-.5f,y+h-.5f,0,1,color,0,bottom},{x+w-.5f,y+h-.5f,0,1,color,right,bottom}};
    d->SetTexture(0,texture);
    d->SetFVF(D3DFVF_XYZRHW|D3DFVF_DIFFUSE|D3DFVF_TEX1);
    d->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP,2,corners,sizeof(Corner));
    d->SetTexture(0,nullptr);
    flow::defaultStates();
}
/**
 * Copies pixels into a texture, which is made if it is not there.
 * @param[in,out] to  The texture.
 * @param format      Its format, 4 bytes a pixel.
 * @param from        The first row.
 * @param pitch       Bytes from one row to the next.
 */
void fill(ComPtr<IDirect3DTexture9>& to,D3DFORMAT format,const void* from,int pitch){
    D3DLOCKED_RECT room{};
    if(!to&&FAILED(flow::device->CreateTexture(kWidth,kHeight,1,0,format,D3DPOOL_MANAGED,&to,nullptr)))return;
    if(FAILED(to->LockRect(0,&room,nullptr,0)))return;
    for(int y=0;y<kHeight;++y)memcpy(static_cast<char*>(room.pBits)+y*room.Pitch,static_cast<const char*>(from)+y*pitch,kWidth*4);
    to->UnlockRect(0);
}
/** A color for GDI+. */
Gdiplus::Color tint(unsigned c){return Gdiplus::Color(c);}
}
/** What GDI+ needs to draw into a sheet. */
struct Sheet::Tools {
    Gdiplus::Bitmap room;          ///< The sheet's pixels.
    Gdiplus::Graphics on;          ///< Draws into #room.
    Gdiplus::FontFamily latin,     ///< For letters.
        japanese;                  ///< For Japanese.
    /** Begins to draw into the pixels. */
    explicit Tools(unsigned* dots):room(kWidth,kHeight,kWidth*4,PixelFormat32bppARGB,reinterpret_cast<BYTE*>(dots)),on(&room),
        latin(L"Segoe UI"),japanese(L"Yu Gothic UI"){
        on.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        on.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAliasGridFit);
    }
};
Sheet::Sheet():dots(size_t(kWidth)*kHeight){
    static ULONG_PTR gdi=[]{ULONG_PTR token=0;Gdiplus::GdiplusStartupInput in;Gdiplus::GdiplusStartup(&token,&in,nullptr);return token;}();
    (void)gdi;
    tools=std::make_unique<Tools>(dots.data());
}
Gdiplus::Graphics& Sheet::graphics(){return tools->on;}
void Sheet::copyFrom(const Sheet& other){std::copy(other.dots.begin(),other.dots.end(),dots.begin());}
Sheet::~Sheet()=default;
void Sheet::clear(){tools->on.Clear(Gdiplus::Color(0,0,0,0));}
void Sheet::box(float x,float y,float w,float h,unsigned color,float radius,unsigned edge){
    Gdiplus::GraphicsPath path;
    if(radius<=0)path.AddRectangle(Gdiplus::RectF(x,y,w,h));
    else{
        const float d=radius*2;
        path.AddArc(x,y,d,d,180,90);path.AddArc(x+w-d,y,d,d,270,90);
        path.AddArc(x+w-d,y+h-d,d,d,0,90);path.AddArc(x,y+h-d,d,d,90,90);
        path.CloseFigure();
    }
    Gdiplus::SolidBrush brush(tint(color));
    tools->on.FillPath(&brush,&path);
    if(edge){Gdiplus::Pen pen(tint(edge),2);tools->on.DrawPath(&pen,&path);}
}
void Sheet::write(const std::wstring& text,float x,float y,float size,unsigned color,Side side,bool bold,float width){
    const bool far_=std::any_of(text.begin(),text.end(),[](wchar_t c){return c>=0x2e80;});
    const auto& family=far_&&tools->japanese.IsAvailable()?tools->japanese:tools->latin;
    Gdiplus::Font font(family.IsAvailable()?&family:Gdiplus::FontFamily::GenericSansSerif(),size,bold?Gdiplus::FontStyleBold:Gdiplus::FontStyleRegular,
                       Gdiplus::UnitPixel);
    Gdiplus::StringFormat format(Gdiplus::StringFormat::GenericTypographic());
    format.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
    format.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
    format.SetAlignment(side==SIDE_LEFT?Gdiplus::StringAlignmentNear:side==SIDE_MIDDLE?Gdiplus::StringAlignmentCenter:Gdiplus::StringAlignmentFar);
    const float w=width>0?width:side==SIDE_LEFT?kWidth-x:side==SIDE_RIGHT?x:2*std::min(x,kWidth-x);
    const float left=side==SIDE_LEFT?x:side==SIDE_RIGHT?x-w:x-w/2;
    const auto lines=1+std::count(text.begin(),text.end(),L'\n');
    Gdiplus::SolidBrush brush(tint(color));
    tools->on.DrawString(text.c_str(),-1,&font,Gdiplus::RectF(left,y,w,size*1.5f*float(lines)),&format,&brush);
}
void keepPicture(){
    game.Reset();
    gameRight=gameBottom=1;
    if(flow::noPicture||copyDisplay(game,gameRight,gameBottom))return;
    ComPtr<IDirect3DSurface9> back,copy;
    D3DLOCKED_RECT from{};
    if(FAILED(flow::device->GetBackBuffer(0,0,D3DBACKBUFFER_TYPE_MONO,&back))||
       FAILED(flow::device->CreateOffscreenPlainSurface(kWidth,kHeight,D3DFMT_X8R8G8B8,D3DPOOL_SYSTEMMEM,&copy,nullptr))||
       FAILED(flow::device->GetRenderTargetData(back.Get(),copy.Get()))||FAILED(copy->LockRect(&from,nullptr,D3DLOCK_READONLY)))return;
    fill(game,D3DFMT_X8R8G8B8,from.pBits,from.Pitch);
    copy->UnlockRect();
}
void dropPictures(){game.Reset();panel.Reset();moving.clear();}
void showPicture(float dim){
    if(flow::noPicture)return;
    if(game)draw(game.Get(),0,0,kWidth,kHeight,0xffffffff,true,gameRight,gameBottom);
    if(dim>0)draw(nullptr,0,0,kWidth,kHeight,D3DCOLOR_ARGB(int(dim*255),0,0,0));
}
void showSheet(const Sheet& sheet,bool changed){
    if(flow::noPicture)return;
    if(changed||!panel)fill(panel,D3DFMT_A8R8G8B8,sheet.pixels(),kWidth*4);
    if(panel)draw(panel.Get(),0,0,kWidth,kHeight,0xffffffff);
}
void showSprite(const Sprite* sprite,float x,float y,float w,float h,float alpha){
    if(!sprite||flow::noPicture||alpha<=0||sprite->dots.empty())return;
    auto& t=moving[sprite];
    if(!t){
        D3DLOCKED_RECT room{};
        if(FAILED(flow::device->CreateTexture(UINT(sprite->width),UINT(sprite->height),1,0,D3DFMT_A8R8G8B8,D3DPOOL_MANAGED,&t,nullptr))||FAILED(t->LockRect(0,&room,nullptr,0)))return;
        for(int row=0;row<sprite->height;++row)memcpy(static_cast<char*>(room.pBits)+row*room.Pitch,&sprite->dots[size_t(row)*size_t(sprite->width)],size_t(sprite->width)*4);
        t->UnlockRect(0);
    }
    draw(t.Get(),x-w/2,y-h/2,w,h,D3DCOLOR_ARGB(int(std::min(1.f,alpha)*255),255,255,255),false,1,1,true);
}
void showBar(float x,float y,float w,float h,unsigned color){if(!flow::noPicture)draw(nullptr,x,y,w,h,color);}
}
