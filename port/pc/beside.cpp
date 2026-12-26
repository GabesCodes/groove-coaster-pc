/**
 * @file
 * Draws what is beside the picture of a song, see `beside.hpp`.
 *
 * It only reads: the notes of the last frame, the chart, and the functions of the game that work out a model's place and
 * color from the time alone. It changes no sprite, no spark, no random number, and nothing that the game reads.
 */
#include "beside.hpp"
#include "store.hpp"
#include "../../decomp/src/avatar.h"
#include "../../decomp/src/draw.h"
/** Opens the private fields of the game's classes to this file: it reads the song and its chart. */
#define private public
#include "../../decomp/src/tune.h"
#undef private
#include <array>
#include <cmath>
#include <cstring>
#include <vector>

/** The present part of the chart has its own fog. In `frame.cpp` of the game. */
extern bool forceFog;

namespace pc {
namespace {
/** A corner that is already at its place on the target. */
struct Corner {
    float x,y,z,w;                 ///< Its place in pixels. w is 1.
    D3DCOLOR color;                ///< Its color.
};
int drawn=0,                       ///< Models drawn so far.
    most=0,                        ///< The most in one picture.
    many=0;                        ///< Pictures so far.

/** The states with which the game begins to draw, see `flow::defaultStates()`. */
void usual(IDirect3DDevice9* d){
    const std::pair<D3DRENDERSTATETYPE,DWORD> states[]={{D3DRS_LIGHTING,FALSE},{D3DRS_CULLMODE,D3DCULL_NONE},{D3DRS_ZENABLE,FALSE},{D3DRS_ZWRITEENABLE,FALSE},
        {D3DRS_ZFUNC,D3DCMP_LESSEQUAL},{D3DRS_ALPHATESTENABLE,TRUE},{D3DRS_ALPHAFUNC,D3DCMP_GREATER},{D3DRS_ALPHAREF,0},{D3DRS_ALPHABLENDENABLE,TRUE},
        {D3DRS_BLENDOP,D3DBLENDOP_ADD},{D3DRS_SRCBLEND,D3DBLEND_SRCALPHA},{D3DRS_DESTBLEND,D3DBLEND_INVSRCALPHA},{D3DRS_FOGENABLE,FALSE},
        {D3DRS_SCISSORTESTENABLE,FALSE},{D3DRS_STENCILENABLE,FALSE},{D3DRS_COLORWRITEENABLE,15},{D3DRS_FILLMODE,D3DFILL_SOLID},
        {D3DRS_SEPARATEALPHABLENDENABLE,FALSE},{D3DRS_ANTIALIASEDLINEENABLE,FALSE},{D3DRS_CLIPPING,TRUE}};
    for(auto [s,v]:states)d->SetRenderState(s,v);
    for(const auto s:{D3DTSS_COLOROP,D3DTSS_ALPHAOP}){d->SetTextureStageState(0,s,D3DTOP_MODULATE);d->SetTextureStageState(1,s,D3DTOP_DISABLE);}
    for(const auto s:{D3DTSS_COLORARG1,D3DTSS_ALPHAARG1})d->SetTextureStageState(0,s,D3DTA_TEXTURE);
    for(const auto s:{D3DTSS_COLORARG2,D3DTSS_ALPHAARG2})d->SetTextureStageState(0,s,D3DTA_DIFFUSE);
    for(DWORD s=0;s<2;++s){d->SetStreamSourceFreq(s,1);d->SetTexture(s,nullptr);}
    d->SetVertexShader(nullptr);d->SetPixelShader(nullptr);
}
/** 0 up to `from`, 1 from `to` on, and smooth in between. */
float ramp(float from,float to,float at){const float t=std::clamp((at-from)/(to-from),0.f,1.f);return t*t*(3-2*t);}
/** A color with its alpha changed by a factor. */
D3DCOLOR faded(D3DCOLOR c,float by){return (c&0xffffff)|DWORD(float(c>>24)*by+.5f)<<24;}

/** Draws the patterns. All of them are drawn around the middle of the screen, most of them in units of a pixel. */
bool drawPatterns(const SceneRoom& room,float part){
    const int kind=scenePattern();
    // Up to here the pattern is as in the game's picture, whose corners are 734 from the middle. What ends further
    // outside, at 800 or later, fades out before that.
    constexpr float kSame=736,kEnd=800;
    const float grow=kind==1?12.5f:kind==2?25.f:1.f;                   // these two are drawn in larger units
    /** Goes through the corners of a triangle at a time. */
    const auto each=[](std::vector<char>& data,UINT stride,const auto& what){
        if(stride!=sizeof(FlatVertex))return;
        for(size_t i=0;i+3*stride<=data.size();i+=3*stride){
            FlatVertex v[3];
            memcpy(v,&data[i],sizeof v);
            what(v);
            memcpy(&data[i],v,sizeof v);
        }
    };
    bool good=playWide(1u<<PART_PATTERN,room.lens,part,0,0,[&](std::vector<char>& data,UINT stride,const float*){
        if(kind!=6)each(data,stride,[&](FlatVertex (&v)[3]){
            for(auto& c:v)if(const float from=std::hypot(c.x,c.y)*grow;from>kSame)c.color=faded(c.color,1-ramp(kSame,kEnd,from));
        });
        return true;
    });
    // The rays of pattern 6 keep their color from 200 to 800. They go on in the same way: that ring again, from 800 to
    // beyond the corners of the window.
    if(kind==6){
        const float far_=float(std::hypot(double(room.size.cx)/room.size.cy*1280,1280.));
        good=playWide(1u<<PART_PATTERN,room.lens,part,0,0,[&](std::vector<char>& data,UINT stride,const float*){
            each(data,stride,[&](FlatVertex (&v)[3]){
                bool ring=true;
                for(auto& c:v){const float from=std::hypot(c.x,c.y);ring=ring&&(std::abs(from-200)<4||std::abs(from-800)<16);}
                for(auto& c:v){
                    if(!ring){c.color=0;continue;}
                    // Both rings of the game come from the same table of sines, which is not exact. With this very factor
                    // the corners are the game's own, and no crack is left between.
                    const float from=std::hypot(c.x,c.y),by=from<500?4:far_/from;
                    c.x*=by;c.y*=by;
                }
            });
            return true;
        })&&good;
    }
    return good;
}
/** Draws the sparks: those of the game where they are, and copies of all of them in the next screens to both sides. */
bool drawSparks(const SceneRoom& room,float part){
    bool good=playWide(1u<<PART_SPARK,room.lens,part);
    const double screens=double(room.size.cx)/(room.place.right-room.place.left);
    const int sides=int(std::ceil((screens-1)/2));
    const float edge=.08f;         // the copies come and go here beside the seam
    for(int n=1;n<=sides;++n)for(const int way:{-1,1}){
        const float down=float(std::fmod(n*(way>0?.381966:.618034),1.)); // another height, or the copies would be seen as such
        for(const float up:{down,down-1})
            good=playWide(1u<<PART_SPARK,room.lens,part,way*n,up,[&](std::vector<char>& data,UINT stride,const float* at){
                const float x=at[0]+float(way*n),y=at[1]+up,beside=way>0?x-1:-x;
                if(at[0]<0||at[0]>1||at[1]<0||at[1]>1||y<-.1f||y>1.1f)return false;
                const float by=ramp(0,edge,beside)*ramp(0,.05f,std::min(at[0],1-at[0]))*ramp(0,.05f,std::min(at[1],1-at[1]));
                if(by<=0||stride<16)return false;
                for(size_t i=0;i+stride<=data.size();i+=stride){D3DCOLOR c;memcpy(&c,&data[i+12],4);c=faded(c,by);memcpy(&data[i+12],&c,4);}
                return true;
            })&&good;
    }
    return good;
}

/** Whether a box can be seen at all: not when all of its corners are beyond the same edge. */
bool inSight(const Vec3& low,const Vec3& high,const D3DXMATRIX& m){
    int out[5]{};
    for(int i=0;i<8;++i){
        const float x=i&1?high.x:low.x,y=i&2?high.y:low.y,z=i&4?high.z:low.z;
        const float cx=x*m._11+y*m._21+z*m._31+m._41,cy=x*m._12+y*m._22+z*m._32+m._42,cz=x*m._13+y*m._23+z*m._33+m._43,cw=x*m._14+y*m._24+z*m._34+m._44;
        out[0]+=cx<-cw;out[1]+=cx>cw;out[2]+=cy<-cw;out[3]+=cy>cw;out[4]+=cz<0;
    }
    return std::none_of(std::begin(out),std::end(out),[](int n){return n==8;});
}
/**
 * Draws a model like ModelPose::Draw() and ModelPose::DrawInstances(), but at once and not in batches.
 *
 * Lines are one pixel of the game thick. In a low window those become darker when the game's picture is shrunk, in a high
 * one they become thicker, and both is done here too.
 * @param d      The device.
 * @param p      The model.
 * @param to     From the model to the window.
 * @param color  Its color.
 * @param size   Size of the window.
 */
void drawModel(IDirect3DDevice9* d,Prop& p,const D3DXMATRIX& to,const Color& color,SIZE size){
    static ID3DXConstantTable* asked[2]{};
    static D3DXHANDLE names[2][2]{};
    const float thick=float(size.cy)/1280;
    Color thin=color;
    thin.a*=std::min(1.f,thick);
    const auto set=[&](int kind,ID3DXConstantTable* table,IDirect3DVertexShader9* shader,IDirect3DPixelShader9* pixels,bool lines){
        if(asked[kind]!=table){asked[kind]=table;names[kind][0]=table->GetConstantByName(nullptr,"s_color");names[kind][1]=table->GetConstantByName(nullptr,"s_WVS");}
        d->SetVertexShader(shader);d->SetPixelShader(pixels);
        table->SetVector(d,names[kind][0],reinterpret_cast<const D3DXVECTOR4*>(lines?&thin:&color));
        table->SetMatrix(d,names[kind][1],&to);
    };
    const auto draw=[&](IDirect3DVertexBuffer9* corners,IDirect3DIndexBuffer9* indices,unsigned count,IDirect3DTexture9* picture,D3DPRIMITIVETYPE type){
        const UINT shapes=type==D3DPT_LINELIST?count/2:count/3;
        if(!corners||!shapes)return;
        const bool lines=type==D3DPT_LINELIST;
        if(picture)set(1,texturedRenderer->constants,texturedRenderer->shader,nullptr,lines);
        else set(0,modelRenderer->constants,modelRenderer->shader,modelRenderer->pixels,lines);
        d->SetTexture(0,picture);
        d->SetFVF(picture?D3DFVF_XYZ|D3DFVF_TEX1:D3DFVF_XYZ);
        d->SetStreamSource(0,corners,0,picture?20:12);
        if(indices)d->SetIndices(indices);
        const auto go=[&]{if(indices)d->DrawIndexedPrimitive(type,0,0,count,0,shapes);else d->DrawPrimitive(type,0,shapes);};
        go();
        if(!lines||thick<1.3f)return;
        // Once more beside it, where the line is not yet: what is there already has the same depth.
        d->SetRenderState(D3DRS_ZFUNC,D3DCMP_LESS);
        const float step=thick-1;
        for(const auto [x,y]:{std::pair{step,0.f},{0.f,step},{step,step}}){
            D3DXMATRIX shifted=to;
            for(int r=0;r<4;++r){float* row=&(&shifted._11)[r*4];row[0]+=row[3]*2*x/float(size.cx);row[1]-=row[3]*2*y/float(size.cy);}
            (picture?texturedRenderer->constants:modelRenderer->constants)->SetMatrix(d,names[picture?1:0][1],&shifted);
            go();
        }
        d->SetRenderState(D3DRS_ZFUNC,D3DCMP_LESSEQUAL);
    };
    for(int i=0;i<p.model->groupCount;++i){
        const auto& group=p.model->groups[i];
        const auto& own=p.groupBuffers[i];
        if(p.instanced){           // the edges alone
            if(!own.lineCount)continue;
            if(group.jointCount>0){draw(own.lineVertices,own.lineIndices,own.lineCount,nullptr,D3DPT_LINELIST);continue;}
            IDirect3DVertexBuffer9* corners;
            IDirect3DIndexBuffer9* indices;
            const int count=p.model->Instance(i,&corners,&indices);
            draw(corners,indices,unsigned(count),nullptr,D3DPT_LINELIST);
        }else for(int k=0;k<group.meshCount;++k){
            const auto& mesh=group.meshes[k];
            if(mesh.kind==1)draw(own.vertices[k],nullptr,own.counts[k],nullptr,D3DPT_LINELIST);
            else if(mesh.kind==0&&group.jointCount>0)draw(own.vertices[k],nullptr,own.counts[k],mesh.texture>=0?p.model->TextureOf(i,k):nullptr,D3DPT_TRIANGLELIST);
            else if(mesh.kind==0){
                IDirect3DVertexBuffer9* corners;
                IDirect3DIndexBuffer9* indices;
                p.model->Buffers(i,k,&corners,&indices);
                draw(corners,indices,own.counts[k],nullptr,D3DPT_TRIANGLELIST);
            }
        }
    }
}
/**
 * Finds the models that would tell beside the picture where the route goes: thin ones that lie along it. Hardly any chart
 * has one. Of 263 charts it were 4, such as the pole of a spiral staircase around which the player flies.
 * @param t    The song.
 * @param now  Its time in ms.
 * @return For each model when the route leaves it, in ms. -1 for all others. Worked out once for each chart.
 */
const std::vector<int>& routeModels(CTuneGameManager* t,float now){
    static const StageData* of=nullptr;
    static const Prop* props=nullptr;
    static std::vector<int> tells;
    auto* stage=t->stage;
    if(of==stage&&props==stage->props&&tells.size()==size_t(stage->propCount))return tells;
    of=stage;props=stage->props;
    tells.assign(size_t(stage->propCount),-1);
    constexpr float kThin=3,       // the second largest size of such a model, in the unit of the chart
        kNear=.3f,                 // how far from it the route may be
        kLong=5;                   // how long the route has to go along it
    std::vector<Vec3> route;
    int found=0;
    for(int i=0;i<stage->propCount;++i){
        auto& p=stage->props[i];
        if(!p.HasModel()||p.parent)continue;
        Matrix place;
        t->PropMatrix(&place,&p,now);
        const auto axis=[&](int r){return Vec3{place.m[r][0],place.m[r][1],place.m[r][2]};};
        const auto cross=[](const Vec3& a,const Vec3& b){return Vec3{a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};};
        const auto dot=[](const Vec3& a,const Vec3& b){return a.x*b.x+a.y*b.y+a.z*b.z;};
        const Vec3 x=axis(0),y=axis(1),z=axis(2),back[3]={cross(y,z),cross(z,x),cross(x,y)};
        const float all=dot(x,back[0]),low[3]={p.low.x,p.low.y,p.low.z},high[3]={p.high.x,p.high.y,p.high.z},
            grows[3]={std::sqrt(dot(x,x)),std::sqrt(dot(y,y)),std::sqrt(dot(z,z))};
        float size[3];
        for(int a=0;a<3;++a)size[a]=grows[a]*(high[a]-low[a]);
        std::sort(size,size+3);
        if(std::abs(all)<1e-12f||size[1]>=kThin||size[2]<kLong)continue;
        if(route.empty())for(int ms=0;ms<int(stage->pathEnd*1000);ms+=20)route.push_back(stage->PositionAt(ms));
        float along=0;
        int last=-1;
        for(size_t k=1;k<route.size();++k){
            const Vec3 to={route[k].x-place.m[3][0],route[k].y-place.m[3][1],route[k].z-place.m[3][2]};
            bool inside=true;
            for(int a=0;a<3;++a){const float at=dot(to,back[a])/all,room=kNear/std::max(grows[a],1e-6f);inside=inside&&at>=low[a]-room&&at<=high[a]+room;}
            if(!inside)continue;
            along+=std::hypot(route[k].x-route[k-1].x,route[k].y-route[k-1].y,route[k].z-route[k-1].z);
            last=int(k)*20;
        }
        if(along>kLong){tells[size_t(i)]=last;++found;}
    }
    if(found)flow::note("Beside song %d, difficulty %d: %d of %d models lie along the route and only show when it has passed them",Options()->stageId,Options()->difficulty,found,stage->propCount);
    return tells;
}
/** Draws the models, like CTuneGameManager::DrawProps(), for the wider screen. */
void drawModels(IDirect3DDevice9* d,const SceneRoom& room,float part){
    auto* t=Tune();
    auto* stage=t->stage;
    D3DMATRIX view,screen;
    float time=0;
    if(!sceneCamera(part,view,screen,time))return;
    // The kind of fog that a graphics card takes depends on the projection, also with a shader.
    d->SetTransform(D3DTS_PROJECTION,&screen);
    for(int i=0;i<4;++i){
        float* row=&(&screen._11)[i*4];
        row[0]=float(row[0]*room.lens.scaleX+row[3]*room.lens.moveX);
        row[1]=float(row[1]*room.lens.scaleY+row[3]*room.lens.moveY);
    }
    D3DXMATRIX both;
    D3DXMatrixMultiply(&both,static_cast<const D3DXMATRIX*>(&view),static_cast<const D3DXMATRIX*>(&screen));
    DWORD fog[4]{};
    if((forceFog||stage->fog)&&sceneFog(fog)){
        d->SetRenderState(D3DRS_FOGENABLE,TRUE);
        d->SetRenderState(D3DRS_FOGCOLOR,fog[0]);d->SetRenderState(D3DRS_FOGDENSITY,fog[1]);d->SetRenderState(D3DRS_FOGTABLEMODE,fog[2]);
    }
    d->SetRenderState(D3DRS_ZENABLE,TRUE);
    d->SetRenderState(D3DRS_ZWRITEENABLE,TRUE);
    const float now=t->time,end=stage->finish*1000,ending=end<now?std::clamp(1-(now-end)/100,0.f,1.f):1.f;
    int count=0;
    const auto& tells=routeModels(t,now);
    for(int i=0;i<stage->propCount;++i){
        auto* p=&stage->props[i];
        if(!p->HasModel()||float(tells[size_t(i)])>now)continue;
        float shows=1,way=0;
        if(const int k=stage->PropIndex(int(now),p->showCount,p->showTimes,&way);k>=0){ // the same as in the game
            bool shown=p->shows[k];
            if(k+1<p->showCount&&shown!=p->shows[k+1]&&p->showTimes[k+1].blend&&now+250>=float(p->showTimes[k+1].time)){
                shown=true;
                shows=std::max(0.f,(float(p->showTimes[k+1].time)-now)/250);
                if(p->shows[k+1])shows=1-shows;
            }
            if(!shown)continue;
        }
        Color color;
        if(p->parent){
            Color own;
            t->PropColor(&color,p->parent,now);
            t->PropColor(&own,p,now);
            color.Tint(own);
        }else t->PropColor(&color,p,now);
        color.a*=shows*(p->staysAtEnd?1:ending);
        if(const int passed=tells[size_t(i)];passed>=0)color.a*=std::min(1.f,(now-float(passed))/500);
        if(color.a<=0)continue;
        Matrix place;
        if(p->parent){
            Matrix own;
            t->PropMatrix(&place,p->parent,time);
            t->PropMatrix(&own,p,time);
            place.Multiply(own);
        }else t->PropMatrix(&place,p,time);
        D3DXMATRIX to;
        D3DXMatrixMultiply(&to,reinterpret_cast<const D3DXMATRIX*>(&place),&both);
        if(!inSight(p->low,p->high,to))continue;
        if(p->pulses){
            HsvColor hsv;
            hsv.FromRgb(int(color.r*255),int(color.g*255),int(color.b*255));
            hsv.saturation=hsv.saturation*t->swing*.5f+hsv.saturation*.5f;
            hsv.value=hsv.value*.6f+hsv.value*t->swing*.4f;
            hsv.ToRgb();
            color.Place(float(hsv.r)/255,float(hsv.g)/255,float(hsv.b)/255,color.a);
        }
        drawModel(d,*p,to,color,room.size);
        ++count;
    }
    d->SetRenderState(D3DRS_FOGENABLE,FALSE);
    d->SetRenderState(D3DRS_ZENABLE,FALSE);
    d->SetRenderState(D3DRS_ZWRITEENABLE,FALSE);
    d->SetVertexShader(nullptr);d->SetPixelShader(nullptr);d->SetTexture(0,nullptr);
    d->SetIndices(nullptr);
    drawn+=count;most=std::max(most,count);
}
}
void drawCover(const Cover& c,const SceneRoom& room){
    auto* d=realDevice();
    usual(d);
    d->SetRenderState(D3DRS_ALPHATESTENABLE,FALSE);
    d->SetRenderState(D3DRS_ALPHABLENDENABLE,c.blend);
    d->SetRenderState(D3DRS_SRCBLEND,c.source);
    d->SetRenderState(D3DRS_DESTBLEND,c.destination);
    for(const auto s:{D3DTSS_COLOROP,D3DTSS_ALPHAOP})d->SetTextureStageState(0,s,D3DTOP_SELECTARG2);
    d->SetFVF(D3DFVF_XYZRHW|D3DFVF_DIFFUSE);
    const float w=float(room.size.cx),h=float(room.size.cy);
    const auto x=[&](float at){return float((at*room.lens.scaleX+room.lens.moveX+1)*w/2);};
    const auto y=[&](float at){return float((1-at*room.lens.scaleY-room.lens.moveY)*h/2);};
    // Where it reaches an edge of the game's screen, the colors at that edge go on to the edge of the window.
    const float across[4]={c.left<-.995f?-1:x(c.left),x(c.left),x(c.right),c.right>.995f?w+1:x(c.right)},
        down[4]={c.top>.995f?-1:y(c.top),y(c.top),y(c.bottom),c.bottom<-.995f?h+1:y(c.bottom)};
    for(int r=0;r<3;++r)for(int k=0;k<3;++k){
        const float x0=across[k],x1=across[k+1],y0=down[r],y1=down[r+1];
        if(x1<=x0||y1<=y0)continue;
        const int left=k==2,right=k>0,top=r==2?2:0,bottom=r>0?2:0;
        const Corner corners[4]={{x0,y0,0,1,c.colors[top+left]},{x1,y0,0,1,c.colors[top+right]},{x0,y1,0,1,c.colors[bottom+left]},{x1,y1,0,1,c.colors[bottom+right]}};
        d->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP,2,corners,sizeof(Corner));
    }
    for(const auto s:{D3DTSS_COLOROP,D3DTSS_ALPHAOP})d->SetTextureStageState(0,s,D3DTOP_MODULATE);
}
/**
 * Darkens the picture a little towards the edges of the window, so that the middle keeps the attention, and flashes of the
 * whole screen are not as bright there. It begins with nothing at the game's picture, and without an edge.
 */
