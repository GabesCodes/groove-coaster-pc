/**
 * @file
 * The recorder, see `tape.hpp`.
 */
#include "tape.hpp"
#include "flip.hpp"
#include "hd.hpp"
#include "../../decomp/src/avatar.h"
#include "../../decomp/src/draw.h"
/** Opens the private fields of the game's classes to this file: it reads the time of the song. */
#define private public
#include "../../decomp/src/tune.h"
#undef private
#include "../../decomp/src/setup.h"
#include "display.hpp"
#include "store.hpp"
#include <array>
#include <cstdint>
#include <cstring>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <wrl/client.h>
using Microsoft::WRL::ComPtr;

namespace pc {
namespace {
/** Render states that drawing depends on. */
constexpr D3DRENDERSTATETYPE kStates[]={D3DRS_ZENABLE,D3DRS_FILLMODE,D3DRS_SHADEMODE,D3DRS_ZWRITEENABLE,D3DRS_ALPHATESTENABLE,D3DRS_SRCBLEND,
    D3DRS_DESTBLEND,D3DRS_CULLMODE,D3DRS_ZFUNC,D3DRS_ALPHAREF,D3DRS_ALPHAFUNC,D3DRS_DITHERENABLE,D3DRS_ALPHABLENDENABLE,D3DRS_FOGENABLE,
    D3DRS_SPECULARENABLE,D3DRS_FOGCOLOR,D3DRS_FOGTABLEMODE,D3DRS_FOGSTART,D3DRS_FOGEND,D3DRS_FOGDENSITY,D3DRS_TEXTUREFACTOR,D3DRS_CLIPPING,
    D3DRS_LIGHTING,D3DRS_COLORVERTEX,D3DRS_COLORWRITEENABLE,D3DRS_BLENDOP,D3DRS_SCISSORTESTENABLE,D3DRS_ANTIALIASEDLINEENABLE,
    D3DRS_SEPARATEALPHABLENDENABLE,D3DRS_SRCBLENDALPHA,D3DRS_DESTBLENDALPHA,D3DRS_BLENDOPALPHA,D3DRS_FOGVERTEXMODE,D3DRS_RANGEFOGENABLE,
    D3DRS_BLENDFACTOR,D3DRS_DIFFUSEMATERIALSOURCE};
/** Sampler states that drawing depends on. The first two are the filters, see play(). */
constexpr D3DSAMPLERSTATETYPE kSampling[]={D3DSAMP_MAGFILTER,D3DSAMP_MINFILTER,D3DSAMP_MIPFILTER,D3DSAMP_ADDRESSU,D3DSAMP_ADDRESSV,
    D3DSAMP_BORDERCOLOR,D3DSAMP_MIPMAPLODBIAS};
/** Texture stage states that drawing depends on. */
constexpr D3DTEXTURESTAGESTATETYPE kStages[]={D3DTSS_COLOROP,D3DTSS_COLORARG1,D3DTSS_COLORARG2,D3DTSS_ALPHAOP,D3DTSS_ALPHAARG1,D3DTSS_ALPHAARG2,
    D3DTSS_TEXCOORDINDEX,D3DTSS_TEXTURETRANSFORMFLAGS};
constexpr UINT kMovieCorner=28;    ///< Bytes of a corner in the menus' movies, see `anim_draw.cpp`.
constexpr UINT kConstants=96;      ///< Registers of the vertex shaders that are kept. The game uses fewer.
/** Everything outside of a draw call that it depends on. */
struct Look {
    DWORD states[std::size(kStates)]; ///< The render states.
    DWORD sampling[2][std::size(kSampling)]; ///< The sampler states of both textures.
    DWORD stages[2][std::size(kStages)]; ///< The texture stages.
    ComPtr<IDirect3DBaseTexture9> textures[2]; ///< The textures.
    ComPtr<IDirect3DVertexShader9> vertexShader; ///< The vertex shader, or none.
    ComPtr<IDirect3DPixelShader9> pixelShader; ///< The pixel shader, or none.
    ComPtr<IDirect3DVertexDeclaration9> layout; ///< Layout of the corners. Not used when #format is.
    DWORD format=0;                ///< The same as a format code, 0 for none.
    ComPtr<IDirect3DVertexBuffer9> streams[2]; ///< The buffers.
    UINT offsets[2]{},             ///< Where they begin, in bytes.
        strides[2]{},              ///< Bytes of an entry.
        often[2]{1,1};             ///< How often each is used, for copies of a mesh.
    ComPtr<IDirect3DIndexBuffer9> indices; ///< The indices, or none.
    float constants[kConstants][4]; ///< Registers of the vertex shader.
    D3DMATRIX world,               ///< For drawing without a shader: from the thing to the world.
        view,                      ///< To the camera.
        projection;                ///< To the screen.
    D3DVIEWPORT9 viewport;         ///< The part of the target.
    RECT scissor;                  ///< Nothing is drawn outside of it, if that is switched on.
    ComPtr<IDirect3DSurface9> target; ///< The target. None for the screen.
    bool deep=false;               ///< There is a depth buffer.
};
/** A matrix in double precision, for vectors on its left as Direct3D has it: x, y and z of the place are 12 to 14. */
using Matrix4=std::array<double,16>;
/** What a camera sees: view times projection, and how that goes on. */
struct Camera {
    D3DMATRIX view,                ///< From the world to the camera.
        projection;                ///< From there to the screen.
    Matrix4 back;                  ///< From the screen to the world.
    Matrix4 by{};                  ///< What #view changed by since the last frame.
    bool known=false,              ///< #by is known.
        moving=false;              ///< It changed in the last two frames in nearly the same way, so it will go on.
};
/** A thing in the scene of a camera. */
struct Thing {
    std::uint64_t kind=0,          ///< Things of the same kind can be the same one in two frames.
        looks=0;                   ///< Its corners. Tells apart two that are at the same place.
    Matrix4 at{},                  ///< Its place in the world, which has nothing to do with the camera.
        by{};                      ///< What that changed by since the last frame.
    bool known=false,              ///< #by is known: it was found in the frame before without a doubt.
        moving=false,              ///< Its place changed in the last two frames in nearly the same way.
        turning=false,             ///< The same for its direction and size.
        faces=false,               ///< It is a flat picture that always looks at the camera.
        still=false,               ///< It has kept its place.
        rides=false;               ///< It goes along the track with the player. This counts more than #moving.
};
/** A matrix in the registers of a shader, or in a list of copies, that takes a thing to the screen. */
struct Placed {
    UINT where;                    ///< The register, or the number of the copy.
    int thing;                     ///< Place in Frame::things.
    bool turned;                   ///< Rows and columns are swapped.
};
/** A call that was noted. */
struct Call {
    enum Kind {CLEAR,DRAW,INDEXED,CORNERS} what=DRAW; ///< Which one: Clear, DrawPrimitive, and so on.
    Look look;                     ///< The state at that time.
    D3DPRIMITIVETYPE type=D3DPT_TRIANGLELIST; ///< Kind of shapes.
    UINT start=0,                  ///< First corner or index.
        shapes=0,                  ///< Number of shapes.
        least=0,                   ///< Lowest corner used.
        corners=0;                 ///< Number of corners.
    INT base=0;                    ///< Added to the indices.
    std::vector<char> data;        ///< #CORNERS: the corners themselves.
    UINT stride=0;                 ///< Bytes of one of them.
    std::vector<char> copies;      ///< The game's list of copies of a mesh, which it writes anew all the time.
    DWORD flags=0,                 ///< #CLEAR: what is cleared.
        color=0;                   ///< The color.
    float z=1;                     ///< The depth.
    int camera=-1,                 ///< Place in Frame::cameras. -1 for everything flat, such as menus and texts.
        thing=-1;                  ///< Place in Frame::things of what is drawn without a shader, or -1.
    std::vector<Placed> matrices,  ///< Things in the registers.
        copied;                    ///< Things in #copies.
    std::vector<UINT> riders;      ///< Corners in #data that are at the player: ends of the track and of long notes.
    TapePart part=PART_OTHER;      ///< What it belongs to in a song.
    std::vector<UINT> flatMatrices; ///< Registers with matrices of a flat picture, which has no #matrices.
};
/** A frame that was noted. */
struct Frame {
    std::vector<Call> calls;       ///< The calls in order.
    std::vector<Camera> cameras;   ///< The cameras in them, by the time of their first use.
    std::vector<Thing> things;     ///< What has a place in their scenes.
    bool song=false;               ///< A song is played, and the next two count.
    Vec3 player{};                 ///< Where the player is on the track.
    float time=0;                  ///< Time in the song in milliseconds.
    bool scene=false;              ///< It shows the song itself, not a menu over it.
    /** Forgets it. */
    void clear(){song=scene=false;calls.clear();cameras.clear();things.clear();}
};
Frame writing,                     ///< The frame that is being drawn.
    now,                           ///< The last complete one.
    before,                        ///< The one before it.
    kept;                          ///< The last one of a song, while the game is held in a menu, see sceneTape().
constexpr size_t kMostCalls=60000; ///< Far more than a frame has.
bool on=false;                     ///< Calls are noted.
bool ownLayout=false;              ///< The game has set a layout of its own. GetFVF() then names the nearest format, which can have another order.
/** How far a song is with drawing a frame. It sets the same three matrices for the screen in every one. */
enum Stage {STAGE_NONE,            ///< Not begun, or no song.
    STAGE_BEHIND,                  ///< Colors and patterns of the background.
    STAGE_SCENERY,                 ///< The models.
    STAGE_FRONT                    ///< Track, notes, avatar, sparks and display.
} stage=STAGE_NONE;                ///< Where it is now.
std::vector<UINT> matrixRegisters; ///< Where matrices were written since the last draw call.
ComPtr<IDirect3DSurface9> screen;  ///< The game's own back buffer.
ComPtr<IDirect3DVertexBuffer9> copyRoom; ///< Room for the copies of a mesh, for play().
UINT copyAt=0;                     ///< Where it is free.
constexpr UINT kCopyRoom=1<<20;    ///< Its size in bytes.
TapeReport report{};               ///< See tapeReport().
double longest=0;                  ///< See TapeReport::longest.

/** How many corners a call uses. */
UINT cornersOf(D3DPRIMITIVETYPE type,UINT shapes){
    switch(type){
    case D3DPT_POINTLIST:return shapes;
    case D3DPT_LINELIST:return shapes*2;
    case D3DPT_LINESTRIP:return shapes+1;
    case D3DPT_TRIANGLELIST:return shapes*3;
    default:return shapes+2;
    }
}
/** Adds a value to the mark of a kind. */
std::uint64_t mixed(std::uint64_t mark,std::uint64_t value){return (mark^value)*0x100000001b3ull+(mark>>29);}
/** The same for an address. */
std::uint64_t mixed(std::uint64_t mark,const void* p){return mixed(mark,std::uint64_t(reinterpret_cast<uintptr_t>(p)));}
/** The state of the device as it is now. */
void look(IDirect3DDevice9* d,Look& l){
    for(size_t i=0;i<std::size(kStates);++i)d->GetRenderState(kStates[i],&l.states[i]);
    for(DWORD s=0;s<2;++s){
        for(size_t i=0;i<std::size(kSampling);++i)d->GetSamplerState(s,kSampling[i],&l.sampling[s][i]);
        for(size_t i=0;i<std::size(kStages);++i)d->GetTextureStageState(s,kStages[i],&l.stages[s][i]);
        d->GetTexture(s,&l.textures[s]);
        d->GetStreamSource(s,&l.streams[s],&l.offsets[s],&l.strides[s]);
        d->GetStreamSourceFreq(s,&l.often[s]);
    }
    d->GetVertexShader(&l.vertexShader);
    d->GetPixelShader(&l.pixelShader);
    if(ownLayout)d->GetVertexDeclaration(&l.layout);else d->GetFVF(&l.format);
    d->GetIndices(&l.indices);
    if(l.vertexShader)d->GetVertexShaderConstantF(0,l.constants[0],kConstants);
    // Also with a shader: the kind of fog depends on the projection.
    d->GetTransform(D3DTS_WORLD,&l.world);
    d->GetTransform(D3DTS_VIEW,&l.view);
    d->GetTransform(D3DTS_PROJECTION,&l.projection);
}
/** Target, viewport and scissor as they are now. */
void place(IDirect3DDevice9* d,Look& l){
    d->GetViewport(&l.viewport);
    d->GetScissorRect(&l.scissor);
    d->GetRenderTarget(0,&l.target);
    if(!screen)d->GetBackBuffer(0,0,D3DBACKBUFFER_TYPE_MONO,&screen);
    if(l.target==screen)l.target.Reset();
    ComPtr<IDirect3DSurface9> depth;
    d->GetDepthStencilSurface(&depth);
    l.deep=depth!=nullptr;
}
/** First `a`, then `b`. */
Matrix4 product(const Matrix4& a,const Matrix4& b){
    Matrix4 m{};
    for(int y=0;y<4;++y)for(int x=0;x<4;++x)for(int i=0;i<4;++i)m[y*4+x]+=a[y*4+i]*b[i*4+x];
    return m;
}
/** The same numbers in double precision, also with rows and columns swapped. */
Matrix4 precise(const float* from,bool turned=false){
    Matrix4 m;
    for(int y=0;y<4;++y)for(int x=0;x<4;++x)m[y*4+x]=turned?from[x*4+y]:from[y*4+x];
    return m;
}
/** Undoes a matrix. False if it cannot be undone. */
bool undo(Matrix4 m,Matrix4& out){
    out={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
    for(int c=0;c<4;++c){
        int best=c;
        for(int y=c+1;y<4;++y)if(std::abs(m[y*4+c])>std::abs(m[best*4+c]))best=y;
        const double top=m[best*4+c];
        if(std::abs(top)<1e-12)return false;
        for(int x=0;x<4;++x){std::swap(m[c*4+x],m[best*4+x]);std::swap(out[c*4+x],out[best*4+x]);}
        for(int x=0;x<4;++x){m[c*4+x]/=top;out[c*4+x]/=top;}
        for(int y=0;y<4;++y)if(y!=c){
            const double f=m[y*4+c];
            for(int x=0;x<4;++x){m[y*4+x]-=f*m[c*4+x];out[y*4+x]-=f*out[c*4+x];}
        }
    }
    return true;
}
/** The camera of a call, new or known. -1 when its picture is flat: only a projection with a depth makes a scene. */
int cameraOf(const Look& l){
    if(std::abs(l.projection._34)<1e-6f)return -1;
    for(size_t i=writing.cameras.size();i-->0;)
        if(!memcmp(&writing.cameras[i].view,&l.view,64)&&!memcmp(&writing.cameras[i].projection,&l.projection,64))return int(i);
    Camera c;
    c.view=l.view;c.projection=l.projection;
    if(!undo(product(precise(&l.view._11),precise(&l.projection._11)),c.back))return -1;
    writing.cameras.push_back(c);
    return int(writing.cameras.size())-1;
}
/** Adds a thing to the frame that is being written. */
int thing(std::uint64_t kind,std::uint64_t looks,const Matrix4& at){
    Thing t;
    t.kind=kind;t.looks=looks;t.at=at;
    writing.things.push_back(t);
    return int(writing.things.size())-1;
}
/**
 * Finds the place in the world of something that a matrix takes straight to the screen.
 * @param from      The matrix.
 * @param camera    The camera that is part of it.
 * @param kind      Its kind.
 * @param[out] out  The thing.
 * @return False when the matrix is something else: without the camera there has to be a plain place in the world.
 */
bool findPlace(const float* from,const Camera& camera,std::uint64_t kind,Placed& out){
    for(const bool turned:{true,false}){
        const auto at=product(precise(from,turned),camera.back);
        const double size=1+std::abs(at[12])+std::abs(at[13])+std::abs(at[14]);
        if(std::abs(at[3])+std::abs(at[7])+std::abs(at[11])<1e-3&&std::abs(at[15]-1)<1e-3*size){
            out.thing=thing(kind,0,at);
            out.turned=turned;
            return true;
        }
    }
    return false;
}
/** The song that is drawn now, or NULL. */
CTuneGameManager* song(){auto* t=Tune();return t&&t->Step()==STEP_PLAY&&t->stage?t:nullptr;}
/** Finds the corners of a call that are at the player. A band has two for each point, on both sides of it or one on it. */
void findRiders(Call& c){
    auto* t=song();
    if(!t||c.stride<12||(c.type!=D3DPT_LINELIST&&c.type!=D3DPT_LINESTRIP&&c.type!=D3DPT_TRIANGLESTRIP))return;
    const auto& me=t->Here();
    const auto corner=[&](size_t i){std::array<float,3> v;memcpy(v.data(),&c.data[i*c.stride],12);return v;};
    const auto near_=[&](float x,float y,float z){return std::hypot(x-me.x,y-me.y,z-me.z)<.04f;}; // more than a millisecond of way
    const size_t many=c.data.size()/c.stride;
    const bool band=c.type==D3DPT_TRIANGLESTRIP;
    if(band&&many>=6&&many%6==0&&corner(0)==corner(1)&&corner(4)==corner(5)){ // CTuneGameManager::DrawBand(): from twice, its side, to
        for(size_t i=0;i<many;i+=6)if(const auto v=corner(i);near_(v[0],v[1],v[2]))for(size_t k=0;k<3;++k)c.riders.push_back(UINT(i+k));
        return;
    }
    size_t other=1;                    // from one side of the band to the other: a single piece may lie either way
    if(band&&many==4){
        const auto a=corner(0),b=corner(1),c_=corner(2);
        const auto& last=t->Before();
        const double x=me.x-last.x,y=me.y-last.y,z=me.z-last.z;
        const auto along=[&](const auto& w){
            const double dx=w[0]-a[0],dy=w[1]-a[1],dz=w[2]-a[2];
            return std::abs(dx*x+dy*y+dz*z)/std::max(1e-9,std::hypot(dx,dy,dz));
        };
        if(along(b)>along(c_))other=2;
    }
    for(size_t i=0;i<many;++i){
        const auto v=corner(i);
        bool here=near_(v[0],v[1],v[2]);
        if(!here&&band&&(i^other)<many){
            const auto w=corner(i^other);
            here=near_(w[0],w[1],w[2])||near_((v[0]+w[0])/2,(v[1]+w[1])/2,(v[2]+w[2])/2);
        }
        if(here)c.riders.push_back(UINT(i));
    }
}
/** Finds everything in a draw call that has a place in a scene. */
void findThings(Call& c){
    const auto& l=c.look;
    const auto matrices=std::exchange(matrixRegisters,{});
    c.camera=cameraOf(l);
    if(c.camera<0){if(l.vertexShader)c.flatMatrices=matrices;return;}
    const auto& camera=writing.cameras[size_t(c.camera)];
    std::uint64_t kind=mixed(mixed(mixed(14695981039346656037ull,c.what*16+c.type),l.vertexShader.Get()),l.textures[0].Get());
    kind=mixed(mixed(kind,c.stride),l.target.Get());
    if(c.what!=Call::CORNERS)kind=mixed(mixed(mixed(mixed(kind,l.streams[0].Get()),l.indices.Get()),c.start),c.shapes);
    if(l.vertexShader)for(const UINT r:matrices){
        Placed p{r,-1,false};
        if(r+4<=kConstants&&findPlace(l.constants[r],camera,mixed(kind,r+1),p))c.matrices.push_back(p);
    }else if((l.format&D3DFVF_POSITION_MASK)!=D3DFVF_XYZRHW){
        std::uint64_t looks=c.data.size();
        for(size_t i=0;i+4<=std::min<size_t>(c.data.size(),256);i+=4){unsigned v;memcpy(&v,&c.data[i],4);looks=mixed(looks,v);}
        c.thing=thing(mixed(kind,100),looks,precise(&l.world._11));
        auto& t=writing.things.back();                                 // its third axis against that of the camera
        const double z[]={l.view._13,l.view._23,l.view._33},size=std::hypot(t.at[8],t.at[9],t.at[10]);
        t.faces=c.what==Call::CORNERS&&size>0&&std::abs(std::abs(t.at[8]*z[0]+t.at[9]*z[1]+t.at[10]*z[2])/size-1)<1e-5;
    }
    for(size_t i=0;(i+1)*sizeof(ModelInstance)<=c.copies.size();++i){
        Placed p{UINT(i),-1,false};
        float at[16];
        memcpy(at,&c.copies[i*sizeof(ModelInstance)],64);
        if(findPlace(at,camera,mixed(mixed(mixed(0,l.streams[0].Get()),l.indices.Get()),c.type),p))c.copied.push_back(p);
    }
    if(!c.data.empty()&&(c.thing>=0||c.matrices.size()==1)){            // corners that are places in the world themselves
        const auto& at=writing.things[size_t(c.thing>=0?c.thing:c.matrices[0].thing)].at;
        double off=0;
        for(int i=0;i<16;++i)off+=std::abs(at[i]-(i%5==0));
        if(off<.01)findRiders(c);
    }
}
/** Copies a part of a buffer that the game writes anew in every frame. */
std::vector<char> copyOf(IDirect3DVertexBuffer9* from,UINT at,UINT size){
    std::vector<char> out;
    void* data=nullptr;
    D3DVERTEXBUFFER_DESC d{};
    if(FAILED(from->GetDesc(&d))||at>=d.Size)return out;
    size=std::min(size,d.Size-at);
    if(FAILED(from->Lock(at,size,&data,D3DLOCK_READONLY)))return out;
    out.assign(static_cast<char*>(data),static_cast<char*>(data)+size);
    from->Unlock();
    return out;
}
/** Whether the game writes a buffer anew all the time: those of the track, and the lists of copies. */
bool changes(IDirect3DVertexBuffer9* b){
    if(!b)return false;
    if(lineRenderer)for(auto* own:lineRenderer->buffers)if(own==b)return true;
    if(modelRenderer)for(auto& batch:modelRenderer->batches)if(batch.instances==b)return true;
    return false;
}
/** What a call belongs to, by when it comes. Sparks come among the sprites of the notes, see tagSparks(). */
TapePart partOf(const Call& c){
    switch(stage){
    case STAGE_BEHIND:             // the background is one rectangle or four, and no pattern consists of single rectangles
        return c.what==Call::CORNERS&&c.type==D3DPT_TRIANGLESTRIP&&c.shapes==2&&c.look.format==kFlatFormat?PART_BACK:PART_PATTERN;
    case STAGE_SCENERY:return PART_SCENERY;
    case STAGE_FRONT:return PART_FRONT;
    default:return PART_OTHER;
    }
}
/** Finds the sprites of the sparks in the frame that is complete: they are exactly where the song has its sparks. */
void tagSparks(Frame& f){
    const auto* all=Sparks()->sparks;
    for(auto& c:f.calls){
        if(c.part!=PART_FRONT||c.thing<0)continue;
        const auto& at=f.things[size_t(c.thing)].at;
        for(int i=0;i<64;++i)if(all[i].age>=0&&all[i].kind>=0&&std::abs(at[12]-all[i].position.x)+std::abs(at[13]-all[i].position.y)+std::abs(at[14]-all[i].position.z)<1e-5){
            c.part=PART_SPARK;
            break;
        }
    }
}
/** For looking into it: writes the calls of a frame to the log. */
void tell(const Frame& f){
    static const char* const kinds[]={"clear","draw","indexed","corners"};
    static const char* const parts[]={"-","back","pattern","scenery","spark","front"};
    flow::note("Tape: %d calls",int(f.calls.size()));
    for(auto& c:f.calls){
        ComPtr<IDirect3DTexture9> picture;
        D3DSURFACE_DESC size{};
        if(c.look.textures[0]&&SUCCEEDED(c.look.textures[0].As(&picture)))picture->GetLevelDesc(0,&size);
        float from[3]{},to[3]{};
        if(c.what==Call::CORNERS&&c.stride>=12){memcpy(from,&c.data[0],12);memcpy(to,&c.data[c.data.size()-c.stride],12);}
        flow::note("  %s %s, %d shapes of kind %d, %d bytes, format %x, shader %p, picture %p %ux%u, camera %d%s: %.1f %.1f %.1f to %.1f %.1f %.1f",
                   parts[c.part],kinds[c.what],int(c.shapes),int(c.type),int(c.stride),unsigned(c.look.format),static_cast<void*>(c.look.vertexShader.Get()),
                   static_cast<void*>(picture.Get()),size.Width,size.Height,c.camera,c.look.target?", into a picture":"",from[0],from[1],from[2],to[0],to[1],to[2]);
    }
}
/** Notes a draw call, before it is passed on. */
void note(IDirect3DDevice9* d,Call&& c){
    if(writing.calls.size()>=kMostCalls)return;                        // nobody has taken the notes
    look(d,c.look);
    place(d,c.look);
    auto& l=c.look;
    if(c.what==Call::DRAW&&changes(l.streams[0].Get())){               // the track: from now on its own corners
        c.stride=l.strides[0];
        c.data=copyOf(l.streams[0].Get(),l.offsets[0]+c.start*c.stride,cornersOf(c.type,c.shapes)*c.stride);
        l.streams[0].Reset();
        c.what=Call::CORNERS;
        c.start=0;
        // Its corners stay where they are in the world, and only the camera moves.
        findThings(c);
    }else{
        if(c.what!=Call::CORNERS&&changes(l.streams[1].Get())&&(l.often[0]&D3DSTREAMSOURCE_INDEXEDDATA)){
            c.copies=copyOf(l.streams[1].Get(),l.offsets[1],(l.often[0]&0x3fffffff)*l.strides[1]);
            l.streams[1].Reset();
        }
        if(c.what!=Call::CORNERS)c.stride=l.strides[0];
        findThings(c);
    }
    c.part=partOf(c);
    writing.calls.push_back(std::move(c));
}
/** How far the places of two things are apart. */
double apart(const Matrix4& a,const Matrix4& b){return std::hypot(a[12]-b[12],a[13]-b[13],a[14]-b[14]);}
/** How well two things of a kind fit: the place counts, the rest only decides between two at the same place. */
double misfit(const Thing& a,const Thing& b){
    double rest=a.looks==b.looks?0:1e-3;
    for(int i=0;i<11;++i)rest+=std::abs(a.at[i]-b.at[i])*1e-3;
    return apart(a.at,b.at)+rest;
}
/**
 * Notes that a thing of this frame is one of the frame before.
 *
 * It only counts as moving when it has done the same for two frames in a row, or nearly. So a new picture, a jump, or a
 * sharp bend is never drawn half way.
 */
void same(Thing& t,const Thing& old){
    static const double most=setting("picture.most",25)/100.;
    double way=0,change=0,turn=0,turned=0;
    bool grows=false;                  // what pulses with the beat turns back at any moment, so only plain turns go on
    for(int y=0;y<12;y+=4){
        const double a=std::hypot(t.at[y],t.at[y+1],t.at[y+2]),b=std::hypot(old.at[y],old.at[y+1],old.at[y+2]);
        grows|=std::abs(a-b)>1e-3*std::max(a,b);
    }
    for(int i=0;i<16;++i){
        t.by[i]=t.at[i]-old.at[i];
        const double other=t.by[i]-(old.known?old.by[i]:0);
        if(i<12){turn+=t.by[i]*t.by[i];turned+=other*other;}
        else{way+=t.by[i]*t.by[i];change+=other*other;}
    }
    t.known=true;
    t.moving=old.known&&way>0&&change<=most*most*way;
    t.turning=old.known&&turn>0&&turned<=most*most*turn&&!grows;
    // The pieces of a model that turns also change their places. Both go on, or neither, or the pieces come apart.
    if(!t.faces&&way>1e-6&&turn>1e-9&&t.moving!=t.turning)t.moving=t.turning=false;
}
/**
 * Finds the pieces of scenery that move as one, such as the tiles of a floor that slides past. All of them get the same
 * way, or the floor would come apart where one piece is known and the next is not.
 * @param[in,out] these  Things of this frame, all of a kind. Those that were found become -1.
 * @param[in,out] those  The same for the frame before.
 */
void together(std::vector<int>& these,std::vector<int>& those){
    if(these.size()<3||those.size()<3||these.size()>600||those.size()>600)return;
    using Way=std::array<double,3>;
    /** The thing of the frame before from which one has come, if it went this way. */
    const auto from=[&](int a,const Way& w)->int*{
        const auto& at=now.things[size_t(a)].at;
        const double x=at[12]-w[0],y=at[13]-w[1],z=at[14]-w[2],near_=2e-6*(std::abs(x)+std::abs(y)+std::abs(z))+2e-4;
        for(int& b:those)if(b>=0){
            const auto& o=before.things[size_t(b)].at;
            if(std::abs(o[12]-x)<near_&&std::abs(o[13]-y)<near_&&std::abs(o[14]-z)<near_)return &b;
        }
        return nullptr;
    };
    // Each way that a piece from the middle could have come is tried with some others. The shortest that fits is it.
    const auto& first=now.things[size_t(these[these.size()/2])].at;
    std::vector<std::pair<double,Way>> ways;
    for(const int b:those){
        const auto& o=before.things[size_t(b)].at;
        const Way w{first[12]-o[12],first[13]-o[13],first[14]-o[14]};
        if(const double d=std::hypot(w[0],w[1],w[2]);d<5)ways.push_back({d,w});
    }
    std::sort(ways.begin(),ways.end());
    if(ways.size()>30)ways.resize(30);
    for(auto& [d,w]:ways){
        size_t tried=0,good=0;
        for(size_t i=0;i<these.size();i+=std::max<size_t>(1,these.size()/12)){++tried;good+=from(these[i],w)!=nullptr;}
        if(good*4<tried*3)continue;
        const Thing* sample=nullptr;
        for(int& a:these)if(int* b=from(a,w)){
            auto& t=now.things[size_t(a)];
            same(t,before.things[size_t(*b)]);
            if(t.moving)sample=&t;
            a=-1;
        }
        // One that has just gone from one end of the floor to the other.
        for(int& a:these)if(a>=0&&sample){
            auto& t=now.things[size_t(a)];
            for(size_t i=12;i<15;++i)t.by[i]=w[i-12];
            t.known=t.moving=true;
            a=-1;
        }
        for(int& b:those)b=-1;
        return;
    }
}
/**
 * Looks at the ways that were found once more. A model has parts of several kinds, such as a body and its outline. If one
 * of them goes on and another was in doubt, but fits exactly to the same way, it goes on too.
 */
void joinParts(){
    std::vector<const Thing*> ways;
    for(auto& t:now.things){
        if(!t.moving||t.faces||t.rides||ways.size()>=40)continue;
        if(std::none_of(ways.begin(),ways.end(),[&](auto* w){return std::hypot(w->by[12]-t.by[12],w->by[13]-t.by[13],w->by[14]-t.by[14])<1e-3;}))ways.push_back(&t);
    }
    if(ways.empty())return;
    std::unordered_map<std::uint64_t,std::vector<const Thing*>> old;
    for(auto& t:before.things)old[t.kind].push_back(&t);
    for(auto& t:now.things){
        if(t.still||t.moving||t.faces||t.rides)continue;
        const auto those=old.find(t.kind);
        if(those==old.end())continue;
        const double near_=2e-6*(std::abs(t.at[12])+std::abs(t.at[13])+std::abs(t.at[14]))+5e-4;
        const Thing* from=nullptr;
        for(auto* w:ways)for(auto* o:those->second)if(!from&&std::abs(t.at[12]-o->at[12]-w->by[12])<near_&&std::abs(t.at[13]-o->at[13]-w->by[13])<near_&&
            std::abs(t.at[14]-o->at[14]-w->by[14])<near_)from=o;
        if(!from)continue;
        same(t,*from);
        double turn=0;
        for(int i=0;i<12;++i)turn+=t.by[i]*t.by[i];
        t.moving=turn<1e-9||t.turning;
    }
}
/**
 * Finds the things of this frame in the one before.
 *
 * Notes in a row look alike, and each is where the next one was a moment ago. So nothing is concluded from how things
 * have moved until now, or one mistake would confirm itself in every frame. What has not moved in the world is found
 * first: nearly everything. For the rest the nearest one is taken, if no other could be meant as well. What stays unknown
 * keeps its place in the world, which is the right one within a sixtieth of a second.
 */
void follow(){
    report={int(now.calls.size()),int(now.things.size()),0,0,0};
    for(size_t i=0;i<now.cameras.size()&&now.cameras.size()==before.cameras.size();++i){
        auto& c=now.cameras[i];
        const auto& old=before.cameras[i];
        double way=0,change=0;
        for(int k=0;k<16;++k){
            c.by[k]=double((&c.view._11)[k])-double((&old.view._11)[k]);
            const double other=c.by[k]-(old.known?old.by[k]:0);
            way+=c.by[k]*c.by[k];
            change+=other*other;
        }
        c.known=true;
        static const double most=setting("picture.most",25)/100.;
        c.moving=old.known&&way>0&&change<=most*most*way;
        report.moving+=c.moving;
    }
    std::unordered_map<std::uint64_t,std::pair<std::vector<int>,std::vector<int>>> kinds; // by kind: those of now, and those before
    for(size_t i=0;i<now.things.size();++i)kinds[now.things[i].kind].first.push_back(int(i));
    for(size_t i=0;i<before.things.size();++i)if(const auto at=kinds.find(before.things[i].kind);at!=kinds.end())at->second.second.push_back(int(i));
    for(auto& [kind,both]:kinds){
        auto& [these,those]=both;
        const auto of=[](std::vector<Thing>& all,int i)->Thing&{return all[size_t(i)];};
        for(int& a:these){                                             // what has kept its place
            auto& t=of(now.things,a);
            const double near_=1e-4*(1+std::abs(t.at[12])+std::abs(t.at[13])+std::abs(t.at[14]));
            int* best=nullptr;
            double least=0;
            for(int& b:those)if(b>=0&&apart(t.at,of(before.things,b).at)<=near_)
                if(const double d=misfit(t,of(before.things,b));!best||d<least){best=&b;least=d;}
            if(best){same(t,of(before.things,*best));t.moving=false;t.still=true;a=*best=-1;}
        }
        if(now.song&&before.song)for(int& a:these)if(a>=0){             // what has gone the player's way
            auto& t=of(now.things,a);
            const auto& me=now.player;
            const auto& me_=before.player;
            t.rides=std::hypot(t.at[12]-me.x,t.at[13]-me.y,t.at[14]-me.z)<.04;
            auto from=t.at;
            from[12]-=me.x-me_.x;from[13]-=me.y-me_.y;from[14]-=me.z-me_.z;
            for(int& b:those)if(b>=0&&apart(from,of(before.things,b).at)<1e-3){
                same(t,of(before.things,b));
                t.rides=true;
                a=b=-1;
                break;
            }
        }
        std::erase(these,-1);
        std::erase(those,-1);
        together(these,those);
        std::erase(these,-1);
        std::erase(those,-1);
        if(these.size()>50||those.size()>50)continue;                  // a cloud of sparks: nobody could tell them apart
        std::vector<std::tuple<double,int,int>> pairs;
        for(int a:these)for(int b:those)pairs.push_back({misfit(of(now.things,a),of(before.things,b)),a,b});
        std::sort(pairs.begin(),pairs.end());
        std::vector<bool> takenNow(now.things.size()),takenOld(before.things.size());
        for(size_t i=0;i<pairs.size();++i){
            const auto [d,a,b]=pairs[i];
            if(takenNow[size_t(a)]||takenOld[size_t(b)])continue;
            // Another one that is nearly as near, somewhere else, makes it doubtful.
            bool sure=true;
            for(size_t k=0;k<pairs.size()&&sure;++k){
                const auto [e,x,y]=pairs[k];
                if(e*.4>d)break;
                if(x==a&&y!=b&&!takenOld[size_t(y)])sure=apart(of(before.things,y).at,of(before.things,b).at)<d*.2;
                if(y==b&&x!=a&&!takenNow[size_t(x)])sure=sure&&apart(of(now.things,x).at,of(now.things,a).at)<d*.2;
            }
            takenNow[size_t(a)]=takenOld[size_t(b)]=true;
            if(sure)same(of(now.things,a),of(before.things,b));
        }
        // What trembles around the player, such as the word MISS: nearer to where it would be if it went with him.
        if(now.song&&before.song)for(int a:these){
            auto& t=of(now.things,a);
            const auto& me=now.player;
            const auto& me_=before.player;
            if(t.rides||std::hypot(t.at[12]-me.x,t.at[13]-me.y,t.at[14]-me.z)>3)continue;
            auto from=t.at;
            from[12]-=me.x-me_.x;from[13]-=me.y-me_.y;from[14]-=me.z-me_.z;
            double along=1e9,still=1e9;
            for(int b:those){along=std::min(along,apart(from,of(before.things,b).at));still=std::min(still,apart(t.at,of(before.things,b).at));}
            t.rides=along<still;
        }
    }
    joinParts();
    for(auto& t:now.things)report.moving+=t.moving||t.turning||t.rides;
}

/** The device that the game draws with: passes everything on and notes what is drawn. */
class Recorder final:public IDirect3DDevice9 {
    ULONG users=1;                 ///< Number of holders.
    const bool quiet;              ///< Only passes on, see quietDevice().
    /** Whether calls are noted now. */
    bool notes()const{return on&&!quiet;}
public:
    IDirect3DDevice9* real;        ///< The device behind it. Owned.
    /** Takes over a device. `silent` for one that notes nothing. */
    explicit Recorder(IDirect3DDevice9* d,bool silent=false):quiet(silent),real(d){}
    DrawInstead instead=nullptr;   ///< See quietDevice().
    IDirect3DBaseTexture9* picture=nullptr; ///< The first picture. Only for #instead, and only compared.
    /** Virtual, because objects are deleted here only. */
    virtual ~Recorder()=default;
    /** Asks the real device. Only gives this one as itself. */
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** out)override{
        if(id==__uuidof(IUnknown)||id==__uuidof(IDirect3DDevice9)){*out=this;AddRef();return S_OK;}
        return real->QueryInterface(id,out);
    }
    /** Counts one more holder. */
    ULONG STDMETHODCALLTYPE AddRef()override{return ++users;}
    /** Counts one holder less. The last one frees the real device too. */
    ULONG STDMETHODCALLTYPE Release()override;
    /** Lets go of everything that a reset does not allow, then resets the device. */
    HRESULT STDMETHODCALLTYPE Reset(D3DPRESENT_PARAMETERS* p)override{dropDisplay();return real->Reset(p);}
    /** Notes it and passes it on. */
    HRESULT STDMETHODCALLTYPE Clear(DWORD count,const D3DRECT* rects,DWORD flags,D3DCOLOR color,float z,DWORD stencil)override{
        if(notes()&&!count){
            Call c;
            c.what=Call::CLEAR;c.flags=flags;c.color=color;c.z=z;
            place(real,c.look);
            writing.calls.push_back(std::move(c));
        }
        return real->Clear(count,rects,flags,color,z,stencil);
    }
    /** Notes it and passes it on. */
    HRESULT STDMETHODCALLTYPE DrawPrimitive(D3DPRIMITIVETYPE type,UINT start,UINT shapes)override{
        if(notes()&&shapes){Call c;c.what=Call::DRAW;c.type=type;c.start=start;c.shapes=shapes;note(real,std::move(c));}
        return real->DrawPrimitive(type,start,shapes);
    }
    /** Notes it and passes it on. */
    HRESULT STDMETHODCALLTYPE DrawIndexedPrimitive(D3DPRIMITIVETYPE type,INT base,UINT least,UINT corners,UINT start,UINT shapes)override{
        if(notes()&&shapes){
            Call c;
            c.what=Call::INDEXED;c.type=type;c.base=base;c.least=least;c.corners=corners;c.start=start;c.shapes=shapes;
            note(real,std::move(c));
        }
        return real->DrawIndexedPrimitive(type,base,least,corners,start,shapes);
    }
    /** Notes it with its corners and passes it on. */
    HRESULT STDMETHODCALLTYPE DrawPrimitiveUP(D3DPRIMITIVETYPE type,UINT shapes,const void* data,UINT stride)override{
        if(notes()&&shapes&&data){
            Call c;
            c.what=Call::CORNERS;c.type=type;c.shapes=shapes;c.stride=stride;
            const auto* from=static_cast<const char*>(data);
            c.data.assign(from,from+size_t(cornersOf(type,shapes))*stride);
            note(real,std::move(c));
        }
        if(instead&&instead(real,picture,type,shapes,data,stride))return D3D_OK;
        return real->DrawPrimitiveUP(type,shapes,data,stride);
    }
    /** Passed on. Nobody uses it, and it is not noted. */
    HRESULT STDMETHODCALLTYPE DrawIndexedPrimitiveUP(D3DPRIMITIVETYPE type,UINT least,UINT corners,UINT shapes,const void* indices,D3DFORMAT format,
                                                     const void* data,UINT stride)override{
        return real->DrawIndexedPrimitiveUP(type,least,corners,shapes,indices,format,data,stride);
    }
    /** Remembers where matrices are, which always come as four registers, and passes it on. */
    HRESULT STDMETHODCALLTYPE SetVertexShaderConstantF(UINT first,const float* data,UINT count)override{
        if(notes()&&count==4&&std::find(matrixRegisters.begin(),matrixRegisters.end(),first)==matrixRegisters.end())matrixRegisters.push_back(first);
        return real->SetVertexShaderConstantF(first,data,count);
    }
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE TestCooperativeLevel()override{return real->TestCooperativeLevel();}
    /** Passed on. */
    UINT STDMETHODCALLTYPE GetAvailableTextureMem()override{return real->GetAvailableTextureMem();}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE EvictManagedResources()override{return real->EvictManagedResources();}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetDirect3D(IDirect3D9** ppD3D9)override{return real->GetDirect3D(ppD3D9);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetDeviceCaps(D3DCAPS9* pCaps)override{return real->GetDeviceCaps(pCaps);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetDisplayMode(UINT iSwapChain, D3DDISPLAYMODE* pMode)override{return real->GetDisplayMode(iSwapChain,pMode);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetCreationParameters(D3DDEVICE_CREATION_PARAMETERS *pParameters)override{return real->GetCreationParameters(pParameters);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE SetCursorProperties(UINT XHotSpot, UINT YHotSpot, IDirect3DSurface9* pCursorBitmap)override{return real->SetCursorProperties(XHotSpot,YHotSpot,pCursorBitmap);}
    /** Passed on. */
    void STDMETHODCALLTYPE SetCursorPosition(int X, int Y, DWORD Flags)override{real->SetCursorPosition(X,Y,Flags);}
    /** Passed on. */
    BOOL STDMETHODCALLTYPE ShowCursor(BOOL bShow)override{return real->ShowCursor(bShow);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE CreateAdditionalSwapChain(D3DPRESENT_PARAMETERS* pPresentationParameters, IDirect3DSwapChain9** pSwapChain)override{return real->CreateAdditionalSwapChain(pPresentationParameters,pSwapChain);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetSwapChain(UINT iSwapChain, IDirect3DSwapChain9** pSwapChain)override{return real->GetSwapChain(iSwapChain,pSwapChain);}
    /** Passed on. */
    UINT STDMETHODCALLTYPE GetNumberOfSwapChains()override{return real->GetNumberOfSwapChains();}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE Present(const RECT* pSourceRect, const RECT* pDestRect, HWND hDestWindowOverride, const RGNDATA* pDirtyRegion)override{return real->Present(pSourceRect,pDestRect,hDestWindowOverride,pDirtyRegion);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetBackBuffer(UINT iSwapChain, UINT iBackBuffer, D3DBACKBUFFER_TYPE Type, IDirect3DSurface9** ppBackBuffer)override{return real->GetBackBuffer(iSwapChain,iBackBuffer,Type,ppBackBuffer);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetRasterStatus(UINT iSwapChain, D3DRASTER_STATUS* pRasterStatus)override{return real->GetRasterStatus(iSwapChain,pRasterStatus);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE SetDialogBoxMode(BOOL bEnableDialogs)override{return real->SetDialogBoxMode(bEnableDialogs);}
    /** Passed on. */
    void STDMETHODCALLTYPE SetGammaRamp(UINT iSwapChain, DWORD Flags, const D3DGAMMARAMP* pRamp)override{real->SetGammaRamp(iSwapChain,Flags,pRamp);}
    /** Passed on. */
    void STDMETHODCALLTYPE GetGammaRamp(UINT iSwapChain, D3DGAMMARAMP* pRamp)override{real->GetGammaRamp(iSwapChain,pRamp);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE CreateTexture(UINT Width, UINT Height, UINT Levels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, IDirect3DTexture9** ppTexture, HANDLE* pSharedHandle)override{flipMemory(Pool,Usage,true);return real->CreateTexture(Width,Height,Levels,Usage,Format,Pool,ppTexture,pSharedHandle);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE CreateVolumeTexture(UINT Width, UINT Height, UINT Depth, UINT Levels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, IDirect3DVolumeTexture9** ppVolumeTexture, HANDLE* pSharedHandle)override{return real->CreateVolumeTexture(Width,Height,Depth,Levels,Usage,Format,Pool,ppVolumeTexture,pSharedHandle);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE CreateCubeTexture(UINT EdgeLength, UINT Levels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, IDirect3DCubeTexture9** ppCubeTexture, HANDLE* pSharedHandle)override{return real->CreateCubeTexture(EdgeLength,Levels,Usage,Format,Pool,ppCubeTexture,pSharedHandle);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE CreateVertexBuffer(UINT Length, DWORD Usage, DWORD FVF, D3DPOOL Pool, IDirect3DVertexBuffer9** ppVertexBuffer, HANDLE* pSharedHandle)override{flipMemory(Pool,Usage,false);return real->CreateVertexBuffer(Length,Usage,FVF,Pool,ppVertexBuffer,pSharedHandle);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE CreateIndexBuffer(UINT Length, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, IDirect3DIndexBuffer9** ppIndexBuffer, HANDLE* pSharedHandle)override{flipMemory(Pool,Usage,false);return real->CreateIndexBuffer(Length,Usage,Format,Pool,ppIndexBuffer,pSharedHandle);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE CreateRenderTarget(UINT Width, UINT Height, D3DFORMAT Format, D3DMULTISAMPLE_TYPE MultiSample, DWORD MultisampleQuality, BOOL Lockable, IDirect3DSurface9** ppSurface, HANDLE* pSharedHandle)override{return real->CreateRenderTarget(Width,Height,Format,MultiSample,MultisampleQuality,Lockable,ppSurface,pSharedHandle);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE CreateDepthStencilSurface(UINT Width, UINT Height, D3DFORMAT Format, D3DMULTISAMPLE_TYPE MultiSample, DWORD MultisampleQuality, BOOL Discard, IDirect3DSurface9** ppSurface, HANDLE* pSharedHandle)override{return real->CreateDepthStencilSurface(Width,Height,Format,MultiSample,MultisampleQuality,Discard,ppSurface,pSharedHandle);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE UpdateSurface(IDirect3DSurface9* pSourceSurface, const RECT* pSourceRect, IDirect3DSurface9* pDestinationSurface, const POINT* pDestPoint)override{return real->UpdateSurface(pSourceSurface,pSourceRect,pDestinationSurface,pDestPoint);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE UpdateTexture(IDirect3DBaseTexture9* pSourceTexture, IDirect3DBaseTexture9* pDestinationTexture)override{return real->UpdateTexture(pSourceTexture,pDestinationTexture);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetRenderTargetData(IDirect3DSurface9* pRenderTarget, IDirect3DSurface9* pDestSurface)override{return real->GetRenderTargetData(pRenderTarget,pDestSurface);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetFrontBufferData(UINT iSwapChain, IDirect3DSurface9* pDestSurface)override{return real->GetFrontBufferData(iSwapChain,pDestSurface);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE StretchRect(IDirect3DSurface9* pSourceSurface, const RECT* pSourceRect, IDirect3DSurface9* pDestSurface, const RECT* pDestRect, D3DTEXTUREFILTERTYPE Filter)override{return real->StretchRect(pSourceSurface,pSourceRect,pDestSurface,pDestRect,Filter);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE ColorFill(IDirect3DSurface9* pSurface, const RECT* pRect, D3DCOLOR color)override{return real->ColorFill(pSurface,pRect,color);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE CreateOffscreenPlainSurface(UINT Width, UINT Height, D3DFORMAT Format, D3DPOOL Pool, IDirect3DSurface9** ppSurface, HANDLE* pSharedHandle)override{return real->CreateOffscreenPlainSurface(Width,Height,Format,Pool,ppSurface,pSharedHandle);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE SetRenderTarget(DWORD RenderTargetIndex, IDirect3DSurface9* pRenderTarget)override{return real->SetRenderTarget(RenderTargetIndex,pRenderTarget);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetRenderTarget(DWORD RenderTargetIndex, IDirect3DSurface9** ppRenderTarget)override{return real->GetRenderTarget(RenderTargetIndex,ppRenderTarget);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE SetDepthStencilSurface(IDirect3DSurface9* pNewZStencil)override{return real->SetDepthStencilSurface(pNewZStencil);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetDepthStencilSurface(IDirect3DSurface9** ppZStencilSurface)override{return real->GetDepthStencilSurface(ppZStencilSurface);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE BeginScene()override{return real->BeginScene();}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE EndScene()override{return real->EndScene();}
    /** Passed on. A song's matrix tells what it draws next. */
    HRESULT STDMETHODCALLTYPE SetTransform(D3DTRANSFORMSTATETYPE State, const D3DMATRIX* pMatrix)override{
        if(notes()&&State==D3DTS_PROJECTION)if(auto* t=song()){        // CTuneGameManager::DrawBehind(), DrawScenery(), DrawStage()
            if(static_cast<const void*>(pMatrix)==&t->screen&&stage==STAGE_NONE)stage=STAGE_BEHIND;
            else if(static_cast<const void*>(pMatrix)==&t->projection)stage=stage==STAGE_BEHIND?STAGE_SCENERY:STAGE_FRONT;
        }
        return real->SetTransform(State,pMatrix);
    }
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetTransform(D3DTRANSFORMSTATETYPE State, D3DMATRIX* pMatrix)override{return real->GetTransform(State,pMatrix);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE MultiplyTransform(D3DTRANSFORMSTATETYPE a0, const D3DMATRIX* a1)override{return real->MultiplyTransform(a0,a1);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE SetViewport(const D3DVIEWPORT9* pViewport)override{return real->SetViewport(pViewport);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetViewport(D3DVIEWPORT9* pViewport)override{return real->GetViewport(pViewport);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE SetMaterial(const D3DMATERIAL9* pMaterial)override{return real->SetMaterial(pMaterial);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetMaterial(D3DMATERIAL9* pMaterial)override{return real->GetMaterial(pMaterial);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE SetLight(DWORD Index, const D3DLIGHT9* a1)override{return real->SetLight(Index,a1);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetLight(DWORD Index, D3DLIGHT9* a1)override{return real->GetLight(Index,a1);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE LightEnable(DWORD Index, BOOL Enable)override{return real->LightEnable(Index,Enable);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetLightEnable(DWORD Index, BOOL* pEnable)override{return real->GetLightEnable(Index,pEnable);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE SetClipPlane(DWORD Index, const float* pPlane)override{return real->SetClipPlane(Index,pPlane);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetClipPlane(DWORD Index, float* pPlane)override{return real->GetClipPlane(Index,pPlane);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE SetRenderState(D3DRENDERSTATETYPE State, DWORD Value)override{return real->SetRenderState(State,Value);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetRenderState(D3DRENDERSTATETYPE State, DWORD* pValue)override{return real->GetRenderState(State,pValue);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE CreateStateBlock(D3DSTATEBLOCKTYPE Type, IDirect3DStateBlock9** ppSB)override{return real->CreateStateBlock(Type,ppSB);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE BeginStateBlock()override{return real->BeginStateBlock();}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE EndStateBlock(IDirect3DStateBlock9** ppSB)override{return real->EndStateBlock(ppSB);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE SetClipStatus(const D3DCLIPSTATUS9* pClipStatus)override{return real->SetClipStatus(pClipStatus);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetClipStatus(D3DCLIPSTATUS9* pClipStatus)override{return real->GetClipStatus(pClipStatus);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetTexture(DWORD Stage, IDirect3DBaseTexture9** ppTexture)override{return real->GetTexture(Stage,ppTexture);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE SetTexture(DWORD Stage, IDirect3DBaseTexture9* pTexture)override{if(!Stage)picture=pTexture;return real->SetTexture(Stage,pTexture);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetTextureStageState(DWORD Stage, D3DTEXTURESTAGESTATETYPE Type, DWORD* pValue)override{return real->GetTextureStageState(Stage,Type,pValue);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE SetTextureStageState(DWORD Stage, D3DTEXTURESTAGESTATETYPE Type, DWORD Value)override{return real->SetTextureStageState(Stage,Type,Value);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetSamplerState(DWORD Sampler, D3DSAMPLERSTATETYPE Type, DWORD* pValue)override{return real->GetSamplerState(Sampler,Type,pValue);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE SetSamplerState(DWORD Sampler, D3DSAMPLERSTATETYPE Type, DWORD Value)override{return real->SetSamplerState(Sampler,Type,Value);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE ValidateDevice(DWORD* pNumPasses)override{return real->ValidateDevice(pNumPasses);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE SetPaletteEntries(UINT PaletteNumber, const PALETTEENTRY* pEntries)override{return real->SetPaletteEntries(PaletteNumber,pEntries);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetPaletteEntries(UINT PaletteNumber, PALETTEENTRY* pEntries)override{return real->GetPaletteEntries(PaletteNumber,pEntries);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE SetCurrentTexturePalette(UINT PaletteNumber)override{return real->SetCurrentTexturePalette(PaletteNumber);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetCurrentTexturePalette(UINT *PaletteNumber)override{return real->GetCurrentTexturePalette(PaletteNumber);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE SetScissorRect(const RECT* pRect)override{return real->SetScissorRect(pRect);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetScissorRect(RECT* pRect)override{return real->GetScissorRect(pRect);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE SetSoftwareVertexProcessing(BOOL bSoftware)override{return real->SetSoftwareVertexProcessing(bSoftware);}
    /** Passed on. */
    BOOL STDMETHODCALLTYPE GetSoftwareVertexProcessing()override{return real->GetSoftwareVertexProcessing();}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE SetNPatchMode(float nSegments)override{return real->SetNPatchMode(nSegments);}
    /** Passed on. */
    float STDMETHODCALLTYPE GetNPatchMode()override{return real->GetNPatchMode();}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE ProcessVertices(UINT SrcStartIndex, UINT DestIndex, UINT VertexCount, IDirect3DVertexBuffer9* pDestBuffer, IDirect3DVertexDeclaration9* pVertexDecl, DWORD Flags)override{return real->ProcessVertices(SrcStartIndex,DestIndex,VertexCount,pDestBuffer,pVertexDecl,Flags);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE CreateVertexDeclaration(const D3DVERTEXELEMENT9* pVertexElements, IDirect3DVertexDeclaration9** ppDecl)override{return real->CreateVertexDeclaration(pVertexElements,ppDecl);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE SetVertexDeclaration(IDirect3DVertexDeclaration9* pDecl)override{ownLayout=pDecl!=nullptr;return real->SetVertexDeclaration(pDecl);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetVertexDeclaration(IDirect3DVertexDeclaration9** ppDecl)override{return real->GetVertexDeclaration(ppDecl);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE SetFVF(DWORD FVF)override{ownLayout=false;return real->SetFVF(FVF);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetFVF(DWORD* pFVF)override{return real->GetFVF(pFVF);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE CreateVertexShader(const DWORD* pFunction, IDirect3DVertexShader9** ppShader)override{return real->CreateVertexShader(pFunction,ppShader);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE SetVertexShader(IDirect3DVertexShader9* pShader)override{return real->SetVertexShader(pShader);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetVertexShader(IDirect3DVertexShader9** ppShader)override{return real->GetVertexShader(ppShader);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetVertexShaderConstantF(UINT StartRegister, float* pConstantData, UINT Vector4fCount)override{return real->GetVertexShaderConstantF(StartRegister,pConstantData,Vector4fCount);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE SetVertexShaderConstantI(UINT StartRegister, const int* pConstantData, UINT Vector4iCount)override{return real->SetVertexShaderConstantI(StartRegister,pConstantData,Vector4iCount);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetVertexShaderConstantI(UINT StartRegister, int* pConstantData, UINT Vector4iCount)override{return real->GetVertexShaderConstantI(StartRegister,pConstantData,Vector4iCount);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE SetVertexShaderConstantB(UINT StartRegister, const BOOL* pConstantData, UINT BoolCount)override{return real->SetVertexShaderConstantB(StartRegister,pConstantData,BoolCount);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetVertexShaderConstantB(UINT StartRegister, BOOL* pConstantData, UINT BoolCount)override{return real->GetVertexShaderConstantB(StartRegister,pConstantData,BoolCount);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE SetStreamSource(UINT StreamNumber, IDirect3DVertexBuffer9* pStreamData, UINT OffsetInBytes, UINT Stride)override{return real->SetStreamSource(StreamNumber,pStreamData,OffsetInBytes,Stride);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetStreamSource(UINT StreamNumber, IDirect3DVertexBuffer9** ppStreamData, UINT* pOffsetInBytes, UINT* pStride)override{return real->GetStreamSource(StreamNumber,ppStreamData,pOffsetInBytes,pStride);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE SetStreamSourceFreq(UINT StreamNumber, UINT Setting)override{return real->SetStreamSourceFreq(StreamNumber,Setting);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetStreamSourceFreq(UINT StreamNumber, UINT* pSetting)override{return real->GetStreamSourceFreq(StreamNumber,pSetting);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE SetIndices(IDirect3DIndexBuffer9* pIndexData)override{return real->SetIndices(pIndexData);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetIndices(IDirect3DIndexBuffer9** ppIndexData)override{return real->GetIndices(ppIndexData);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE CreatePixelShader(const DWORD* pFunction, IDirect3DPixelShader9** ppShader)override{return real->CreatePixelShader(pFunction,ppShader);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE SetPixelShader(IDirect3DPixelShader9* pShader)override{return real->SetPixelShader(pShader);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetPixelShader(IDirect3DPixelShader9** ppShader)override{return real->GetPixelShader(ppShader);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE SetPixelShaderConstantF(UINT StartRegister, const float* pConstantData, UINT Vector4fCount)override{return real->SetPixelShaderConstantF(StartRegister,pConstantData,Vector4fCount);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetPixelShaderConstantF(UINT StartRegister, float* pConstantData, UINT Vector4fCount)override{return real->GetPixelShaderConstantF(StartRegister,pConstantData,Vector4fCount);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE SetPixelShaderConstantI(UINT StartRegister, const int* pConstantData, UINT Vector4iCount)override{return real->SetPixelShaderConstantI(StartRegister,pConstantData,Vector4iCount);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetPixelShaderConstantI(UINT StartRegister, int* pConstantData, UINT Vector4iCount)override{return real->GetPixelShaderConstantI(StartRegister,pConstantData,Vector4iCount);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE SetPixelShaderConstantB(UINT StartRegister, const BOOL* pConstantData, UINT BoolCount)override{return real->SetPixelShaderConstantB(StartRegister,pConstantData,BoolCount);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE GetPixelShaderConstantB(UINT StartRegister, BOOL* pConstantData, UINT BoolCount)override{return real->GetPixelShaderConstantB(StartRegister,pConstantData,BoolCount);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE DrawRectPatch(UINT Handle, const float* pNumSegs, const D3DRECTPATCH_INFO* pRectPatchInfo)override{return real->DrawRectPatch(Handle,pNumSegs,pRectPatchInfo);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE DrawTriPatch(UINT Handle, const float* pNumSegs, const D3DTRIPATCH_INFO* pTriPatchInfo)override{return real->DrawTriPatch(Handle,pNumSegs,pTriPatchInfo);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE DeletePatch(UINT Handle)override{return real->DeletePatch(Handle);}
    /** Passed on. */
    HRESULT STDMETHODCALLTYPE CreateQuery(D3DQUERYTYPE Type, IDirect3DQuery9** ppQuery)override{return real->CreateQuery(Type,ppQuery);}
};
Recorder* recorder=nullptr;        ///< The one recorder, or NULL.
ULONG STDMETHODCALLTYPE Recorder::Release(){
    const auto left=--users;
    if(!left){
        if(!quiet)dropDisplay();
        real->Release();
        if(!quiet)recorder=nullptr;
        delete this;
    }
    return left;
}

/** Sets a state for play(), if it is not set already. */
class Player {
    IDirect3DDevice9* d;           ///< The device.
    Look has;                      ///< What is set.
    bool first=true;               ///< Nothing is set yet.
public:
    /** Begins to play on a device. */
    explicit Player(IDirect3DDevice9* device):d(device){}
    /**
     * Sets everything that a call depends on, apart from the target and its parts.
     * @param l       The state.
     * @param larger  It is drawn larger than the game does.
     * @param art     It is art of the menus, which the game draws pixel by pixel. Larger, it has to be smoothed. The
     *                song's little figures are blocky on purpose and stay so.
     */
    void set(const Look& l,bool larger,bool art){
        for(size_t i=0;i<std::size(kStates);++i){
            const DWORD v=larger&&kStates[i]==D3DRS_ANTIALIASEDLINEENABLE?FALSE:l.states[i];
            if(first||has.states[i]!=v)d->SetRenderState(kStates[i],has.states[i]=v);
        }
        for(DWORD s=0;s<2;++s){
            for(size_t i=0;i<std::size(kSampling);++i){
                const DWORD v=larger&&art&&i<2&&l.sampling[s][i]==D3DTEXF_POINT?DWORD(D3DTEXF_LINEAR):l.sampling[s][i];
                if(first||has.sampling[s][i]!=v)d->SetSamplerState(s,kSampling[i],has.sampling[s][i]=v);
            }
            for(size_t i=0;i<std::size(kStages);++i)
                if(first||has.stages[s][i]!=l.stages[s][i])d->SetTextureStageState(s,kStages[i],has.stages[s][i]=l.stages[s][i]);
            if(first||has.textures[s]!=l.textures[s]){d->SetTexture(s,l.textures[s].Get());has.textures[s]=l.textures[s];}
        }
        if(first||has.vertexShader!=l.vertexShader){d->SetVertexShader(l.vertexShader.Get());has.vertexShader=l.vertexShader;}
        if(first||has.pixelShader!=l.pixelShader){d->SetPixelShader(l.pixelShader.Get());has.pixelShader=l.pixelShader;}
        if(first||has.format!=l.format||(!l.format&&has.layout!=l.layout)){
            if(l.format)d->SetFVF(l.format);else d->SetVertexDeclaration(l.layout.Get());
            has.format=l.format;has.layout=l.layout;
        }
        first=false;
    }
};
/** The picture that is being drawn: what the song has moved on to. */
struct Later {
    std::array<double,3> way{};    ///< How far the player gets on the track.
    bool known=false;              ///< #view and #projection are the song's.
    Matrix4 before,                ///< The song's camera in the last frame.
        view,                      ///< The same later.
        projection;                ///< To the screen, later.
    bool sameScreen=false;         ///< The song's projection was the one that was drawn with. Some items mirror it.
} soon;
/** The numbers of one of the game's matrices. */
Matrix4 precise(const Matrix& m){return precise(&m.m[0][0]);}
/** How far two matrices are apart. */
double distance(const Matrix4& a,const Matrix4& b){
    double d=0;
    for(int i=0;i<16;++i)d+=(a[i]-b[i])*(a[i]-b[i]);
    return std::sqrt(d);
}
/**
 * Asks the song where camera and player will be. Both only depend on its time, so nobody has to guess.
 * @param part  Part of a frame.
 * @return False right before the camera jumps. Then the last frame has to stay until the next one is there.
 */
bool askSong(double part){
    soon={};
    auto* t=song();
    const float step=now.time-before.time;
    if(part==0||!now.song||!before.song||!t||t->time!=now.time||step<=0||step>50)return true;
    const int from=int(now.time);
    const double when=from+step*part;
    const int ms=int(when);
    const double rest=when-ms;                                         // the game itself counts whole milliseconds
    const auto a=t->stage->PositionAt(ms),b=t->stage->PositionAt(ms+1);
    soon.way={a.x+(b.x-a.x)*rest-now.player.x,a.y+(b.y-a.y)*rest-now.player.y,a.z+(b.z-a.z)*rest-now.player.z};
    /** Camera and projection at a time. */
    const auto at=[&](int time,Matrix4& view,Matrix4& projection){
        const auto v=t->stage->ViewAt(time,true);
        Matrix m;
        m.View(v);
        view=precise(m);
        projection=precise(Projection(v,t->zoom));
    };
    Matrix4 view2,projection2,projection1;
    at(from,soon.before,projection1);
    at(ms,soon.view,soon.projection);
    at(ms+1,view2,projection2);
    double usual=0;
    for(auto& c:now.cameras)if(distance(precise(&c.view._11),soon.before)<1e-3){
        soon.known=true;
        soon.sameScreen=distance(precise(&c.projection._11),projection1)<1e-3;
        if(c.known){double w=0;for(const double d:c.by)w+=d*d;usual=std::sqrt(w);}
    }
    if(distance(view2,soon.before)>.5+4*usual*part)return false;
    for(int i=0;i<16;++i){
        soon.view[i]+=(view2[i]-soon.view[i])*rest;
        soon.projection[i]+=(projection2[i]-soon.projection[i])*rest;
    }
    return true;
}
/** A camera a part of a frame later. */
Matrix4 later(const Camera& c,double part){
    auto m=precise(&c.view._11);
    if(soon.known&&distance(m,soon.before)<1e-3)return soon.view;
    if(c.moving)for(int i=0;i<16;++i)m[i]+=c.by[i]*part;
    return m;
}
/** Its projection. */
Matrix4 projectionLater(const Camera& c){
    return soon.known&&soon.sameScreen&&distance(precise(&c.view._11),soon.before)<1e-3?soon.projection:precise(&c.projection._11);
}
/** A thing's place in the world a part of a frame later. */
Matrix4 later(const Thing& t,double part,const Camera& c){
    auto m=t.at;
    for(int i=0;i<16;++i)if(i<12?t.turning&&!t.faces:t.moving&&!t.rides)m[i]+=t.by[i]*part;
    if(t.rides)for(size_t i=0;i<3;++i)m[12+i]+=soon.way[i];
    if(t.faces){                                                       // turned as the camera turns: there and back again
        const auto from=precise(&c.view._11),to=later(c,part);
        for(int y=0;y<3;++y){
            double seen[3]{};
            for(int x=0;x<3;++x)for(int i=0;i<3;++i)seen[x]+=t.at[y*4+i]*from[i*4+x];
            for(int x=0;x<3;++x){m[y*4+x]=0;for(int i=0;i<3;++i)m[y*4+x]+=seen[i]*to[x*4+i];}
        }
    }
    return m;
}
/** Writes the matrix from a thing to the screen for a later moment, unless nothing moves. */
void moveOn(float* to,const Placed& p,const Camera& c,double part){
    const auto& t=now.things[size_t(p.thing)];
    if(part==0||(!soon.known&&!c.moving&&!t.moving&&!t.turning&&!t.rides))return;
    const auto m=product(product(later(t,part,c),later(c,part)),projectionLater(c));
    for(int y=0;y<4;++y)for(int x=0;x<4;++x)to[y*4+x]=float(p.turned?m[x*4+y]:m[y*4+x]);
}
}

IDirect3DDevice9* recordOn(IDirect3DDevice9* real){return recorder=new Recorder(real);}
IDirect3DDevice9* realDevice(){return recorder?recorder->real:nullptr;}
ComPtr<IDirect3DDevice9> quietDevice(DrawInstead instead){
    ComPtr<IDirect3DDevice9> d;
    if(auto* real=realDevice()){
        real->AddRef();
        auto* quiet=new Recorder(real,true);
        quiet->instead=instead;
        d.Attach(quiet);
    }
    return d;
}
void record(bool yes){
    if(on==yes)return;
    on=yes;
    dropTape();
}
void endTape(){
    if(!on)return;
    if(!song())kept.clear();
    else if(now.scene&&stage==STAGE_NONE)kept=now;                     // the game is held from here on
    std::swap(before,now);
    std::swap(now,writing);
    if(const int every=setting("tape.tell",0))if(static int count=0;++count%every==0)tell(now);
    writing.clear();
    matrixRegisters.clear();
    if(auto* t=song()){now.song=true;now.player=t->Here();now.time=t->time;}
    now.scene=std::exchange(stage,STAGE_NONE)==STAGE_FRONT;
    if(now.scene){tagSparks(now);kept.clear();}
    LARGE_INTEGER from,to,rate;
    QueryPerformanceFrequency(&rate);
    QueryPerformanceCounter(&from);
    follow();
    QueryPerformanceCounter(&to);
    const double ms=double(to.QuadPart-from.QuadPart)*1000/double(rate.QuadPart);
    static double sum=0;
    static int many=0;
    if(!now.things.empty()){sum+=ms;++many;}
    report.usual=many?sum/many:0;
    report.longest=longest=std::max(longest,ms);
}
void forgetTape(){
    writing.clear();
    matrixRegisters.clear();
    stage=STAGE_NONE;
}
void dropTape(){
    writing.clear();now.clear();before.clear();kept.clear();
    stage=STAGE_NONE;
    matrixRegisters.clear();
    screen.Reset();
    copyRoom.Reset();
}
bool hasTape(){return on&&!now.calls.empty();}
TapeReport tapeReport(){return report;}

bool play(IDirect3DSurface9* to,IDirect3DSurface9* depth,int scale,float part){
    auto* d=realDevice();
    if(!d)return false;
    bool good=true;
    const auto check=[&](HRESULT h){good=good&&SUCCEEDED(h);};
    Player player(d);
    IDirect3DSurface9* at=nullptr;     // the target now
    DWORD mark=0;                      // for lines, see below
    std::vector<char> data;
    if(!askSong(part)){part=0;soon={};}
    for(auto& c:now.calls){
        const auto& l=c.look;
        const bool own=l.target!=nullptr;                              // the game draws into a picture of its own
        auto* wanted=own?l.target.Get():to;
        if(wanted!=at){
            d->SetTexture(0,nullptr);d->SetTexture(1,nullptr);         // it may be the next target
            player=Player(d);
            check(d->SetRenderTarget(0,wanted));
            check(d->SetDepthStencilSurface(own||!l.deep?nullptr:depth));
            at=wanted;
        }
        const DWORD k=own?1:DWORD(scale);
        D3DVIEWPORT9 view{l.viewport.X*k,l.viewport.Y*k,l.viewport.Width*k,l.viewport.Height*k,l.viewport.MinZ,l.viewport.MaxZ};
        check(d->SetViewport(&view));
        if(c.what==Call::CLEAR){
            d->SetRenderState(D3DRS_SCISSORTESTENABLE,FALSE);
            player=Player(d);
            if(!own&&k>1&&!l.viewport.X&&!l.viewport.Y){               // the edge too
                view.Width+=k;view.Height+=k;
                check(d->SetViewport(&view));
            }
            check(d->Clear(0,nullptr,own||!l.deep?c.flags&D3DCLEAR_TARGET:c.flags|D3DCLEAR_STENCIL,c.color,c.z,0));
            if(!own&&l.deep)mark=0;
            continue;
        }
        const RECT cut{l.scissor.left*LONG(k),l.scissor.top*LONG(k),l.scissor.right*LONG(k),l.scissor.bottom*LONG(k)};
        d->SetScissorRect(&cut);
        player.set(l,scale>1,c.what==Call::CORNERS&&c.stride==kMovieCorner&&!l.format);
        if(l.vertexShader){
            float constants[kConstants][4];
            memcpy(constants,l.constants,sizeof constants);
            for(auto& p:c.matrices)moveOn(constants[p.where],p,now.cameras[size_t(c.camera)],part);
            check(d->SetVertexShaderConstantF(0,constants[0],kConstants));
        }
        D3DMATRIX space[3]={l.world,l.view,l.projection};
        if(c.thing>=0&&part!=0){
            const auto& camera=now.cameras[size_t(c.camera)];
            const auto world=later(now.things[size_t(c.thing)],part,camera),view_=later(camera,part),screen_=projectionLater(camera);
            for(int i=0;i<16;++i){(&space[0]._11)[i]=float(world[i]);(&space[1]._11)[i]=float(view_[i]);(&space[2]._11)[i]=float(screen_[i]);}
        }
        d->SetTransform(D3DTS_WORLD,&space[0]);d->SetTransform(D3DTS_VIEW,&space[1]);d->SetTransform(D3DTS_PROJECTION,&space[2]);
        const bool flat=(l.format&D3DFVF_POSITION_MASK)==D3DFVF_XYZRHW; // corners in pixels of the screen
        if(c.what==Call::CORNERS){
            data=c.data;
            if(part!=0)for(const UINT i:c.riders){
                float place[3];
                memcpy(place,&data[i*c.stride],12);
                for(size_t a=0;a<3;++a)place[a]+=float(soon.way[a]);
                memcpy(&data[i*c.stride],place,12);
            }
            if(flat&&k>1)for(size_t i=0;i*c.stride<data.size();++i){
                float place[2];
                memcpy(place,&data[i*c.stride],8);
                place[0]*=float(k);place[1]*=float(k);
                memcpy(&data[i*c.stride],place,8);
            }
        }else{
            check(d->SetStreamSource(0,l.streams[0].Get(),l.offsets[0],l.strides[0]));
            check(d->SetIndices(l.indices.Get()));
            if(!c.copies.empty()){
                data=c.copies;
                for(auto& p:c.copied)moveOn(reinterpret_cast<float*>(&data[p.where*sizeof(ModelInstance)]),p,now.cameras[size_t(c.camera)],part);
                if(!copyRoom&&FAILED(d->CreateVertexBuffer(kCopyRoom,D3DUSAGE_DYNAMIC|D3DUSAGE_WRITEONLY,0,D3DPOOL_DEFAULT,&copyRoom,nullptr)))return false;
                if(data.size()>kCopyRoom)continue;
                void* room=nullptr;
                const bool fresh=copyAt+data.size()>kCopyRoom;
                if(fresh)copyAt=0;
                if(FAILED(copyRoom->Lock(copyAt,UINT(data.size()),&room,fresh?D3DLOCK_DISCARD:D3DLOCK_NOOVERWRITE)))return false;
                memcpy(room,data.data(),data.size());
                copyRoom->Unlock();
                check(d->SetStreamSource(1,copyRoom.Get(),copyAt,l.strides[1]));
                copyAt+=UINT(data.size());
            }else check(d->SetStreamSource(1,l.streams[1].Get(),l.offsets[1],l.strides[1]));
            d->SetStreamSourceFreq(0,l.often[0]);d->SetStreamSourceFreq(1,l.often[1]);
        }
        const auto draw=[&]{
            if(c.what==Call::CORNERS)check(d->DrawPrimitiveUP(c.type,c.shapes,data.data(),c.stride));
            else if(c.what==Call::DRAW)check(d->DrawPrimitive(c.type,c.start,c.shapes));
            else check(d->DrawIndexedPrimitive(c.type,c.base,c.least,c.corners,c.start,c.shapes));
        };
        // A line is always one pixel thick. To be as thick as before it is drawn at each of the smaller pixels. The
        // stencil lets every pixel of a call count once, or see-through lines would become more solid.
        if(k>1&&(c.type==D3DPT_LINELIST||c.type==D3DPT_LINESTRIP)){
            const bool marks=l.deep;
            if(marks){
                if(++mark>255){d->Clear(0,nullptr,D3DCLEAR_STENCIL,0,1,0);mark=1;}
                d->SetRenderState(D3DRS_STENCILENABLE,TRUE);
                d->SetRenderState(D3DRS_STENCILFUNC,D3DCMP_NOTEQUAL);
                d->SetRenderState(D3DRS_STENCILREF,mark);
                d->SetRenderState(D3DRS_STENCILMASK,~0u);
                d->SetRenderState(D3DRS_STENCILWRITEMASK,~0u);
                d->SetRenderState(D3DRS_STENCILPASS,D3DSTENCILOP_REPLACE);
                d->SetRenderState(D3DRS_STENCILFAIL,D3DSTENCILOP_KEEP);
                d->SetRenderState(D3DRS_STENCILZFAIL,D3DSTENCILOP_KEEP);
            }
            for(DWORD y=0;y<k;++y)for(DWORD x=0;x<k;++x){
                if(!flat){
                    D3DVIEWPORT9 shifted=view;
                    shifted.X+=x;shifted.Y+=y;
                    d->SetViewport(&shifted);
                }else if(x||y)for(size_t i=0;i*c.stride<data.size();++i){
                    float place[2];
                    memcpy(place,&data[i*c.stride],8);
                    place[0]+=x?1.f:-float(k-1);
                    if(!x)place[1]+=1;
                    memcpy(&data[i*c.stride],place,8);
                }
                draw();
            }
            if(marks)d->SetRenderState(D3DRS_STENCILENABLE,FALSE);
        }else draw();
        if(c.what!=Call::CORNERS){d->SetStreamSourceFreq(0,1);d->SetStreamSourceFreq(1,1);}
    }
    d->SetTexture(0,nullptr);d->SetTexture(1,nullptr);
    d->SetStreamSource(1,nullptr,0,0);
    return good;
}

/** Scales and shifts what a matrix gives on the screen, for a wider view. */
static void widen(float* m,bool turned,const Lens& to,double shiftX,double shiftY){
    const double moveX=to.moveX+shiftX*2*to.scaleX,moveY=to.moveY-shiftY*2*to.scaleY;
    for(int i=0;i<4;++i){
        float &x=turned?m[i]:m[i*4],&y=turned?m[4+i]:m[i*4+1];
        const float w=turned?m[12+i]:m[i*4+3];
        x=float(x*to.scaleX+w*moveX);
        y=float(y*to.scaleY+w*moveY);
    }
}
/** The frame of a song that can be drawn wider now: the last one, or the one at which it is held. */
static const Frame* sceneFrame(){return now.scene?&now:kept.scene?&kept:nullptr;}
bool hasScene(){return on&&sceneFrame();}
bool sceneHeld(){return !now.scene&&kept.scene;}
bool sceneCamera(float part,D3DMATRIX& view,D3DMATRIX& projection,float& time){
    const auto* f=sceneFrame();
    auto* t=song();
    if(!f||!t)return false;
    if(!askSong(part)||f!=&now){part=0;soon={};}
    memcpy(&view,&t->camera,64);memcpy(&projection,&t->projection,64);
    time=f->time;
    if(part!=0&&soon.known){
        const float step=now.time-before.time;
        time+=step*part;
        for(int i=0;i<16;++i)(&view._11)[i]=float(soon.view[i]);
        if(soon.sameScreen)for(int i=0;i<16;++i)(&projection._11)[i]=float(soon.projection[i]);
    }
    return true;
}
bool sceneFog(DWORD (&fog)[4]){
    const auto* f=sceneFrame();
    if(f)for(auto& c:f->calls)if(c.part==PART_FRONT&&c.what!=Call::CLEAR){
        for(size_t i=0;i<std::size(kStates);++i){
            if(kStates[i]==D3DRS_FOGCOLOR)fog[0]=c.look.states[i];
            if(kStates[i]==D3DRS_FOGDENSITY)fog[1]=c.look.states[i];
            if(kStates[i]==D3DRS_FOGTABLEMODE)fog[2]=c.look.states[i];
        }
        return true;
    }
    return false;
}
/** The color of a corner in the menus' movies, as their shader mixes it. */
static D3DCOLOR movieColor(const char* corner,bool multiplied){
    unsigned tint,mul,add;
    memcpy(&tint,corner+16,4);memcpy(&mul,corner+20,4);memcpy(&add,corner+24,4);
    int out[4];
    for(int i=0;i<4;++i){const int s=i*8;out[i]=std::min(255,int((tint>>s&255)*(mul>>s&255)/255+(add>>s&255)));}
    if(multiplied)for(int i=0;i<3;++i)out[i]=out[i]*out[3]/255;
    return D3DCOLOR_ARGB(out[3],out[2],out[1],out[0]);
}
std::vector<Cover> sceneCovers(){
    std::vector<Cover> out;
    const auto* f=sceneFrame();
    if(!f||!on)return out;
    for(auto& c:f->calls){
        const auto& l=c.look;
        if(l.target)continue;
        if(c.what==Call::CLEAR){
            if(!(c.flags&D3DCLEAR_TARGET))continue;
            Cover k;
            k.part=c.part;k.blend=false;
            std::fill(std::begin(k.colors),std::end(k.colors),c.color|0xff000000);
            out.push_back(k);
            continue;
        }
        const bool strip=c.type==D3DPT_TRIANGLESTRIP&&c.shapes==2,list=c.type==D3DPT_TRIANGLELIST&&c.shapes==2;
        if(c.what!=Call::CORNERS||(!strip&&!list)||l.states[0]!=0)continue; // no depth test
        const bool movie=c.stride==kMovieCorner&&!l.format,rhw=(l.format&D3DFVF_POSITION_MASK)==D3DFVF_XYZRHW;
        if(!movie&&!(l.format&D3DFVF_DIFFUSE))continue;
        if(l.textures[0]&&(!l.vertexShader||movie)){                    // the movies' white pixel is none
            ComPtr<IDirect3DTexture9> t;
            D3DSURFACE_DESC d{};
            if(!movie||FAILED(l.textures[0].As(&t))||FAILED(t->GetLevelDesc(0,&d))||d.Width!=1||d.Height!=1)continue;
        }else if(l.vertexShader&&!movie)continue;
        Cover k;
        k.part=c.part;
        k.blend=l.states[12]!=0;k.source=l.states[5];k.destination=l.states[6];
        const auto place=product(product(precise(&l.world._11),precise(&l.view._11)),precise(&l.projection._11));
        double at[6][2];
        D3DCOLOR color[6];
        const size_t many=c.data.size()/c.stride;
        for(size_t i=0;i<many;++i){
            const char* v=&c.data[i*c.stride];
            float p[3];
            memcpy(p,v,12);
            if(movie||rhw){at[i][0]=p[0]/360-1;at[i][1]=1-p[1]/640;}
            else{
                const double w=p[0]*place[3]+p[1]*place[7]+p[2]*place[11]+place[15];
                for(size_t a=0;a<2;++a)at[i][a]=(p[0]*place[a]+p[1]*place[4+a]+p[2]*place[8+a]+place[12+a])/w;
            }
            if(movie)color[i]=movieColor(v,l.states[5]==D3DBLEND_ONE);
            else memcpy(&color[i],v+(rhw?16:12),4);
        }
        double low[2]={1e9,1e9},high[2]={-1e9,-1e9};
        for(size_t i=0;i<many;++i)for(int a=0;a<2;++a){low[a]=std::min(low[a],at[i][a]);high[a]=std::max(high[a],at[i][a]);}
        k.left=float(low[0]);k.right=float(high[0]);k.top=float(high[1]);k.bottom=float(low[1]);
        bool square=high[0]>low[0]&&high[1]>low[1];
        for(size_t i=0;i<many;++i){
            const bool x=at[i][0]>(low[0]+high[0])/2,y=at[i][1]<(low[1]+high[1])/2;
            square=square&&std::abs(at[i][0]-(x?high[0]:low[0]))<1e-4&&std::abs(at[i][1]-(y?low[1]:high[1]))<1e-4;
            k.colors[y*2+x]=color[i];
        }
        // Only what reaches the edges of the screen goes on beyond them. The song's background may consist of four parts.
        if(square&&(c.part==PART_BACK||(k.left<-.995f&&k.right>.995f&&k.top>.995f&&k.bottom<-.995f)))out.push_back(k);
    }
    return out;
}
int scenePattern(){
    auto* t=song();
    const auto* f=sceneFrame();
    if(!t||!f)return 0;
    const int i=t->stage->EventIndex(int(f->time));
    return i<0?0:t->stage->eventKeys[i].kind;
}
bool playWide(unsigned parts,const Lens& to,float part,double shiftX,double shiftY,const std::function<bool(std::vector<char>&,UINT,const float*)>& change){
    auto* d=realDevice();
    const auto* f=sceneFrame();
    if(!d||!f)return false;
    bool good=true;
    const auto check=[&](HRESULT h){good=good&&SUCCEEDED(h);};
    if(!askSong(part)||f!=&now){part=0;soon={};}
    Player player(d);
    std::vector<char> data;
    for(auto& c:f->calls){
        const auto& l=c.look;
        if(!(parts>>c.part&1)||c.what==Call::CLEAR||l.target)continue;
        const Camera* camera=c.camera>=0?&f->cameras[size_t(c.camera)]:nullptr;
        // Where it is on the game's screen, 0 to 1, for what has one place.
        float seen[2]={.5f,.5f};
        if(camera&&c.thing>=0){
            const auto m=product(product(f==&now?later(f->things[size_t(c.thing)],part,*camera):f->things[size_t(c.thing)].at,later(*camera,part)),projectionLater(*camera));
            if(m[15]<=0)continue;
            seen[0]=float(m[12]/m[15]*.5+.5);seen[1]=float(.5-m[13]/m[15]*.5);
        }
        data=c.data;
        if(change&&!change(data,c.stride,seen))continue;
        player.set(l,true,false);
        d->SetRenderState(D3DRS_SCISSORTESTENABLE,FALSE);
        if(l.vertexShader){
            float constants[kConstants][4];
            memcpy(constants,l.constants,sizeof constants);
            for(auto& p:c.matrices){
                if(f==&now)moveOn(constants[p.where],p,*camera,part);
                widen(constants[p.where],p.turned,to,shiftX,shiftY);
            }
            for(const UINT r:c.flatMatrices)if(r+4<=kConstants)widen(constants[r],true,to,shiftX,shiftY);
            check(d->SetVertexShaderConstantF(0,constants[0],kConstants));
        }
        D3DMATRIX space[3]={l.world,l.view,l.projection};
        if(c.thing>=0&&part!=0&&camera){
            const auto world=later(f->things[size_t(c.thing)],part,*camera),view_=later(*camera,part),screen_=projectionLater(*camera);
            for(int i=0;i<16;++i){(&space[0]._11)[i]=float(world[i]);(&space[1]._11)[i]=float(view_[i]);(&space[2]._11)[i]=float(screen_[i]);}
        }
        widen(&space[2]._11,false,to,shiftX,shiftY);
        d->SetTransform(D3DTS_WORLD,&space[0]);d->SetTransform(D3DTS_VIEW,&space[1]);d->SetTransform(D3DTS_PROJECTION,&space[2]);
        if(c.what==Call::CORNERS)check(d->DrawPrimitiveUP(c.type,c.shapes,data.data(),c.stride));
        else if(c.what==Call::DRAW&&c.copies.empty()){
            check(d->SetStreamSource(0,l.streams[0].Get(),l.offsets[0],l.strides[0]));
            check(d->DrawPrimitive(c.type,c.start,c.shapes));
        }
    }
    d->SetTexture(0,nullptr);d->SetTexture(1,nullptr);
    d->SetVertexShader(nullptr);d->SetPixelShader(nullptr);
    return good;
}
int tapeLength(){return int(writing.calls.size());}
int tapeCalls(){return on?int(now.calls.size()):0;}
FlatCall tapeCall(int index){
    const auto& c=now.calls[size_t(index)];
    const auto& l=c.look;
    FlatCall f;
    f.shapes=int(c.shapes);
    if(c.what==Call::CLEAR){f.clears=!l.target&&(c.flags&D3DCLEAR_TARGET);f.color=c.color;return f;}
    ComPtr<IDirect3DTexture9> t;
    D3DSURFACE_DESC d{};
    f.picture=l.textures[0].Get();
    if(l.textures[0]&&SUCCEEDED(l.textures[0].As(&t))&&SUCCEEDED(t->GetLevelDesc(0,&d))){f.width=d.Width;f.height=d.Height;}
    f.flat=c.what==Call::CORNERS&&(l.format&D3DFVF_POSITION_MASK)==D3DFVF_XYZRHW;
    if(!f.flat){
        if(l.vertexShader&&!c.flatMatrices.empty()&&c.flatMatrices[0]+4<=kConstants){ // rows of the matrix, the last number is the shift
            const auto* m=&l.constants[c.flatMatrices[0]];
            const float w=m[3][3]!=0?m[3][3]:1;
            f.left=f.right=(m[0][3]/w+1)*360;f.top=f.bottom=(1-m[1][3]/w)*640;
        }else if(!l.vertexShader&&c.what==Call::CORNERS&&(l.format&D3DFVF_POSITION_MASK)==D3DFVF_XYZ){
            const auto m=product(product(precise(&l.world._11),precise(&l.view._11)),precise(&l.projection._11));
            f.left=f.top=1e9f;f.right=f.bottom=-1e9f;
            for(size_t at=0;at+c.stride<=c.data.size();at+=c.stride){
                float p[3];
                memcpy(p,&c.data[at],12);
                const double w=p[0]*m[3]+p[1]*m[7]+p[2]*m[11]+m[15];
                const float x=float((p[0]*m[0]+p[1]*m[4]+p[2]*m[8]+m[12])/w+1)*360,y=float(1-(p[0]*m[1]+p[1]*m[5]+p[2]*m[9]+m[13])/w)*640;
                f.left=std::min(f.left,x);f.right=std::max(f.right,x);f.top=std::min(f.top,y);f.bottom=std::max(f.bottom,y);
            }
        }
        return f;
    }
    const size_t places=16+(l.format&D3DFVF_DIFFUSE?4:0);
    f.left=f.top=f.u=f.v=1e9f;f.right=f.bottom=-1e9f;
    for(size_t at=0;at+c.stride<=c.data.size();at+=c.stride){
        float p[2],uv[2]{};
        memcpy(p,&c.data[at],8);
        if(l.format&D3DFVF_TEXCOUNT_MASK&&places+8<=c.stride)memcpy(uv,&c.data[at+places],8);
        f.left=std::min(f.left,p[0]);f.right=std::max(f.right,p[0]);f.top=std::min(f.top,p[1]);f.bottom=std::max(f.bottom,p[1]);
        f.u=std::min(f.u,uv[0]);f.v=std::min(f.v,uv[1]);
        const size_t n=at/c.stride/6;
        if(c.type!=D3DPT_TRIANGLELIST&&(c.type!=D3DPT_TRIANGLESTRIP||c.shapes!=2))continue;
        if(f.quads.size()<=n)f.quads.emplace_back();
        auto& q=f.quads[n];
        D3DCOLOR color=0xffffffff;
        if(l.format&D3DFVF_DIFFUSE)memcpy(&color,&c.data[at+16],4);
        q.left=std::min(q.left,p[0]);q.right=std::max(q.right,p[0]);q.top=std::min(q.top,p[1]);q.bottom=std::max(q.bottom,p[1]);
        q.u=std::min(q.u,uv[0]);q.v=std::min(q.v,uv[1]);q.alpha=std::max(q.alpha,float(color>>24)/255);
    }
    return f;
}
/** Places in a corner of a call that playBetter() can change. */
struct Corners {
    std::vector<char>& data;       ///< The corners, already at their new place.
    UINT stride;                   ///< Bytes of one.
    size_t picture;                ///< Where its place in the picture is.
    float width,                   ///< Width of the picture in pixels.
        height;                    ///< Its height.
    /** A number of a corner. */
    float get(size_t corner,size_t at)const{float v;memcpy(&v,&data[corner*stride+at],4);return v;}
    /** What six or four corners from `first` on have in the picture and on the screen. */
    void bounds(size_t first,size_t many,float (&part)[4],float (&seen)[4])const{
        part[0]=part[1]=seen[0]=seen[1]=1e9f;part[2]=part[3]=seen[2]=seen[3]=-1e9f;
        for(size_t i=first;i<first+many;++i){
            const float p[4]={get(i,picture)*width,get(i,picture+4)*height,get(i,0),get(i,4)};
            for(int a=0;a<2;++a){part[a]=std::min(part[a],p[a]);part[a+2]=std::max(part[a+2],p[a]);seen[a]=std::min(seen[a],p[a+2]);seen[a+2]=std::max(seen[a+2],p[a+2]);}
        }
    }
};
/** Whether a call draws the eyes and the mouth of a navigator: two pieces of 180 x 180 pixels at one place, from a sheet of them. */
static bool eyesAndMouth(int index){
    if(size_t(index)>=now.calls.size())return false;
    const auto f=tapeCall(index);
    if(!f.flat||f.width!=1024||f.quads.size()!=2)return false;
    const auto &a=f.quads[0],&b=f.quads[1];
    return std::abs(a.right-a.left-180)<1&&std::abs(a.bottom-a.top-180)<1&&a.left==b.left&&a.top==b.top&&a.right==b.right;
}
static int figureAt=-1;            ///< Call whose navigator was drawn from better pictures just now, with the right face.
/**
 * Draws a call with the better pictures of `hd.hpp`. The states are set already.
 * @param index  Its number.
 * @param c      The call.
 * @param data   Its corners at their new place.
 * @param grows  Pixels of the window for one of the game, for calls whose corners are not in pixels.
 * @param larger It is drawn in another size than by the game, see Player::set().
 * @param only   See playAt().
 * @return False when nothing was drawn, because there is none.
 */
static bool playBetter(int index,const Call& c,std::vector<char>& data,float grows,bool larger,std::pair<int,int> only){
    const auto& l=c.look;
    const bool list=c.type==D3DPT_TRIANGLELIST&&c.shapes%2==0,strip=c.type==D3DPT_TRIANGLESTRIP&&c.shapes==2;
    if((!list&&!strip)||l.vertexShader||!l.textures[0]||(l.format&D3DFVF_TEXCOUNT_MASK)!=D3DFVF_TEX1)return false;
    if(std::exchange(figureAt,-1)==index-1&&eyesAndMouth(index))return true; // it came with the figure
    const auto& source=hdSourceOf(l.textures[0].Get());
    if(source.empty())return false;
    const bool flat=(l.format&D3DFVF_POSITION_MASK)==D3DFVF_XYZRHW;
    ComPtr<IDirect3DTexture9> t;
    D3DSURFACE_DESC size{};
    if(FAILED(l.textures[0].As(&t))||FAILED(t->GetLevelDesc(0,&size)))return false;
    const Corners v{data,c.stride,(flat?16u:12u)+(l.format&D3DFVF_DIFFUSE?4:0)+(l.format&D3DFVF_SPECULAR?4:0),float(size.Width),float(size.Height)};
    if(v.picture+8>c.stride)return false;
    auto* d=realDevice();
    const size_t each=strip?4:6,first=only.second>only.first&&list?size_t(only.first)/2:0,
        last=only.second>only.first&&list?size_t(only.second)/2:strip?1:c.shapes/2;
    // The game draws most of its pictures pixel by pixel, without smoothing, and aims at the edge between two pixels. The one
    // that it hits is seen there as a whole. A smooth picture has to aim at the middle of that pixel, or it would be off by half
    // of one, and blurred.
    const Corners old{const_cast<std::vector<char>&>(c.data),c.stride,v.picture,v.width,v.height};
    const auto aim=[&](size_t n,float (&by)[2]){
        by[0]=by[1]=0;
        if(l.sampling[0][0]!=D3DTEXF_POINT)return;
        float part[4],seen[4];
        old.bounds(n*each,each,part,seen);
        if(!flat){const auto f=tapeCall(index);seen[0]=f.left;seen[1]=f.top;seen[2]=f.right;seen[3]=f.bottom;}
        for(int a=0;a<2;++a){
            if(std::abs((seen[a+2]-seen[a])/std::max(.01f,part[a+2]-part[a])-1)>.004f)continue;
            // Graphics cards round a place to 1/256 of a pixel. For the avatars that decides, because the game puts them right
            // between two.
            const float from=part[a]-std::round(seen[a]*256)/256;
            by[a]=std::floor(from+.0005f)+.5f-from;
        }
    };
    const auto scaleOf=[&](const float (&part)[4],const float (&seen)[4]){return std::max(.01f,(seen[2]-seen[0])/std::max(.01f,part[2]-part[0])*(flat?1:grows));};
    if(source.ends_with("/base.dds")){
        if(first||last!=1)return false;
        int eyes=-1,mouth=0;
        if(eyesAndMouth(index+1)){
            const auto f=tapeCall(index+1);
            for(auto& q:f.quads){
                const int column=int(std::lround(q.u*float(f.width)/180)),row=int(std::lround(q.v*float(f.height)/180));
                if(row==1)mouth=column;else eyes=row==2?5:column;
            }
        }
        float part[4],seen[4];
        v.bounds(0,each,part,seen);
        HdFigure figure;
        if(!findHdFigure(source,eyes,mouth,scaleOf(part,seen),figure))return false;
        float by[2];
        aim(0,by);
        for(int a=0;a<4;++a)part[a]+=by[a%2];
        const auto piece=[&](const HdPart& from,float x0,float y0,float x1,float y1){
            if(x1<=x0||y1<=y0)return;
            std::vector<char> corners(4*c.stride);
            for(size_t i=0;i<4;++i){
                const float x=i%2?x1:x0,y=i/2?y1:y0,out[2]={seen[0]+(x-part[0])*(seen[2]-seen[0])/(part[2]-part[0]),seen[1]+(y-part[1])*(seen[3]-seen[1])/(part[3]-part[1])},
                    in[2]={(x-float(from.place.x))/float(from.place.width),(y-float(from.place.y))/float(from.place.height)};
                memcpy(&corners[i*c.stride],data.data(),c.stride);     // depth and color
                memcpy(&corners[i*c.stride],out,8);
                memcpy(&corners[i*c.stride+v.picture],in,8);
            }
            d->SetTexture(0,from.texture);
            setHdSampling(from.nearest);
            d->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP,2,corners.data(),c.stride);
        };
        if(!figure.face.texture)piece(figure.body,part[0],part[1],part[2],part[3]);
        else{                      // the figure around its face, and the face
            const float x0=float(figure.cut.x),y0=float(figure.cut.y),x1=x0+float(figure.cut.width),y1=y0+float(figure.cut.height);
            piece(figure.body,part[0],part[1],part[2],y0);piece(figure.body,part[0],y1,part[2],part[3]);
            piece(figure.body,part[0],y0,x0,y1);piece(figure.body,x1,y0,part[2],y1);
            piece(figure.face,x0,y0,x1,y1);
        }
        figureAt=index;
        return true;
    }
    bool any=false;
    std::vector<HdPart> better(last);
    for(size_t n=first;n<last;++n){
        float part[4],seen[4];
        v.bounds(n*each,each,part,seen);
        const HdRect where{int(std::lround(part[0])),int(std::lround(part[1])),int(std::lround(part[2]-part[0])),int(std::lround(part[3]-part[1]))};
        const float scale=scaleOf(part,seen);
        any=findHd(source,where,scale,better[n])||any;
        if(last-first==1&&where.y==197&&where.width==374&&flat&&flow::hasTask("CSelectMusicTask")) // a line of the song list
            expectHd(source,scale,std::abs(tapeCall(index).top-590)/53-1);
    }
    if(!any)return false;
    for(size_t n=first;n<last;++n){
        const auto& b=better[n];
        float by[2]{};
        if(b.texture)aim(n,by);
        if(b.texture)for(size_t i=n*each;i<(n+1)*each;++i){
            const float in[2]={(v.get(i,v.picture)*v.width+by[0]-float(b.place.x))/float(b.place.width),(v.get(i,v.picture+4)*v.height+by[1]-float(b.place.y))/float(b.place.height)};
            memcpy(&data[i*c.stride+v.picture],in,8);
        }
        d->SetTexture(0,b.texture?b.texture:l.textures[0].Get());
        if(b.texture)setHdSampling(b.nearest,b.levels);
        else for(size_t i=0;i<std::size(kSampling);++i)d->SetSamplerState(0,kSampling[i],larger&&i<2&&l.sampling[0][i]==D3DTEXF_POINT?DWORD(D3DTEXF_LINEAR):l.sampling[0][i]);
        d->DrawPrimitiveUP(c.type,2,&data[n*each*c.stride],c.stride);
    }
    return true;
}
void playAt(int index,const Placement& to,SIZE window,std::pair<int,int> only){
    auto* d=realDevice();
    const auto& c=now.calls[size_t(index)];
    const auto& l=c.look;
    if(to.hidden||c.what==Call::CLEAR||l.target)return;
    Player(d).set(l,true,to.scaleX!=1||to.scaleY!=1);
    d->SetRenderState(D3DRS_SCISSORTESTENABLE,FALSE);
    const Lens lens{720*double(to.scaleX)/window.cx,2*(360*double(to.scaleX)+to.x)/window.cx-1,1280*double(to.scaleY)/window.cy,1-2*(640*double(to.scaleY)+to.y)/window.cy};
    if(l.vertexShader){
        float constants[kConstants][4];
        memcpy(constants,l.constants,sizeof constants);
        for(auto& p:c.matrices)widen(constants[p.where],p.turned,lens,0,0);
        for(const UINT r:c.flatMatrices)if(r+4<=kConstants)widen(constants[r],true,lens,0,0);
        d->SetVertexShaderConstantF(0,constants[0],kConstants);
    }
    D3DMATRIX screen=l.projection;
    widen(&screen._11,false,lens,0,0);
    d->SetTransform(D3DTS_WORLD,&l.world);d->SetTransform(D3DTS_VIEW,&l.view);d->SetTransform(D3DTS_PROJECTION,&screen);
    if(c.what==Call::CORNERS){
        auto data=c.data;
        const bool flat=(l.format&D3DFVF_POSITION_MASK)==D3DFVF_XYZRHW;
        const size_t tint=flat?16:12;
        for(size_t at=0;at+c.stride<=data.size();at+=c.stride){
            if(flat){
                float p[2];
                memcpy(p,&data[at],8);
                p[0]=(p[0]+.5f)*to.scaleX+to.x-.5f;p[1]=(p[1]+.5f)*to.scaleY+to.y-.5f;
                memcpy(&data[at],p,8);
            }
            if(to.alpha<1&&(l.format&D3DFVF_DIFFUSE)){
                D3DCOLOR color;
                memcpy(&color,&data[at+tint],4);
                color=(color&0xffffff)|DWORD(float(color>>24)*to.alpha+.5f)<<24;
                memcpy(&data[at+tint],&color,4);
            }
        }
        if(hdThere()&&playBetter(index,c,data,flat?1:std::max(to.scaleX,to.scaleY)*std::abs(l.world._11),to.scaleX!=1||to.scaleY!=1,only))return;
        if(only.second>only.first&&c.type==D3DPT_TRIANGLELIST)d->DrawPrimitiveUP(c.type,UINT(only.second-only.first),&data[size_t(only.first)*3*c.stride],c.stride);
        else d->DrawPrimitiveUP(c.type,c.shapes,data.data(),c.stride);
        return;
    }
    d->SetStreamSource(0,l.streams[0].Get(),l.offsets[0],l.strides[0]);
    d->SetIndices(l.indices.Get());
    if(!c.copies.empty())return;       // copies of a mesh: only songs have them
    d->SetStreamSource(1,l.streams[1].Get(),l.offsets[1],l.strides[1]);
    if(c.what==Call::DRAW)d->DrawPrimitive(c.type,c.start,c.shapes);
    else d->DrawIndexedPrimitive(c.type,c.base,c.least,c.corners,c.start,c.shapes);
}
void playEdges(int index,const Placement& to,SIZE window){
    auto* d=realDevice();
    const auto& c=now.calls[size_t(index)];
    const auto& l=c.look;
    const auto f=tapeCall(index);
    const size_t places=16+(l.format&D3DFVF_DIFFUSE?4:0),many=c.stride?c.data.size()/c.stride:0;
    if(!f.flat||f.quads.size()!=1||places+8>c.stride)return;
    const float middle=(f.left+f.right)/2,half=f.width?2.5f/float(f.width):0;
    for(const bool right:{false,true}){
        auto data=c.data;
        float edge=right?-1e9f:1e9f;
        for(size_t i=0;i<many;++i){float u;memcpy(&u,&data[i*c.stride+places],4);edge=right?std::max(edge,u-half):std::min(edge,u+half);}
        for(size_t i=0;i<many;++i){
            float at[2];
            memcpy(at,&data[i*c.stride],8);
            const bool outer=(at[0]>middle)==right;
            const float x=((right?f.right:f.left)+.5f)*to.scaleX+to.x;
            at[0]=(outer?right?float(window.cx)+1:-1.f:x)-.5f;
            at[1]=(at[1]+.5f)*to.scaleY+to.y-.5f;
            memcpy(&data[i*c.stride],at,8);
            memcpy(&data[i*c.stride+places],&edge,4);
        }
        Player(d).set(l,true,true);
        d->SetRenderState(D3DRS_SCISSORTESTENABLE,FALSE);
        d->DrawPrimitiveUP(c.type,c.shapes,data.data(),c.stride);
    }
}
}
