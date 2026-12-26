/**
 * @file
 * The bands and lines of the wide menus, see `ribbons.hpp`.
 */
#include "ribbons.hpp"
#include <cmath>

namespace pc {
namespace {
/** A corner at its place on the target. */
struct Corner {
    float x,y,z,w;                 ///< Its place in pixels. w is 1.
    D3DCOLOR color;                ///< Its color.
};
/** A color with its alpha changed by a factor. */
unsigned faded(unsigned c,float by){return (c&0xffffff)|unsigned(float(c>>24)*by+.5f)<<24;}
}
Ribbons::Ribbons(IDirect3DDevice9* device,float pixels):d(device),unit(pixels){
    const std::pair<D3DRENDERSTATETYPE,DWORD> states[]={{D3DRS_LIGHTING,FALSE},{D3DRS_CULLMODE,D3DCULL_NONE},{D3DRS_ZENABLE,FALSE},{D3DRS_ZWRITEENABLE,FALSE},
        {D3DRS_ALPHATESTENABLE,FALSE},{D3DRS_ALPHABLENDENABLE,TRUE},{D3DRS_BLENDOP,D3DBLENDOP_ADD},{D3DRS_SRCBLEND,D3DBLEND_SRCALPHA},
        {D3DRS_DESTBLEND,D3DBLEND_INVSRCALPHA},{D3DRS_FOGENABLE,FALSE},{D3DRS_SCISSORTESTENABLE,FALSE},{D3DRS_STENCILENABLE,FALSE},
        {D3DRS_COLORWRITEENABLE,15},{D3DRS_FILLMODE,D3DFILL_SOLID},{D3DRS_SEPARATEALPHABLENDENABLE,FALSE},{D3DRS_SHADEMODE,D3DSHADE_GOURAUD}};
    for(auto [s,v]:states)d->SetRenderState(s,v);
    d->SetTexture(0,nullptr);
    for(const auto s:{D3DTSS_COLOROP,D3DTSS_ALPHAOP}){d->SetTextureStageState(0,s,D3DTOP_SELECTARG2);d->SetTextureStageState(1,s,D3DTOP_DISABLE);}
    for(const auto s:{D3DTSS_COLORARG2,D3DTSS_ALPHAARG2})d->SetTextureStageState(0,s,D3DTA_DIFFUSE);
    d->SetVertexShader(nullptr);d->SetPixelShader(nullptr);
    d->SetFVF(D3DFVF_XYZRHW|D3DFVF_DIFFUSE);
    d->SetStreamSourceFreq(0,1);d->SetStreamSourceFreq(1,1);
}
void Ribbons::shape(const std::vector<Point>& points)const{
    if(points.size()<3)return;
    std::vector<Corner> corners;
    for(auto& p:points)corners.push_back({p.x*unit-.5f,p.y*unit-.5f,0,1,p.color});
    d->DrawPrimitiveUP(D3DPT_TRIANGLEFAN,UINT(corners.size())-2,corners.data(),sizeof(Corner));
}
void Ribbons::band(float x,float y,float w,float h,unsigned above,unsigned below)const{shape({{x,y,above},{x+w,y,above},{x+w,y+h,below},{x,y+h,below}});}
void Ribbons::across(float x,float y,float w,float h,unsigned from,unsigned to)const{shape({{x,y,from},{x+w,y,to},{x+w,y+h,to},{x,y+h,from}});}
void Ribbons::line(const std::vector<Point>& points,float thickness,bool closed)const{
    const size_t many=points.size();
    if(many<2)return;
    std::vector<Corner> corners;
    for(size_t i=0;i<many+closed;++i){
        const auto& p=points[i%many];
        const auto &before=points[i||closed?(i+many-1)%many:0],&after=points[i+1<many||closed?(i+1)%many:many-1];
        // Across the middle of both directions, so that corners are filled.
        float ax=p.x-before.x,ay=p.y-before.y,bx=after.x-p.x,by=after.y-p.y;
        const float a=std::hypot(ax,ay),b=std::hypot(bx,by);
        if(a>0){ax/=a;ay/=a;}
        if(b>0){bx/=b;by/=b;}
        float nx=-(ay+by),ny=ax+bx;
        const float n=std::max(.01f,std::hypot(nx,ny));
        nx/=n;ny/=n;
        const float turn=std::max(.35f,a>0?std::abs(-ay*nx+ax*ny):std::abs(-by*nx+bx*ny)),half=thickness/2/turn;
        for(const float side:{half,-half})corners.push_back({(p.x+nx*side)*unit-.5f,(p.y+ny*side)*unit-.5f,0,1,p.color});
    }
    d->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP,UINT(corners.size())-2,corners.data(),sizeof(Corner));
}
void Ribbons::focus(float x,float middle,float w,float h,float alpha,bool dark)const{
    const float tip=h*.34f,end=x+w,top=middle-h/2,low=middle+h/2;
    const auto outline=[&](unsigned c){return std::vector<Point>{{x-tip,middle,c},{x,top,c},{end,top,c},{end+tip,middle,c},{end,low,c},{x,low,c}};};
    for(const float glow:{20.f,13.f,7.f})line(outline(faded(0x2effa24a,alpha)),glow,true);
    if(dark)shape({{x+w/2,middle,faded(0xf41a2238,alpha)},{x-tip,middle,faded(0xf0186078,alpha)},{x,top,faded(0xf0164a60,alpha)},{end,top,faded(0xf4120a20,alpha)},
        {end+tip,middle,faded(0xf4120a20,alpha)},{end,low,faded(0xf4180a22,alpha)},{x,low,faded(0xf0145066,alpha)},{x-tip,middle,faded(0xf0186078,alpha)}});
    else shape({{x+w/2,middle,faded(0xf6fff4cf,alpha)},{x-tip,middle,faded(0xf0fff6d8,alpha)},{x,top,faded(0xf8fffbe6,alpha)},{end,top,faded(0xf8fff0c8,alpha)},
        {end+tip,middle,faded(0xf0ffe6c2,alpha)},{end,low,faded(0xf4ffd9c4,alpha)},{x,low,faded(0xf4ffe9d6,alpha)},{x-tip,middle,faded(0xf0fff6d8,alpha)}});
    line(outline(faded(0xffffffff,alpha)),3.5f,true);
    line(outline(faded(0xffff9a3c,alpha)),1.6f,true);
}
void Ribbons::orbit(float x,float y,float size,float alpha)const{
    const unsigned color=faded(0x34ffffff,alpha);
    for(int n=0;n<9;++n){
        const float turn=float(n)*3.14159265f/9,c=std::cos(turn),s=std::sin(turn);
        std::vector<Point> points;
        for(int i=0;i<72;++i){
            const float a=float(i)*6.2831853f/72,px=std::cos(a)*size,py=std::sin(a)*size*.62f;
            points.push_back({x+px*c-py*s,y+px*s+py*c,color});
        }
        line(points,1.1f,true);
    }
}
void Ribbons::page(float from,float to,float wide)const{
    for(const bool last:{false,true}){
        const float x=last?to:0,w=last?wide-to:from;
        band(x,0,w,1280,0xff322797,0xffdf6082);
        for(int i=0;i<9;++i){const unsigned c=last?i%2?0xff22216b:0xff27065d:i%2?0xff303099:0xff4110ac;band(x,119*float(i)/9,w,119/9.f+.6f,c,c);}
        if(last)band(x,119/3.f,w,119/3.f,0xff0c073f,0xff0c073f);
        band(x,1155,w,125,0xff43134a,0xffc23778);
        for(int i=0;i<5;++i)band(x,1162.f+float(i)*23,w,11,0x30200944,0x30200944);
        // The page's white line is spread over two of its rows. In another size it is as bright and wide as in the page.
        for(int row=int(1153*unit);row<=int(1158*unit)+1;++row){
            const float y=(float(row)+.5f)/unit,white=(std::max(0.f,1-std::abs(y-1155.5f))+std::max(0.f,1-std::abs(y-1156.5f)))/2;
            const unsigned color=unsigned(std::clamp(white,0.f,1.f)*255+.5f)<<24|0xffffff;
            band(x,float(row)/unit,w,1/unit,color,color);
        }
    }
}
void Ribbons::header(float width,float height,float alpha)const{
    constexpr int kLines=9;
    for(int i=0;i<kLines;++i)across(0,height*float(i)/kLines,width,height/kLines+.6f,faded(i%2?0xff303099:0xff4110ac,alpha),faded(i%2?0xff2a2a86:0xff360b8a,alpha));
    band(0,height-2,width,2,faded(0x66ffffff,alpha),faded(0x66ffffff,alpha));
}
void Ribbons::footer(float width,float top,float alpha)const{
    const float h=1280-top;
    band(0,top,width,h,faded(0xee43134a,alpha),faded(0xf0c23778,alpha));
    for(int i=0;i<7;++i)band(0,top+8+float(i)*h/7,width,h/14,faded(0x30200944,alpha),faded(0x30200944,alpha));
    band(0,top,width,2,faded(0xffffffff,alpha),faded(0xffffffff,alpha));
}
}