static void drawCalm(const SceneRoom& room){
    auto* d=realDevice();
    usual(d);
    d->SetRenderState(D3DRS_ALPHATESTENABLE,FALSE);
    for(const auto s:{D3DTSS_COLOROP,D3DTSS_ALPHAOP})d->SetTextureStageState(0,s,D3DTOP_SELECTARG2);
    d->SetFVF(D3DFVF_XYZRHW|D3DFVF_DIFFUSE);
    const float h=float(room.size.cy),most=float(std::clamp(setting("wide.calm",35),0,100))/100,far_=h*.914f; // half of 3440 x 1440 beside the game
    constexpr int kSteps=24;
    for(const int way:{-1,1}){
        const float from=float(way<0?room.place.left:room.place.right)-.5f,wide=way<0?float(room.place.left):float(room.size.cx-room.place.right);
        Corner corners[(kSteps+1)*2];
        for(int i=0;i<=kSteps;++i){
            const float out=wide*float(i)/kSteps;
            const auto color=D3DCOLOR_ARGB(int(most*ramp(0,1,out/far_)*255+.5f),0,0,0);
            corners[i*2]={from+float(way)*out,-1,0,1,color};corners[i*2+1]={from+float(way)*out,h+1,0,1,color};
        }
        d->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP,kSteps*2,corners,sizeof(Corner));
    }
    for(const auto s:{D3DTSS_COLOROP,D3DTSS_ALPHAOP})d->SetTextureStageState(0,s,D3DTOP_MODULATE);
}
bool drawScene(const SceneRoom& room,float part,bool sparks){
    auto* d=realDevice();
    // The game's own place is covered in the end, so nothing needs to be drawn there.
    const D3DRECT middle{room.place.left+2,room.place.top,room.place.right-2,room.place.bottom};
    if(!setting("wide.check",0))d->Clear(1,&middle,D3DCLEAR_ZBUFFER,0,0,0);
    const auto covers=sceneCovers();
    for(auto& c:covers)if(c.part==PART_OTHER||c.part==PART_BACK)if(c.part==PART_BACK||!c.blend)drawCover(c,room);
    bool good=drawPatterns(room,part);
    usual(d);
    drawModels(d,room,part);
    if(sparks)good=drawSparks(room,part)&&good;
    drawCalm(room);
    for(auto& c:covers)if(c.part==PART_FRONT)drawCover(c,room);
    ++many;
    return good;
}
void sceneTotals(){if(many)flow::note("Beside the songs: %d pictures, %.0f models each, %d at most",many,double(drawn)/many,most);}
}
