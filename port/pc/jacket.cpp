/**
 * @file
 * The jacket in the wide menus, see `jacket.hpp`.
 */
#include "jacket.hpp"
#include "tape.hpp"
#include "../../decomp/src/flow.h"
#include "../../decomp/src/selectmusic.h"

namespace pc {
Jacket jacketFor(IDirect3DBaseTexture9* sheet,int){
    constexpr float kSize=196,kWidth=512,kHeight=256;                  // PART_JACKET begins at (1, 1)
    return {sheet,1.5f/kWidth,1.5f/kHeight,(kSize+.5f)/kWidth,(kSize+.5f)/kHeight};
}
std::string jacketFile(int song){
    const auto* data=song>=0&&song<=Avatars()->lastSong?Avatars()->Song(song):nullptr;
    if(!data||!data->art)return {};
    const auto english=std::string("data/stage/2d/eng/")+data->art+"_menu.dds";
    return flow::hasFile(english.c_str())?english:std::string("data/stage/2d/")+data->art+"_menu.dds";
}
void drawJacket(const Jacket& j,float x,float y,float size,float alpha){
    if(!j.picture)return;
    auto* d=realDevice();
    const std::pair<D3DRENDERSTATETYPE,DWORD> states[]={{D3DRS_LIGHTING,FALSE},{D3DRS_CULLMODE,D3DCULL_NONE},{D3DRS_ZENABLE,FALSE},{D3DRS_ZWRITEENABLE,FALSE},
        {D3DRS_ALPHATESTENABLE,FALSE},{D3DRS_ALPHABLENDENABLE,TRUE},{D3DRS_BLENDOP,D3DBLENDOP_ADD},{D3DRS_SRCBLEND,D3DBLEND_SRCALPHA},
        {D3DRS_DESTBLEND,D3DBLEND_INVSRCALPHA},{D3DRS_FOGENABLE,FALSE},{D3DRS_SCISSORTESTENABLE,FALSE},{D3DRS_COLORWRITEENABLE,15}};
    for(auto [s,v]:states)d->SetRenderState(s,v);
    for(const auto s:{D3DTSS_COLOROP,D3DTSS_ALPHAOP}){d->SetTextureStageState(0,s,D3DTOP_MODULATE);d->SetTextureStageState(1,s,D3DTOP_DISABLE);}
    for(const auto s:{D3DTSS_COLORARG1,D3DTSS_ALPHAARG1})d->SetTextureStageState(0,s,D3DTA_TEXTURE);
    for(const auto s:{D3DTSS_COLORARG2,D3DTSS_ALPHAARG2})d->SetTextureStageState(0,s,D3DTA_DIFFUSE);
    for(const auto s:{D3DSAMP_MINFILTER,D3DSAMP_MAGFILTER})d->SetSamplerState(0,s,D3DTEXF_LINEAR);
    d->SetSamplerState(0,D3DSAMP_MIPFILTER,D3DTEXF_NONE);
    for(const auto s:{D3DSAMP_ADDRESSU,D3DSAMP_ADDRESSV})d->SetSamplerState(0,s,D3DTADDRESS_CLAMP);
    d->SetVertexShader(nullptr);d->SetPixelShader(nullptr);
    d->SetTexture(0,j.picture);
    d->SetFVF(D3DFVF_XYZRHW|D3DFVF_DIFFUSE|D3DFVF_TEX1);
    struct Corner {float x,y,z,w;D3DCOLOR color;float u,v;};
    const D3DCOLOR color=D3DCOLOR_ARGB(int(std::clamp(alpha,0.f,1.f)*255+.5f),255,255,255);
    const float l=x-size/2-.5f,t=y-size/2-.5f,r=l+size,b=t+size;
    const Corner corners[4]={{l,t,0,1,color,j.left,j.top},{r,t,0,1,color,j.right,j.top},{l,b,0,1,color,j.left,j.bottom},{r,b,0,1,color,j.right,j.bottom}};
    d->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP,2,corners,sizeof(Corner));
    d->SetTexture(0,nullptr);
}
}
