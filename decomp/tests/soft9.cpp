/**
 * @file
 * A software Direct3D 9, for tests on a machine or session without a display.
 *
 * Built as `d3d9.dll` and put beside a copy of an EXE, it lets the unchanged program draw real pictures. It covers
 * what this project uses: fixed function, shader models 2 and 3, textures, render targets, blending, depth. Present
 * shows nothing.
 *
 * - `SOFT9_LOG=<file>`: every unsupported or invalid call once, and the speed.
 * - `SOFT9_DUMP=<folder>;<n>`: the back buffer as BMP at every n-th Present.
 * - `SOFT9_EX=1`: there is also Direct3D 9Ex. As in Windows, its devices refuse the managed pool, and another program can open
 *   its render targets by their handle. Only StretchRect() reads and writes such a picture. It shares nothing with DXGI.
 * - `SOFT9_PAD=<n>`: the rows of dynamic textures fill up to a multiple of so many bytes, as with the drivers of some graphics
 *   cards. A program that takes the width for the length of a row writes a slanted picture then.
 * - `SOFT9_BLIND=1`: fills no pixels, to measure what a program needs besides the graphics card.
 * - `SOFT9_LATE=<n>`: a query says so many times that it is not finished, like a graphics card with much to do.
 *
 * CMake builds it as the target `soft9`. By hand: `cl /LD /std:c++20 /O2 /arch:AVX2 /EHsc /MT soft9.cpp /Fe:d3d9.dll
 * user32.lib gdi32.lib`.
 *
 * Drawing is put off: a draw call transforms its vertices and queues triangles with a copy of the state. Reading,
 * locking or changing the target draws the queue, in bands of rows shared between threads.
 */
/** Keeps `windows.h` from defining `min` and `max`. */
#define NOMINMAX
/** Allows functions such as `_wfopen` without a warning. */
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <d3d9.h>
#include <immintrin.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <utility>
#include <vector>
#pragma warning(disable:4100 4324)
#ifdef _WIN64
#pragma comment(linker,"/export:Direct3DCreate9")
#pragma comment(linker,"/export:Direct3DCreate9Ex")
#pragma comment(linker,"/export:D3DPERF_BeginEvent")
#pragma comment(linker,"/export:D3DPERF_EndEvent")
#pragma comment(linker,"/export:D3DPERF_SetMarker")
#pragma comment(linker,"/export:D3DPERF_SetRegion")
#pragma comment(linker,"/export:D3DPERF_QueryRepeatFrame")
#pragma comment(linker,"/export:D3DPERF_SetOptions")
#pragma comment(linker,"/export:D3DPERF_GetStatus")
#else
#pragma comment(linker,"/export:Direct3DCreate9=_Direct3DCreate9@4")
#pragma comment(linker,"/export:Direct3DCreate9Ex=_Direct3DCreate9Ex@8")
#pragma comment(linker,"/export:D3DPERF_BeginEvent=_D3DPERF_BeginEvent@8")
#pragma comment(linker,"/export:D3DPERF_EndEvent=_D3DPERF_EndEvent@0")
#pragma comment(linker,"/export:D3DPERF_SetMarker=_D3DPERF_SetMarker@8")
#pragma comment(linker,"/export:D3DPERF_SetRegion=_D3DPERF_SetRegion@8")
#pragma comment(linker,"/export:D3DPERF_QueryRepeatFrame=_D3DPERF_QueryRepeatFrame@0")
#pragma comment(linker,"/export:D3DPERF_SetOptions=_D3DPERF_SetOptions@4")
#pragma comment(linker,"/export:D3DPERF_GetStatus=_D3DPERF_GetStatus@0")
#endif

namespace {
using V=__m128;                    ///< A register: x y z w, or r g b a.
using Bytes=std::vector<std::uint8_t>; ///< Bytes of a buffer.
constexpr int N=32;                ///< Pixels or vertices worked on at a time.
constexpr int Rows=32;             ///< Rows in a band.
constexpr int SlotColor=0,         ///< Slot of the diffuse color. A slot is a meaning that passes from vertex to
                                   ///< pixel, see slotOf().
    SlotSpecular=1,                ///< Slot of the second color.
    SlotTex=2,                     ///< Slot of the first of eight texture coordinates.
    SlotCount=32;                  ///< Number of slots.
constexpr int RegIn=32,            ///< First input register in Machine::reg, after 32 temporary ones.
    RegTex=48,                     ///< First register of texture coordinates.
    RegOut=64,                     ///< First output register. The color comes out here, in a vertex shader the slots.
    RegPos=RegOut+SlotCount,       ///< Output register of the position.
    RegSpare=RegPos+1,             ///< Register for what nobody reads.
    RegCount=RegSpare+1;           ///< Number of registers.
constexpr int RegDepth=RegOut+4;   ///< Output register of a pixel shader's depth.

// ---- log -------------------------------------------------------------------
/** An environment variable. Empty if it is not set or has 1024 characters or more. */
std::wstring variable(const wchar_t* name){
    wchar_t text[1024];
    const DWORD n=GetEnvironmentVariableW(name,text,1024);
    return n&&n<1024?std::wstring(text,n):std::wstring();
}
/** Adds a line to the log. Does nothing without `SOFT9_LOG`. */
void write(const std::string& line){
    static const std::wstring file=variable(L"SOFT9_LOG");
    if(file.empty())return;
    if(FILE* f=_wfopen(file.c_str(),L"a")){fprintf(f,"%s\n",line.c_str());fclose(f);}
}
/** Logs a text, but the same text only once. It is made as by `printf`. */
void note(const char* format,...){
    static std::set<std::string> seen;
    char text[300];
    va_list list;va_start(list,format);
    vsnprintf(text,sizeof text,format,list);
    va_end(list);
    if(seen.insert(text).second)write(text);
}
/** Logs an invalid call and gives its error, `D3DERR_INVALIDCALL`. */
HRESULT refuse(const char* what){note("refused: %s",what);return D3DERR_INVALIDCALL;}
/** Logs a call that is not supported and gives its error, `D3DERR_NOTAVAILABLE`. */
HRESULT lacking(const char* what){note("not supported: %s",what);return D3DERR_NOTAVAILABLE;}

// ---- small vector helpers ----------------------------------------------------
/** The same number four times. */
V set(float v){return _mm_set1_ps(v);}
/** Four numbers. */
V set(float x,float y,float z,float w){return _mm_setr_ps(x,y,z,w);}
/** One of the four numbers. */
float part(V v,int i){alignas(16) float f[4];_mm_store_ps(f,v);return f[i];}
/** Limits each number to 0 to 1. NaN becomes 0. */
V clamp01(V v){return _mm_min_ps(_mm_max_ps(v,_mm_setzero_ps()),set(1));}
/** Each number without its sign. */
V absolute(V v){return _mm_and_ps(v,_mm_castsi128_ps(_mm_set1_epi32(0x7fffffff)));}
/** Number `I` four times. */
template<int I> V all(V v){return _mm_shuffle_ps(v,v,I*0x55);}
/** Product of x, y and z, four times. */
V dot3(V a,V b){return _mm_dp_ps(a,b,0x7f);}
/** Product of all four numbers, four times. */
V dot4(V a,V b){return _mm_dp_ps(a,b,0xff);}
/** Order that spreads the bytes of an ARGB color to r g b a. */
const __m128i fromArgb=_mm_setr_epi8(2,-1,-1,-1,1,-1,-1,-1,0,-1,-1,-1,3,-1,-1,-1);
/** Order that puts r g b a together to an ARGB color. */
const __m128i toArgb=_mm_setr_epi8(8,4,0,12,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1);
/** An ARGB color as r g b a, 0 to 255. */
V texel(std::uint32_t c){return _mm_cvtepi32_ps(_mm_shuffle_epi8(_mm_cvtsi32_si128(int(c)),fromArgb));}
/** An ARGB color as r g b a, 0 to 1. */
V color(D3DCOLOR c){return _mm_mul_ps(texel(c),set(1/255.f));}
/** r g b a as an ARGB color. They must be within 0 to 1. */
std::uint32_t pack(V v){
    return std::uint32_t(_mm_cvtsi128_si32(_mm_shuffle_epi8(_mm_cvtps_epi32(_mm_mul_ps(v,set(255))),toArgb)));
}
/** A point times a matrix, as Direct3D multiplies them. */
V times(V v,const D3DMATRIX& m){
    return _mm_add_ps(_mm_add_ps(_mm_mul_ps(all<0>(v),_mm_loadu_ps(m.m[0])),_mm_mul_ps(all<1>(v),_mm_loadu_ps(m.m[1]))),
                      _mm_add_ps(_mm_mul_ps(all<2>(v),_mm_loadu_ps(m.m[2])),_mm_mul_ps(all<3>(v),_mm_loadu_ps(m.m[3]))));
}
/** Product of two matrices, the first one applied first. */
D3DMATRIX product(const D3DMATRIX& a,const D3DMATRIX& b){
    D3DMATRIX out;
    for(int r=0;r<4;++r)_mm_storeu_ps(out.m[r],times(_mm_loadu_ps(a.m[r]),b));
    return out;
}
/** The matrix that changes nothing. */
D3DMATRIX identity(){D3DMATRIX m{};for(int i=0;i<4;++i)m.m[i][i]=1;return m;}
/** Direct3D's comparison `func` of two numbers. True for an unknown one. */
bool compare(DWORD func,float a,float b){
    switch(func){
    case D3DCMP_NEVER:return false;case D3DCMP_LESS:return a<b;case D3DCMP_EQUAL:return a==b;
    case D3DCMP_LESSEQUAL:return a<=b;case D3DCMP_GREATER:return a>b;case D3DCMP_NOTEQUAL:return a!=b;
    case D3DCMP_GREATEREQUAL:return a>=b;default:return true;
    }
}
/** What two rectangles have in common. It can be empty. */
RECT meet(RECT a,const RECT& b){
    return {std::max(a.left,b.left),std::max(a.top,b.top),std::min(a.right,b.right),std::min(a.bottom,b.bottom)};
}
/** Whether a rectangle has no pixels. */
bool empty(const RECT& r){return r.left>=r.right||r.top>=r.bottom;}

// ---- pictures ------------------------------------------------------------------
/** Bytes of a pixel. 0 for a format that is not supported, depth too. */
int sizeOf(D3DFORMAT f){
    switch(f){
    case D3DFMT_A8R8G8B8:case D3DFMT_X8R8G8B8:return 4;
    case D3DFMT_R5G6B5:case D3DFMT_A1R5G5B5:case D3DFMT_X1R5G5B5:case D3DFMT_A4R4G4B4:case D3DFMT_A8L8:return 2;
    case D3DFMT_A8:case D3DFMT_L8:return 1;
    default:return 0;
    }
}
/** Whether this is a format for depth. All of them are kept as floats. */
bool isDepth(D3DFORMAT f){
    return f==D3DFMT_D24S8||f==D3DFMT_D24X8||f==D3DFMT_D16||f==D3DFMT_D32||f==D3DFMT_D16_LOCKABLE;
}
/** A picture in memory: a level of a texture, a target or a depth buffer. */
struct Image {
    UINT width=0,                  ///< Width in pixels.
        height=0,                  ///< Height in pixels.
        pitch=0;                   ///< Bytes of a row, a multiple of 4. Can be more than the pixels need, see `SOFT9_PAD`.
    D3DFORMAT format=D3DFMT_UNKNOWN; ///< Format that the program asked for.
    std::vector<std::uint32_t> raw; ///< As the program sees it, or floats for depth.
    std::vector<std::uint32_t> decoded; ///< ARGB, for the formats that are not.
    std::vector<std::uint8_t> stencil; ///< Stencil values, for a depth buffer that has been used with them.
    unsigned queued=0;             ///< Number of the queue that uses it, see Queue::number.
    std::uint32_t* common=nullptr; ///< For a picture that several programs have: the memory of all. #raw is a copy.
    HANDLE map=nullptr;            ///< Belongs to #common.
    /** Frees #common. */
    ~Image(){if(common)UnmapViewOfFile(common);if(map)CloseHandle(map);}
    /** There is only one owner of the memory. */
    Image(const Image&)=delete;
    /** The same. */
    Image& operator=(const Image&)=delete;
    /** Makes that memory, or opens the one that belongs to a handle. False when there is none. */
    bool share(HANDLE& handle){
        static std::atomic<unsigned> count=0;
        const bool fresh=!handle;
        if(fresh)handle=HANDLE(size_t((GetCurrentProcessId()<<9|(++count&511))&0x7fffffff));
        wchar_t name[40];
        swprintf_s(name,L"Local\\soft9-%u",unsigned(size_t(handle)));
        map=fresh?CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,DWORD(raw.size()*4),name):OpenFileMappingW(FILE_MAP_ALL_ACCESS,FALSE,name);
        if(map)common=static_cast<std::uint32_t*>(MapViewOfFile(map,FILE_MAP_ALL_ACCESS,0,0,raw.size()*4));
        return common!=nullptr;
    }
    /** Makes a picture filled with 0, whose rows are a multiple of `pad` bytes long. */
    Image(UINT w,UINT h,D3DFORMAT f,UINT pad=4):width(w),height(h),pitch((w*(isDepth(f)?4:sizeOf(f))+pad-1)/pad*pad),format(f){
        raw.assign(size_t(pitch/4)*h,0);
        if(!wide())decoded.assign(size_t(w)*h,0);
    }
    /** Whether #raw already is ARGB. */
    bool wide()const{return format==D3DFMT_A8R8G8B8||format==D3DFMT_X8R8G8B8;}
    /** Whether the format has no opacity. Its pixels count as opaque. */
    bool opaque()const{return format!=D3DFMT_A8R8G8B8&&format!=D3DFMT_A1R5G5B5&&format!=D3DFMT_A4R4G4B4&&format!=D3DFMT_A8&&format!=D3DFMT_A8L8;}
    /** The pixels as ARGB. */
    std::uint32_t* pixels(){return wide()?raw.data():decoded.data();}
    /** From one row of pixels() to the next, in pixels. */
    int stride()const{return int(wide()?pitch/4:width);}
    /** The memory that the program locks. */
    std::uint8_t* bytes(){return reinterpret_cast<std::uint8_t*>(raw.data());}
    /** Decodes the picture after the program has changed it. */
    void changed(){
        if(wide()||isDepth(format))return;
        for(UINT y=0;y<height;++y)for(UINT x=0;x<width;++x){
            const std::uint8_t* p=bytes()+size_t(pitch)*y+x*sizeOf(format);
            const unsigned c=sizeOf(format)==2?p[0]|p[1]<<8:p[0];
            auto part=[&](int at,int bits){const unsigned top=(1u<<bits)-1;return ((c>>at&top)*255+top/2)/top;};
            unsigned a=255,r=0,g=0,b=0;
            switch(format){
            case D3DFMT_R5G6B5:r=part(11,5);g=part(5,6);b=part(0,5);break;
            case D3DFMT_A1R5G5B5:a=part(15,1);[[fallthrough]];
            case D3DFMT_X1R5G5B5:r=part(10,5);g=part(5,5);b=part(0,5);break;
            case D3DFMT_A4R4G4B4:a=part(12,4);r=part(8,4);g=part(4,4);b=part(0,4);break;
            case D3DFMT_A8L8:a=c>>8;r=g=b=c&255;break;
            case D3DFMT_A8:a=c;break;
            default:r=g=b=c;
            }
            decoded[size_t(y)*width+x]=a<<24|r<<16|g<<8|b;
        }
    }
};
using Picture=std::shared_ptr<Image>; ///< A picture that objects and waiting draws share.
/** A sampler with its texture. */
struct View {
    /** One level of the texture. */
    struct Level {
        const std::uint32_t* pixels; ///< Its pixels as ARGB.
        int width,                 ///< Width in pixels.
            height,                ///< Height in pixels.
            stride;                ///< From one row to the next, in pixels.
    };
    Level levels[14];              ///< The levels, the largest first.
    int count=0;                   ///< Number of levels. 0 for no texture.
    DWORD u=1,                     ///< What happens beyond the left and right edge, `D3DTADDRESS_*`.
        v=1,                       ///< The same for top and bottom.
        mag=1,                     ///< Filter when a texel is larger than a pixel, `D3DTEXF_*`.
        min=1,                     ///< Filter when it is smaller.
        mip=0;                     ///< Filter between levels. 0 for only the first level.
    float bias=0;                  ///< Added to the level.
    /** Color beyond the edge, 0 to 255. */
    V border=_mm_setzero_ps();
    bool opaque=false;             ///< Whether the texture's opacity is always 1.
    /** Whether the level matters at all. */
    bool wantsLod()const{return count>1||mag!=min;}

    /** One axis: finds the two texels and how far it is to the second, 0 to 1. Always true. */
    static bool place(DWORD mode,float t,int size,bool linear,int& a,int& b,float& part){
        if(mode==D3DTADDRESS_WRAP)t-=std::floor(t);
        else if(mode==D3DTADDRESS_MIRROR){t*=.5f;t-=std::floor(t);t*=2;if(t>1)t=2-t;}
        else if(mode==D3DTADDRESS_MIRRORONCE)t=std::fabs(t);
        t*=float(size);
        if(linear)t-=.5f;
        t=t>-2.f?t:-2.f;                 // also takes NaN away
        t=t<float(size+1)?t:float(size+1);
        const float down=std::floor(t);
        a=int(down);b=a+1;part=linear?t-down:0;
        if(mode==D3DTADDRESS_WRAP){
            if(a<0)a+=size;
            if(a>=size)a-=size;
            if(b>=size)b-=size;
        }else if(mode!=D3DTADDRESS_BORDER){a=std::clamp(a,0,size-1);b=std::clamp(b,0,size-1);}
        return true;
    }
    /** Reads one level at `n` places. */
    void from(const Level& l,bool linear,const V* at,int n,V* out)const{
        const V scale=set(1/255.f);
        const bool edge=u==D3DTADDRESS_BORDER||v==D3DTADDRESS_BORDER;
        for(int i=0;i<n;++i){
            int x0,x1,y0,y1;float fx,fy;
            place(u,_mm_cvtss_f32(at[i]),l.width,linear,x0,x1,fx);
            place(v,_mm_cvtss_f32(all<1>(at[i])),l.height,linear,y0,y1,fy);
            auto get=[&](int x,int y){
                if(edge&&(unsigned(x)>=unsigned(l.width)||unsigned(y)>=unsigned(l.height)))return border;
                return texel(l.pixels[size_t(y)*l.stride+x]);
            };
            V c=get(x0,y0);
            if(linear){
                const V px=set(fx),py=set(fy);
                const V b=get(x1,y0),d=get(x0,y1),e=get(x1,y1);
                c=_mm_add_ps(c,_mm_mul_ps(_mm_sub_ps(b,c),px));
                const V low=_mm_add_ps(d,_mm_mul_ps(_mm_sub_ps(e,d),px));
                c=_mm_add_ps(c,_mm_mul_ps(_mm_sub_ps(low,c),py));
            }
            out[i]=_mm_mul_ps(c,scale);
        }
    }
    /**
     * Reads the texture at `n` places. `lod` is the level, below 0 for a magnified texture. Black without a texture.
     */
    void sample(const V* at,int n,float lod,V* out)const{
        if(!count){for(int i=0;i<n;++i)out[i]=set(0,0,0,1);return;}
        lod+=bias;
        if(!(lod>0))from(levels[0],mag>=D3DTEXF_LINEAR,at,n,out);
        else if(mip==D3DTEXF_NONE||count==1)from(levels[0],min>=D3DTEXF_LINEAR,at,n,out);
        else if(mip==D3DTEXF_POINT)from(levels[std::min(int(lod+.5f),count-1)],min>=D3DTEXF_LINEAR,at,n,out);
        else{
            lod=std::min(lod,float(count-1));
            const int a=int(lod);
            from(levels[a],min>=D3DTEXF_LINEAR,at,n,out);
            if(lod>float(a)){
                V next[N];
                from(levels[a+1],min>=D3DTEXF_LINEAR,at,n,next);
                const V p=set(lod-float(a));
                for(int i=0;i<n;++i)out[i]=_mm_add_ps(out[i],_mm_mul_ps(_mm_sub_ps(next[i],out[i]),p));
            }
        }
        if(opaque)for(int i=0;i<n;++i)out[i]=_mm_blend_ps(out[i],set(1),8);
    }
};
/**
 * The level that fits when texture coordinates change this much from one pixel to the next, to the right and down.
 * -10 if they do not change.
 */
float lodOf(float ux,float vx,float uy,float vy,const View& s){
    const float w=float(s.levels[0].width),h=float(s.levels[0].height);
    ux*=w;uy*=w;vx*=h;vy*=h;
    const float most=std::max(ux*ux+vx*vx,uy*uy+vy*vy);
    return most>0?.5f*std::log2(most):-10.f;
}

// ---- shaders ---------------------------------------------------------------------
/**
 * Number of a meaning that passes from vertex to pixel. Colors are 0 and 1, texture coordinates 2 to 9, others as
 * they turn up. The last number if there are too many.
 */
int slotOf(DWORD usage,DWORD index){
    if(usage==D3DDECLUSAGE_COLOR&&index<2)return int(index);
    if(usage==D3DDECLUSAGE_TEXCOORD&&index<8)return SlotTex+int(index);
    static std::map<std::pair<DWORD,DWORD>,int> others;
    const auto at=others.try_emplace({usage,index},SlotTex+8+int(others.size())).first;
    if(at->second>=SlotCount){note("not supported: more than %d shader outputs",SlotCount);return SlotCount-1;}
    return at->second;
}
/** Kind of register that an instruction reads. */
enum {
    FromReg,                       ///< A register of Machine::reg.
    FromConst,                     ///< A constant.
    FromInt,                       ///< A constant of whole numbers.
    FromBool,                      ///< A yes or no constant.
    FromPredicate,                 ///< The predicate.
    FromLoop,                      ///< The loop's counter.
    FromLabel                      ///< A place to call.
};
/** What an instruction reads. */
struct Src {
    int file=FromReg,              ///< Kind of register, such as #FromReg.
        index=0,                   ///< Number of the register.
        mod=0;                     ///< Change of the value: 1 negative, 11 without sign, 12 both, 13 not.
    int rel=0,                     ///< Added to #index: 0 nothing, 1 a0, 2 aL.
        relPart=0;                 ///< Which part of a0, 0 to 3.
    unsigned swizzle=0xe4;         ///< Order of the four parts, two bits each. `0xe4` leaves them as they are.
    __m128i order{};               ///< The same order in the form that the processor takes.
};
/** One instruction of a shader. */
struct Op {
    int code=0,                    ///< What it does, `D3DSIO_*`.
        control=0,                 ///< Further choice, such as the comparison.
        dst=RegSpare,              ///< Register that it writes.
        mask=15,                   ///< Which parts it writes, a bit each.
        sampler=0,                 ///< Sampler that it reads.
        jump=-1;                   ///< Instruction that belongs to it, such as the end of a loop. -1 for none.
    bool sat=false,                ///< Limits the result to 0 to 1.
        addr=false,                ///< Writes the address register a0.
        predicated=false,          ///< Writes only where the predicate says so.
        notPredicate=false,        ///< Nothing uses it. Src::mod 13 says the same.
        toPredicate=false;         ///< Writes the predicate.
    int direct=-1;                 ///< The pixel input that a texture coordinate comes from. -1 if it is calculated.
    Src predicate,                 ///< The predicate, if #predicated.
        s[4];                      ///< What it reads.
    int sources=0;                 ///< How many of #s are used.
};
/** A shader, read from its code. */
struct Program {
    /** A value that comes in. */
    struct Input {
        DWORD usage,               ///< Its meaning, `D3DDECLUSAGE_*`. 99 for a pixel's place and side.
            index;                 ///< Number of that meaning. With 99: 0 place, 1 side.
        int reg;                   ///< Register where it goes.
    };
    std::vector<DWORD> code;       ///< The code as the program gave it.
    bool pixel=false,              ///< Pixel shader, not vertex shader.
        flow=false,                ///< Has branches or a predicate, so it runs for one pixel at a time.
        kills=false,               ///< Can drop pixels. Nothing reads this.
        depth=false,               ///< Writes the depth.
        relative=false;            ///< Reads constants through a0 or aL.
    int major=2,                   ///< Shader model, 2 or 3.
        constants=0;               ///< How many constants it reads.
    std::vector<Op> ops;           ///< The instructions.
    std::vector<Input> inputs;     ///< The values that come in.
    std::vector<std::pair<int,V>> defs; ///< Constants that the shader defines.
    std::vector<std::pair<int,std::array<int,4>>> intDefs; ///< Constants of whole numbers that it defines.
    std::vector<std::pair<int,BOOL>> boolDefs; ///< Yes or no constants that it defines.
    unsigned samplers=0;           ///< Samplers that it reads, a bit each.

    /** Reads a shader's code. False if it is not one, of model 1, or broken. */
    bool parse(const DWORD* t);
};
/** Whether an instruction is supported. */
bool known(int c){
    return c<=D3DSIO_DEFI||c==D3DSIO_TEXKILL||c==D3DSIO_TEX||c==D3DSIO_EXPP||c==D3DSIO_LOGP||
           c==D3DSIO_DEF||c==D3DSIO_CMP||(c>=D3DSIO_DP2ADD&&c<=D3DSIO_BREAKP);
}
bool Program::parse(const DWORD* t){
    const DWORD* start=t;
    pixel=(*t>>16)==0xffff;
    if(!pixel&&(*t>>16)!=0xfffe)return false;
    major=int(*t>>8&255);
    if(major<2){note("not supported: %s_%d_%d",pixel?"ps":"vs",major,int(*t&255));return false;}
    ++t;
    int outputs[SlotCount];              // vs_3_0: the meaning of o0, o1...
    std::fill(std::begin(outputs),std::end(outputs),RegSpare);
    std::vector<int> open;
    std::map<int,int> labels;
    auto reg=[&](DWORD p)->int{          // where a register is kept
        const int type=int((p>>28&7)|(p>>8&0x18)),i=int(p&0x7ff);
        switch(type){
        case D3DSPR_TEMP:return i<32?i:RegSpare;
        case D3DSPR_INPUT:return i<16?RegIn+i:RegSpare;
        case D3DSPR_TEXTURE:return i<16?RegTex+i:RegSpare;             // a0 in a vertex shader is caught before
        case D3DSPR_RASTOUT:return i==0?RegPos:i==1?RegOut+slotOf(D3DDECLUSAGE_FOG,0):RegOut+slotOf(D3DDECLUSAGE_PSIZE,0);
        case D3DSPR_ATTROUT:return RegOut+i;
        case D3DSPR_OUTPUT:return major>=3?(i<SlotCount?outputs[i]:RegSpare):RegOut+SlotTex+i;
        case D3DSPR_COLOROUT:return RegOut+i;
        case D3DSPR_DEPTHOUT:depth=true;return RegDepth;
        case D3DSPR_MISCTYPE:return RegTex+14+(i&1);                  // vPos, vFace
        default:note("not supported: shader register type %d",type);return RegSpare;
        }
    };
    auto source=[&](const DWORD*& p){
        Src s;
        const DWORD v=*p++;
        const int type=int((v>>28&7)|(v>>8&0x18));
        s.index=int(v&0x7ff);s.mod=int(v>>24&15);s.swizzle=v>>16&255;
        s.order=_mm_setr_epi32(int(s.swizzle&3),int(s.swizzle>>2&3),int(s.swizzle>>4&3),int(s.swizzle>>6));
        if(s.mod&&s.mod!=1&&s.mod!=11&&s.mod!=12&&s.mod!=13)note("not supported: shader source modifier %d",s.mod);
        switch(type){
        case D3DSPR_CONST:s.file=FromConst;break;
        case D3DSPR_CONSTINT:s.file=FromInt;break;
        case D3DSPR_CONSTBOOL:s.file=FromBool;break;
        case D3DSPR_PREDICATE:s.file=FromPredicate;flow=true;break;
        case D3DSPR_LOOP:s.file=FromLoop;flow=true;break;
        case D3DSPR_LABEL:s.file=FromLabel;break;
        case D3DSPR_SAMPLER:break;
        default:s.index=reg(v);
        }
        if(v&D3DSHADER_ADDRMODE_RELATIVE){
            const DWORD r=*p++;
            s.rel=int((r>>28&7)|(r>>8&0x18))==D3DSPR_LOOP?2:1;
            s.relPart=int(r>>16&3);
            if(s.rel==2)flow=true;
            if(s.file==FromConst)relative=true;else note("not supported: relative input register");
        }else if(s.file==FromConst)constants=std::max(constants,s.index+1);
        return s;
    };
    for(;*t!=D3DSIO_END;){
        const DWORD token=*t++;
        const int code_=int(token&0xffff);
        if(code_==D3DSIO_COMMENT){t+=token>>16&0x7fff;continue;}
        const DWORD* p=t;
        t+=token>>24&15;
        Op o;
        o.code=code_;o.control=int(token>>16&255);
        if(!known(code_)){note("not supported: shader instruction %d",code_);continue;}
        switch(code_){
        case D3DSIO_NOP:continue;
        case D3DSIO_DCL:{
            const DWORD what=p[0],to=p[1];
            const int type=int((to>>28&7)|(to>>8&0x18)),i=int(to&0x7ff);
            const DWORD usage=what&31,index=what>>16&15;
            if(type==D3DSPR_SAMPLER){
                if((what>>27&15)!=2)note("not supported: cube or volume sampler");
            }else if(!pixel&&type==D3DSPR_INPUT)inputs.push_back({usage,index,reg(to)});
            else if(!pixel&&type==D3DSPR_OUTPUT){
                if(i<SlotCount)outputs[i]=usage==D3DDECLUSAGE_POSITION&&!index?RegPos:RegOut+slotOf(usage,index);
            }else if(pixel&&type==D3DSPR_MISCTYPE)inputs.push_back({99,DWORD(i),reg(to)});
            else if(pixel&&major>=3)inputs.push_back({usage,index,reg(to)});
            else if(pixel)inputs.push_back({DWORD(type==D3DSPR_INPUT?D3DDECLUSAGE_COLOR:D3DDECLUSAGE_TEXCOORD),DWORD(i),reg(to)});
            continue;
        }
        case D3DSIO_DEF:defs.push_back({int(p[0]&0x7ff),_mm_loadu_ps(reinterpret_cast<const float*>(p+1))});continue;
        case D3DSIO_DEFI:intDefs.push_back({int(p[0]&0x7ff),{int(p[1]),int(p[2]),int(p[3]),int(p[4])}});continue;
        case D3DSIO_DEFB:boolDefs.push_back({int(p[0]&0x7ff),BOOL(p[1])});continue;
        case D3DSIO_IF:case D3DSIO_IFC:case D3DSIO_ELSE:case D3DSIO_ENDIF:case D3DSIO_REP:case D3DSIO_ENDREP:
        case D3DSIO_LOOP:case D3DSIO_ENDLOOP:case D3DSIO_BREAK:case D3DSIO_BREAKC:case D3DSIO_BREAKP:
        case D3DSIO_CALL:case D3DSIO_CALLNZ:case D3DSIO_RET:case D3DSIO_LABEL:
            flow=true;
            while(p<t&&o.sources<4)o.s[o.sources++]=source(p);
            break;
        default:{
            const DWORD d=*p++;
            const int type=int((d>>28&7)|(d>>8&0x18));
            o.mask=int(d>>16&15);o.sat=(d&D3DSPDM_SATURATE)!=0;
            if(d&D3DSHADER_ADDRMODE_RELATIVE){note("not supported: relative output register");++p;}
            if(!pixel&&type==D3DSPR_ADDR)o.addr=true;
            else if(type==D3DSPR_PREDICATE){o.toPredicate=true;flow=true;}
            else o.dst=reg(d);
            if(token&D3DSHADER_INSTRUCTION_PREDICATED){o.predicated=flow=true;o.predicate=source(p);}
            while(p<t&&o.sources<4)o.s[o.sources++]=source(p);
        }
        }
        const int here=int(ops.size());
        switch(code_){
        case D3DSIO_TEXKILL:kills=true;break;
        case D3DSIO_TEX:case D3DSIO_TEXLDL:case D3DSIO_TEXLDD:{
            o.sampler=o.s[1].index&15;samplers|=1u<<o.sampler;
            const auto& c=o.s[0];
            if(pixel&&c.file==FromReg&&c.index>=RegIn&&c.index<RegOut&&!c.mod&&(c.swizzle&15)==4)o.direct=c.index;
            break;
        }
        case D3DSIO_DSX:case D3DSIO_DSY:note("approximated: shader derivatives are 0");break;
        case D3DSIO_IF:case D3DSIO_IFC:case D3DSIO_REP:case D3DSIO_LOOP:open.push_back(here);break;
        case D3DSIO_ELSE:case D3DSIO_ENDIF:case D3DSIO_ENDREP:case D3DSIO_ENDLOOP:
            if(open.empty())return false;
            ops[size_t(open.back())].jump=here;o.jump=open.back();open.pop_back();
            if(code_==D3DSIO_ELSE)open.push_back(here);
            break;
        case D3DSIO_LABEL:labels[o.s[0].index]=here;break;
        }
        ops.push_back(o);
    }
    for(auto& o:ops)if(o.code==D3DSIO_CALL||o.code==D3DSIO_CALLNZ)o.jump=labels.contains(o.s[0].index)?labels[o.s[0].index]:-1;
    // A break leaves the loop around it.
    std::vector<int> loops;
    for(int i=0;i<int(ops.size());++i)switch(ops[size_t(i)].code){
    case D3DSIO_REP:case D3DSIO_LOOP:loops.push_back(ops[size_t(i)].jump);break;
    case D3DSIO_ENDREP:case D3DSIO_ENDLOOP:if(!loops.empty())loops.pop_back();break;
    case D3DSIO_BREAK:case D3DSIO_BREAKC:case D3DSIO_BREAKP:if(!loops.empty())ops[size_t(i)].jump=loops.back();break;
    }
    if(relative)constants=pixel?224:256;
    for(auto& [i,v]:defs)constants=std::max(constants,i+1);
    code.assign(start,t+1);
    return true;
}
/** Knows how fast a texture coordinate changes over the screen. */
struct Lods {
    virtual float at(int reg,const View&)=0; ///< The level that fits for the texture coordinate in register `reg`.
};
/** Runs a program over up to N vertices or pixels. With branches, one at a time. */
struct Machine {
    V reg[RegCount][N];            ///< All registers, for each vertex or pixel.
    const V* constants=nullptr;    ///< The constants. As many as the program reads.
    /** The constants of whole numbers. */
    const int (*ints)[4]=nullptr;
    const BOOL* bools=nullptr;     ///< The yes or no constants.
    const View* views=nullptr;     ///< The samplers.
    Lods* lods=nullptr;            ///< Knows the level for a texture coordinate. Null in a vertex shader.
    unsigned killed=0;             ///< Dropped pixels, a bit each.
private:
    int address[N][4];             ///< Address register a0, for each vertex or pixel.
    V predicate{};                 ///< Predicate. Only one, because such programs run one at a time.
    int loop=0,                    ///< Counter of the loop, aL.
        first=0,                   ///< First vertex or pixel worked on.
        last=0;                    ///< The one after the last.
    V room[4][N];                  ///< Room for the values that an instruction reads.

    /** The values of a source for all vertices or pixels. They are in the register itself or in room `slot`. */
    const V* get(const Src& s,int slot){
        V* out=room[slot];
        auto finish=[&](V v){
            if(s.swizzle!=0xe4)v=_mm_permutevar_ps(v,s.order);
            switch(s.mod){
            case 1:return _mm_xor_ps(v,set(-0.f));
            case 11:return absolute(v);
            case 12:return _mm_or_ps(v,set(-0.f));
            }
            return v;
        };
        switch(s.file){
        case FromReg:
            if(s.swizzle==0xe4&&!s.mod)return reg[s.index];
            for(int i=first;i<last;++i)out[i]=finish(reg[s.index][i]);
            break;
        case FromConst:
            if(!s.rel){const V v=finish(constants[s.index]);for(int i=first;i<last;++i)out[i]=v;}
            else for(int i=first;i<last;++i){
                const int at=s.index+(s.rel==2?loop:address[i][s.relPart]);
                out[i]=finish(unsigned(at)<256?constants[at]:_mm_setzero_ps());
            }
            break;
        case FromLoop:for(int i=first;i<last;++i)out[i]=set(float(loop));break;
        case FromInt:for(int i=first;i<last;++i)out[i]=_mm_cvtepi32_ps(_mm_loadu_si128(reinterpret_cast<const __m128i*>(ints[s.index&15])));break;
        default:for(int i=first;i<last;++i)out[i]=_mm_setzero_ps();
        }
        return out;
    }
    /** Writes the result of an instruction for each vertex or pixel, with its mask, limit and predicate. */
    template<class F> void each(const Op& o,F f){
        V* d=reg[o.dst];
        if(o.mask==15&&!o.sat&&!o.predicated){for(int i=first;i<last;++i)d[i]=f(i);return;}
        V keep=_mm_castsi128_ps(_mm_setr_epi32(-(o.mask&1),-(o.mask>>1&1),-(o.mask>>2&1),-(o.mask>>3)));
        if(o.predicated)keep=_mm_and_ps(keep,chosen(o.predicate));
        for(int i=first;i<last;++i){V v=f(i);if(o.sat)v=clamp01(v);d[i]=_mm_blendv_ps(d[i],v,keep);}
    }
    /** The predicate as a source asks for it, all bits set where it is true. */
    V chosen(const Src& s){
        V p=_mm_permutevar_ps(predicate,s.order);
        return s.mod==13?_mm_xor_ps(p,_mm_castsi128_ps(_mm_set1_epi32(-1))):p;
    }
    /** Writes the result of an instruction that takes one number and gives it four times. */
    template<class F> void scalar(const Op& o,const V* a,F f){each(o,[&](int i){return set(f(_mm_cvtss_f32(a[i])));});}
    /** Compares four numbers. `how` is a `D3DSHADER_COMPARISON`. Nothing is true for an unknown one. */
    static V relation(int how,V a,V b){
        switch(how){
        case 1:return _mm_cmpgt_ps(a,b);case 2:return _mm_cmpeq_ps(a,b);case 3:return _mm_cmpge_ps(a,b);
        case 4:return _mm_cmplt_ps(a,b);case 5:return _mm_cmpneq_ps(a,b);case 6:return _mm_cmple_ps(a,b);
        }
        return _mm_setzero_ps();
    }
    /** The condition of `if`, `break` and `callnz`. */
    bool holds(const Op& o){
        if(o.code==D3DSIO_IFC||o.code==D3DSIO_BREAKC){
            const V a=get(o.s[0],0)[first],b=get(o.s[1],1)[first];
            return _mm_movemask_ps(relation(o.control&7,a,b))&1;
        }
        const Src& s=o.s[o.code==D3DSIO_CALLNZ?1:0];
        if(s.file==FromPredicate)return _mm_movemask_ps(chosen(s))&1;
        return (bools[s.index&15]!=0)!=(s.mod==13);
    }
    /** Multiplies by a matrix whose rows are in consecutive registers. */
    void matrix(const Op& o,int columns,int rows){
        const V* a=get(o.s[0],0);
        V out[N];
        Src row=o.s[1];
        const V* m[4];
        for(int r=0;r<rows;++r){m[r]=get(row,r==0?1:r==1?2:3);if(r==2&&rows==4){std::copy(m[2]+first,m[2]+last,out+first);m[2]=out;}++row.index;}
        for(int i=first;i<last;++i){
            V v[4]={_mm_setzero_ps(),_mm_setzero_ps(),_mm_setzero_ps(),_mm_setzero_ps()};
            for(int r=0;r<rows;++r)v[r]=columns==4?dot4(a[i],m[r][i]):dot3(a[i],m[r][i]);
            out[i]=_mm_movelh_ps(_mm_unpacklo_ps(v[0],v[1]),_mm_unpacklo_ps(v[2],v[3]));
        }
        each(o,[&](int i){return out[i];});
    }
    /** Reads a texture, with the right level. */
    void texture(const Op& o){
        const View& view=views[o.sampler];
        const V* at=get(o.s[0],0);
        V moved[N],out[N];
        float lod=0;
        const int n=last-first;
        if(o.code==D3DSIO_TEX&&(o.control&1)){                          // projected
            for(int i=first;i<last;++i)moved[i]=_mm_div_ps(at[i],all<3>(at[i]));
            at=moved;
        }
        if(o.code==D3DSIO_TEXLDL||(o.code==D3DSIO_TEX&&o.control==2&&view.wantsLod())){    // a level each
            for(int i=first;i<last;++i){
                lod=part(at[i],3);
                if(o.code==D3DSIO_TEX)lod+=o.direct>=0&&lods?lods->at(o.direct,view):0;
                view.sample(at+i,1,lod,out+i);
            }
        }else{
            if(view.count&&view.wantsLod()){
                if(o.code==D3DSIO_TEXLDD){
                    const V x=get(o.s[2],2)[first],y=get(o.s[3],3)[first];
                    lod=lodOf(part(x,0),part(x,1),part(y,0),part(y,1),view);
                }else if(o.direct>=0&&lods&&!(o.control&1))lod=lods->at(o.direct,view);
                else if(n>1){                                           // from the neighbours in the row
                    const V d=_mm_mul_ps(_mm_sub_ps(at[last-1],at[first]),set(1/float(n-1)));
                    lod=lodOf(part(d,0),part(d,1),0,0,view);
                }
            }
            view.sample(at+first,n,lod,out+first);
        }
        if(o.sources>1&&o.s[1].swizzle!=0xe4)for(int i=first;i<last;++i)out[i]=_mm_permutevar_ps(out[i],o.s[1].order);
        each(o,[&](int i){return out[i];});
    }
    /** Carries out one instruction. */
    void step(const Op& o);
    /** Carries out a program with branches for one vertex or pixel. Gives up after a million steps. */
    void walk(const Program& p);
public:
    /** Carries out a program for `n` vertices or pixels. */
    void run(const Program& p,int n){
        killed=0;
        if(p.flow)for(first=0;first<n;++first){last=first+1;walk(p);}
        else{first=0;last=n;for(auto& o:p.ops)step(o);}
    }
};
void Machine::step(const Op& o){
    if(o.code==D3DSIO_TEXKILL){
        const V* d=reg[o.dst];
        const bool on=!o.predicated||(_mm_movemask_ps(chosen(o.predicate))&1);
        for(int i=first;i<last;++i)if(on&&(_mm_movemask_ps(_mm_cmplt_ps(d[i],_mm_setzero_ps()))&o.mask))killed|=1u<<i;
        return;
    }
    if(o.code==D3DSIO_TEX||o.code==D3DSIO_TEXLDL||o.code==D3DSIO_TEXLDD){texture(o);return;}
    if(o.code>=D3DSIO_M4x4&&o.code<=D3DSIO_M3x2){
        static constexpr int shape[][2]={{4,4},{4,3},{3,4},{3,3},{3,2}};
        matrix(o,shape[o.code-D3DSIO_M4x4][0],shape[o.code-D3DSIO_M4x4][1]);
        return;
    }
    const V* a=o.sources>0?get(o.s[0],0):nullptr;
    const V* b=o.sources>1?get(o.s[1],1):nullptr;
    const V* c=o.sources>2?get(o.s[2],2):nullptr;
    if(o.addr){                          // a0
        for(int i=first;i<last;++i){
            alignas(16) int v[4];
            _mm_store_si128(reinterpret_cast<__m128i*>(v),_mm_cvtps_epi32(a[i]));
            for(int k=0;k<4;++k)if(o.mask>>k&1)address[i][k]=v[k];
        }
        return;
    }
    if(o.toPredicate){predicate=relation(o.control&7,a[first],b[first]);return;}
    const V one=set(1);
    switch(o.code){
    case D3DSIO_MOV:case D3DSIO_MOVA:each(o,[&](int i){return a[i];});break;
    case D3DSIO_ADD:each(o,[&](int i){return _mm_add_ps(a[i],b[i]);});break;
    case D3DSIO_SUB:each(o,[&](int i){return _mm_sub_ps(a[i],b[i]);});break;
    case D3DSIO_MUL:each(o,[&](int i){return _mm_mul_ps(a[i],b[i]);});break;
    case D3DSIO_MAD:each(o,[&](int i){return _mm_add_ps(_mm_mul_ps(a[i],b[i]),c[i]);});break;
    case D3DSIO_DP3:each(o,[&](int i){return dot3(a[i],b[i]);});break;
    case D3DSIO_DP4:each(o,[&](int i){return dot4(a[i],b[i]);});break;
    case D3DSIO_DP2ADD:each(o,[&](int i){return _mm_add_ps(_mm_dp_ps(a[i],b[i],0x3f),c[i]);});break;
    case D3DSIO_MIN:each(o,[&](int i){return _mm_min_ps(a[i],b[i]);});break;
    case D3DSIO_MAX:each(o,[&](int i){return _mm_max_ps(a[i],b[i]);});break;
    case D3DSIO_SLT:each(o,[&](int i){return _mm_and_ps(_mm_cmplt_ps(a[i],b[i]),one);});break;
    case D3DSIO_SGE:each(o,[&](int i){return _mm_and_ps(_mm_cmpge_ps(a[i],b[i]),one);});break;
    case D3DSIO_CMP:each(o,[&](int i){return _mm_blendv_ps(c[i],b[i],_mm_cmpge_ps(a[i],_mm_setzero_ps()));});break;
    case D3DSIO_LRP:each(o,[&](int i){return _mm_add_ps(_mm_mul_ps(a[i],_mm_sub_ps(b[i],c[i])),c[i]);});break;
    case D3DSIO_FRC:each(o,[&](int i){return _mm_sub_ps(a[i],_mm_floor_ps(a[i]));});break;
    case D3DSIO_ABS:each(o,[&](int i){return absolute(a[i]);});break;
    case D3DSIO_SGN:each(o,[&](int i){return _mm_sub_ps(_mm_and_ps(_mm_cmpgt_ps(a[i],_mm_setzero_ps()),one),
                                                      _mm_and_ps(_mm_cmplt_ps(a[i],_mm_setzero_ps()),one));});break;
    case D3DSIO_CRS:each(o,[&](int i){
        auto p=[](V v){return _mm_shuffle_ps(v,v,_MM_SHUFFLE(3,0,2,1));};
        return p(_mm_sub_ps(_mm_mul_ps(a[i],p(b[i])),_mm_mul_ps(p(a[i]),b[i])));});break;
    case D3DSIO_NRM:each(o,[&](int i){
        const float d=_mm_cvtss_f32(dot3(a[i],a[i]));
        return d>0?_mm_mul_ps(a[i],set(1/std::sqrt(d))):_mm_setzero_ps();});break;
    case D3DSIO_RCP:scalar(o,a,[](float x){return x!=0?1/x:3.4e38f;});break;
    case D3DSIO_RSQ:scalar(o,a,[](float x){x=std::fabs(x);return x>0?1/std::sqrt(x):3.4e38f;});break;
    case D3DSIO_EXP:case D3DSIO_EXPP:scalar(o,a,[](float x){return std::exp2(x);});break;
    case D3DSIO_LOG:case D3DSIO_LOGP:scalar(o,a,[](float x){x=std::fabs(x);return x>0?std::log2(x):-3.4e38f;});break;
    case D3DSIO_POW:each(o,[&](int i){return set(std::pow(std::fabs(_mm_cvtss_f32(a[i])),_mm_cvtss_f32(b[i])));});break;
    case D3DSIO_SINCOS:each(o,[&](int i){const float x=_mm_cvtss_f32(a[i]);return set(std::cos(x),std::sin(x),0,0);});break;
    case D3DSIO_DST:each(o,[&](int i){return set(1,part(a[i],1)*part(b[i],1),part(a[i],2),part(b[i],3));});break;
    case D3DSIO_LIT:each(o,[&](int i){
        const float x=part(a[i],0),y=part(a[i],1),w=std::clamp(part(a[i],3),-127.9961f,127.9961f);
        return set(1,std::max(x,0.f),x>0&&y>0?std::pow(y,w):0,1);});break;
    case D3DSIO_DSX:case D3DSIO_DSY:each(o,[&](int){return _mm_setzero_ps();});break;
    default:break;                       // CreateVertexShader and CreatePixelShader have told
    }
}
void Machine::walk(const Program& p){
    struct Round {int left,step;};
    std::vector<Round> rounds;
    std::vector<int> back;
    const int end=int(p.ops.size());
    for(int at=0,spent=0;at<end&&spent<1000000;++spent){
        const Op& o=p.ops[size_t(at)];
        switch(o.code){
        case D3DSIO_IF:case D3DSIO_IFC:at=holds(o)?at+1:o.jump+1;break;
        case D3DSIO_ELSE:at=o.jump>at?o.jump+1:at+1;break;
        case D3DSIO_ENDIF:++at;break;
        case D3DSIO_REP:case D3DSIO_LOOP:{
            const int* i=ints[o.s[o.code==D3DSIO_LOOP?1:0].index&15];
            if(i[0]<=0){at=o.jump+1;break;}
            rounds.push_back({i[0],o.code==D3DSIO_LOOP?i[2]:0});
            if(o.code==D3DSIO_LOOP)loop=i[1];
            ++at;break;
        }
        case D3DSIO_ENDREP:case D3DSIO_ENDLOOP:
            loop+=rounds.back().step;
            if(--rounds.back().left>0)at=o.jump+1;else{rounds.pop_back();++at;}
            break;
        case D3DSIO_BREAKC:case D3DSIO_BREAKP:if(!holds(o)){++at;break;}[[fallthrough]];
        case D3DSIO_BREAK:rounds.pop_back();at=o.jump+1;break;
        case D3DSIO_CALLNZ:if(!holds(o)){++at;break;}[[fallthrough]];
        case D3DSIO_CALL:if(o.jump<0)return;back.push_back(at+1);at=o.jump+1;break;
        case D3DSIO_LABEL:case D3DSIO_RET:
            if(back.empty())return;
            at=back.back();back.pop_back();break;
        default:step(o);++at;
        }
    }
}

// ---- the queue -----------------------------------------------------------------------
/** One fixed-function texture stage. */
struct Stage {
    DWORD color,                   ///< Operation for the color, `D3DTOP_*`.
        colorArg[3],               ///< Its arguments 0, 1 and 2, `D3DTA_*`. Few operations use number 0.
        alpha,                     ///< Operation for the opacity.
        alphaArg[3];               ///< Its arguments.
    bool same=false,               ///< Color and opacity are made the same way.
        textured=false,            ///< Reads the texture.
        temp=false;                ///< Writes the temporary register instead of the result.
    V constant;                    ///< The stage's own color.
};
/** The state of one or more draw calls. */
struct Draw:Lods {
    std::vector<Picture> kept;     ///< The pictures it uses. They stay alive until it is drawn.
    std::uint32_t* target=nullptr; ///< Pixels to draw into.
    int pitch=0;                   ///< Pixels of a row.
    std::uint32_t writes=0xffffffff, ///< Bits of a pixel that may change.
        force=0;                   ///< Bits that are always set: the opacity, for a target without one.
    float* depth=nullptr;          ///< Depth buffer. Null for none.
    int depthPitch=0;              ///< Values of a row.
    bool depthWrite=false;         ///< Whether the depth is written.
    DWORD depthFunc=D3DCMP_LESSEQUAL; ///< Comparison with the depth there.
    std::uint8_t* stencil=nullptr; ///< Stencil buffer, with #depthPitch or the picture's width. Null when not used.
    int stencilPitch=0;            ///< Values of a row.
    DWORD stencilFunc=D3DCMP_ALWAYS; ///< Compares #stencilRef with the value there.
    std::uint8_t stencilRef=0;     ///< The value.
    bool stencilWrite=false;       ///< A pixel that passes writes the value.
    RECT clip{};                   ///< Part of the target that may change.
    bool alphaTest=false;          ///< Whether pixels are dropped by their opacity.
    DWORD alphaFunc=D3DCMP_ALWAYS; ///< Comparison of the opacity.
    float alphaRef=0;              ///< Compared with this, 0 to 255.
    DWORD source=0,                ///< Factor for the new color, `D3DBLEND_*`.
        dest=0,                    ///< Factor for the old one.
        op=D3DBLENDOP_ADD,         ///< How the two are joined, `D3DBLENDOP_*`.
        sourceA=0,                 ///< The same as #source for the opacity.
        destA=0,                   ///< The same as #dest for the opacity.
        opA=D3DBLENDOP_ADD;        ///< The same as #op for the opacity.
    /** Ways of blending that have fast code of their own. */
    enum {
        Replace,                   ///< The new color takes the old one's place.
        Alpha,                     ///< Usual blending by opacity.
        Add,                       ///< Adds by opacity.
        Any                        ///< Any other one.
    } blend=Replace;               ///< How it blends.
    V factor;                      ///< The constant blend factor.
    DWORD fog=D3DFOG_NONE;         ///< Kind of fog, `D3DFOG_*`.
    bool fogW=false;               ///< Fog by distance and not by depth.
    float fogStart=0,              ///< Where linear fog starts.
        fogEnd=1,                  ///< Where it is full.
        fogDensity=1;              ///< Density of the other kinds.
    V fogColor;                    ///< Its color.
    std::shared_ptr<const Program> shader; ///< The pixel shader. Null for texture stages.
    std::vector<V> constants;      ///< Its constants.
    int ints[16][4]{};             ///< Its constants of whole numbers.
    BOOL bools[16]{};              ///< Its yes or no constants.
    View views[16];                ///< The samplers.
    std::vector<Stage> stages;     ///< The texture stages, without a shader.
    V textureFactor;               ///< A color that stages can use.
    bool specular=false;           ///< Whether the second color is added at the end.
    int slots=0;                   ///< How many values are spread over a triangle.
    int slot[16]{},                ///< Meaning of each, see slotOf().
        slotReg[16]{};             ///< Register where each goes.
    DWORD cull=D3DCULL_CCW;        ///< Which side is not drawn, `D3DCULL_*`.
    bool flat=false;               ///< Whether the first corner's colors count for all.
    /** Not used. Painter::at() answers instead. */
    float at(int,const View&)override{return 0;}
};
/** A value over the screen, counted from the primitive's first corner. */
struct Plane {
    V a,                           ///< Value at that corner.
        dx,                        ///< Change per pixel to the right.
        dy;                        ///< Change per pixel down.
};
/** A triangle or line that waits to be drawn. */
struct Prim {
    unsigned draw,                 ///< Its state, a place in Queue::draws.
        plane;                     ///< Its first value in Queue::planes: depth and 1/w, then the slots.
    int kind;                      ///< 0 triangle, 1 line along x, 2 line along y.
    bool affine;                   ///< Whether all corners are equally far away. Then values need no division.
    float ox,                      ///< First corner from the left, in pixels.
        oy;                        ///< First corner from the top, in pixels.
    int x0,                        ///< First column.
        x1,                        ///< Last column.
        y0,                        ///< First row.
        y1;                        ///< Last row.
    double a[3],                   ///< Edges of a triangle: a pixel is inside where `a*x+b*y+c` is above 0.
        b[3],                      ///< See #a.
        c[3];                      ///< See #a.
    bool edge[3];                  ///< Whether 0 is inside too: a top or left edge.
    float minor,                   ///< A line's place on its other axis, at the first corner.
        slope;                     ///< How that changes per pixel.
};
struct Painter;
/** Triangles that wait to be drawn, sorted into bands of rows. There is only one for the program. */
class Queue {
public:
    std::vector<std::unique_ptr<Draw>> draws; ///< States of the waiting draw calls.
    std::vector<Plane> planes;     ///< Values of the waiting triangles.
    std::vector<Prim> prims;       ///< The waiting triangles and lines.
    unsigned number=1;             ///< Counts the queues, so that a picture knows whether this one uses it.
    double seconds=0;              ///< Time spent drawing.
    unsigned long long triangles=0; ///< Triangles and lines so far.
    /** Adds a triangle to the bands it touches. `area` is its size in pixels, for the choice of threads. */
    void add(const Prim& p,double area){
        const auto at=unsigned(prims.size());
        prims.push_back(p);++triangles;work+=area;
        for(int b=p.y0/Rows;b<=p.y1/Rows;++b){
            if(size_t(b)>=bands.size())bands.resize(size_t(b)+1);
            bands[size_t(b)].push_back(at);
        }
    }
    /** Draws all that waits. Large amounts are shared between threads. */
    void flush();
    /** Ends the threads. */
    void stop();
    std::vector<std::vector<unsigned>> bands; ///< For each band of rows its triangles, in their order.
    std::atomic<int> next{0};      ///< The next band that nobody has taken.
private:
    double work=0;                 ///< Size of all that waits, in pixels.
    std::vector<std::thread> threads; ///< The helping threads, up to seven.
    std::mutex mutex;              ///< Guards what follows.
    std::condition_variable wake,  ///< Tells the threads that there is work.
        done;                      ///< Tells that all are finished.
    unsigned round=0;              ///< Counts the calls for work.
    int busy=0;                    ///< Threads that are not finished.
    bool ending=false;             ///< Tells the threads to end.
    /** Starts the threads. */
    void start();
};

/** Draws bands of rows. Each thread has its own. */
struct Painter:Lods {
    Queue& q;                      ///< The queue it draws.
    Machine m;                     ///< Runs the pixel shaders.
    V w[N],                        ///< For each pixel its distance, 1 over 1/w.
        colors[N];                 ///< For each pixel its color.
    // For the level of detail: the primitive and the middle of the row being drawn.
    const Draw* d=nullptr;         ///< State of the primitive that is being drawn.
    const Prim* p=nullptr;         ///< The primitive that is being drawn.
    float midX=0,                  ///< Middle of the row being drawn, from the first corner.
        midY=0;                    ///< The same from top to bottom.
    /** Makes a painter for a queue. */
    explicit Painter(Queue& queue):q(queue){}

    /** The level for a texture coordinate in a register, in the middle of the row being drawn. 0 if it is none. */
    float at(int reg,const View& view)override{
        for(int s=0;s<d->slots;++s)if(d->slotReg[s]==reg){
            const Plane* all_=&q.planes[p->plane];
            const Plane& c=all_[1+s];
            if(p->affine)return lodOf(part(c.dx,0),part(c.dx,1),part(c.dy,0),part(c.dy,1),view);
            const Plane& z=all_[0];
            const V x=set(midX),y=set(midY);
            auto value=[&](const Plane& k){return _mm_add_ps(k.a,_mm_add_ps(_mm_mul_ps(k.dx,x),_mm_mul_ps(k.dy,y)));};
            const V over=set(1/part(value(z),1));
            const V uv=_mm_mul_ps(value(c),over);
            const V ux=_mm_mul_ps(_mm_sub_ps(c.dx,_mm_mul_ps(uv,all<1>(z.dx))),over);
            const V uy=_mm_mul_ps(_mm_sub_ps(c.dy,_mm_mul_ps(uv,all<1>(z.dy))),over);
            return lodOf(part(ux,0),part(ux,1),part(uy,0),part(uy,1),view);
        }
        return 0;
    }
    /** Draws all triangles of one band. */
    void band(int b){
        for(unsigned i:q.bands[size_t(b)]){
            p=&q.prims[i];d=q.draws[p->draw].get();
            const int top=std::max(p->y0,b*Rows),bottom=std::min(p->y1,b*Rows+Rows-1);
            if(p->kind==0)triangle(top,bottom);
            else if(p->kind==1)across(top,bottom);
            else for(int y=top;y<=bottom;++y){
                const int x=int(std::floor(p->minor+p->slope*(float(y)-p->oy)+.5f));
                if(x>=d->clip.left&&x<d->clip.right)row(y,x,x+1);
            }
        }
    }
private:
    /** Draws the rows of a triangle. */
    void triangle(int top,int bottom){
        for(int y=top;y<=bottom;++y){
            double left=p->x0,right=p->x1;
            for(int e=0;e<3;++e){        // inside is a*x+b*y+c>0, or 0 on a top or left edge
                const double rest=-(p->b[e]*y+p->c[e]),a=p->a[e];
                if(a==0){if(p->edge[e]?rest>0:rest>=0)right=-1e9;}
                else if(a>0)left=std::max(left,p->edge[e]?std::ceil(rest/a):std::floor(rest/a)+1);
                else right=std::min(right,p->edge[e]?std::floor(rest/a):std::ceil(rest/a)-1);
            }
            if(left<=right)row(y,int(left),int(right)+1);
        }
    }
    /** Draws a line that is wider than high, in runs of pixels in the same row. */
    void across(int top,int bottom){
        int from=p->x0,old=-1;
        for(int x=p->x0;x<=p->x1+1;++x){
            const int y=x>p->x1?-1:int(std::floor(p->minor+p->slope*(float(x)-p->ox)+.5f));
            if(y==old)continue;
            if(old>=top&&old<=bottom)row(old,from,x);
            from=x;old=y;
        }
    }
    /** Draws the pixels `x0` to before `x1` of a row, N at a time. */
    void row(int y,int x0,int x1){for(;x0<x1;x0+=N)piece(y,x0,std::min(N,x1-x0));}
    /** Draws up to 32 pixels: depth, values, color, dropped pixels, fog, blending. */
    void piece(int y,int x,int n){
        const float fx=float(x)-p->ox,fy=float(y)-p->oy;
        const Plane* plane=&q.planes[p->plane];
        auto start=[&](const Plane& k){return _mm_add_ps(k.a,_mm_add_ps(_mm_mul_ps(k.dx,set(fx)),_mm_mul_ps(k.dy,set(fy))));};
        const V zw=start(plane[0]);
        const float z0=part(zw,0),zx=part(plane[0].dx,0),r0=part(zw,1),rx=part(plane[0].dx,1);
        unsigned live=n==32?~0u:(1u<<n)-1;
        float* depths=nullptr;
        float z[N];
        const bool ownDepth=d->shader&&d->shader->depth;
        if(d->depth){
            depths=d->depth+size_t(d->depthPitch)*y+x;
            for(int i=0;i<n;++i)z[i]=std::min(std::max(z0+zx*float(i),0.f),1.f);
            if(!ownDepth){live&=test(z,depths,n);if(!live)return;}
        }
        if(!p->affine)for(int i=0;i<n;++i)w[i]=set(1/(r0+rx*float(i)));
        for(int s=0;s<d->slots;++s){
            const Plane& k=plane[1+s];
            V v=start(k);
            V* out=m.reg[d->slotReg[s]];
            for(int i=0;i<n;++i)out[i]=_mm_add_ps(v,_mm_mul_ps(k.dx,set(float(i))));
            if(!p->affine)for(int i=0;i<n;++i)out[i]=_mm_mul_ps(out[i],w[i]);
        }
        midX=fx+float(n-1)*.5f;midY=fy;
        const V* c=colors;
        if(d->shader){
            for(auto& in:d->shader->inputs)if(in.usage==99)for(int i=0;i<n;++i)
                m.reg[in.reg][i]=in.index?set(1):set(float(x+i),float(y),0,0);
            m.constants=d->constants.data();m.ints=d->ints;m.bools=d->bools;m.views=d->views;m.lods=this;
            m.run(*d->shader,n);
            live&=~m.killed;
            c=m.reg[RegOut];
            if(ownDepth&&depths){
                for(int i=0;i<n;++i)z[i]=std::clamp(part(m.reg[RegDepth][i],0),0.f,1.f);
                live&=test(z,depths,n);
            }
        }else fixed(n);
        if(d->alphaTest){
            const float ref=d->alphaRef;
            for(int i=0;i<n;++i){
                const float a=float(_mm_cvtss_si32(_mm_mul_ss(all<3>(clamp01(c[i])),_mm_set_ss(255))));
                if(!compare(d->alphaFunc,a,ref))live&=~(1u<<i);
            }
        }
        if(d->stencil){
            auto* marks=d->stencil+size_t(d->stencilPitch)*y+x;
            for(int i=0;i<n;++i)if(live>>i&1){
                if(!compare(d->stencilFunc,d->stencilRef,marks[i]))live&=~(1u<<i);
                else if(d->stencilWrite)marks[i]=d->stencilRef;
            }
        }
        if(!live)return;
        if(depths&&d->depthWrite)for(int i=0;i<n;++i)if(live>>i&1)depths[i]=z[i];
        if(d->fog!=D3DFOG_NONE){
            for(int i=0;i<n;++i){
                const float r=r0+rx*float(i),at_=d->fogW?1/r:std::clamp(z0+zx*float(i),0.f,1.f);
                float f;
                if(d->fog==D3DFOG_LINEAR)f=(d->fogEnd-at_)/(d->fogEnd-d->fogStart);
                else{f=at_*d->fogDensity;f=std::exp(-(d->fog==D3DFOG_EXP2?f*f:f));}
                f=std::clamp(f,0.f,1.f);
                const V clear=clamp01(c[i]);
                colors[i]=_mm_blend_ps(_mm_add_ps(d->fogColor,_mm_mul_ps(_mm_sub_ps(clear,d->fogColor),set(f))),clear,8);
            }
            c=colors;
        }
        put(d->target+size_t(d->pitch)*y+x,c,n,live);
    }
    /** Compares depths. Gives a bit for each pixel that stays. */
    unsigned test(const float* z,const float* old,int n){
        unsigned out=0;
        for(int i=0;i<n;++i)out|=unsigned(compare(d->depthFunc,z[i],old[i]))<<i;
        return out;
    }
    /** Writes pixels blended by `f`, which gets the new and the old color. */
    template<class F> void mix(std::uint32_t* to,const V* c,int n,unsigned live,F f){
        const std::uint32_t writes=d->writes,force=d->force;
        const V scale=set(1/255.f);
        for(int i=0;i<n;++i){
            if(!(live>>i&1))continue;
            const std::uint32_t old=to[i];
            const std::uint32_t now=pack(clamp01(f(clamp01(c[i]),_mm_mul_ps(texel(old),scale))));
            to[i]=(now&writes)|(old&~writes)|force;
        }
    }
    /** The factor for a `D3DBLEND_*`, with the new color `s` and the old one `d`. 1 for an unknown one. */
    static V weight(DWORD how,V s,V d,V factor){
        switch(how){
        case D3DBLEND_ZERO:return _mm_setzero_ps();
        case D3DBLEND_ONE:return set(1);
        case D3DBLEND_SRCCOLOR:return s;
        case D3DBLEND_INVSRCCOLOR:return _mm_sub_ps(set(1),s);
        case D3DBLEND_SRCALPHA:return all<3>(s);
        case D3DBLEND_INVSRCALPHA:return _mm_sub_ps(set(1),all<3>(s));
        case D3DBLEND_DESTALPHA:return all<3>(d);
        case D3DBLEND_INVDESTALPHA:return _mm_sub_ps(set(1),all<3>(d));
        case D3DBLEND_DESTCOLOR:return d;
        case D3DBLEND_INVDESTCOLOR:return _mm_sub_ps(set(1),d);
        case D3DBLEND_SRCALPHASAT:return _mm_blend_ps(_mm_min_ps(all<3>(s),_mm_sub_ps(set(1),all<3>(d))),set(1),8);
        case D3DBLEND_BLENDFACTOR:return factor;
        case D3DBLEND_INVBLENDFACTOR:return _mm_sub_ps(set(1),factor);
        }
        return set(1);
    }
    /** Joins new and old color with their factors. An unknown operation adds. */
    static V join(DWORD op,V s,V d,V fs,V fd){
        switch(op){
        case D3DBLENDOP_SUBTRACT:return _mm_sub_ps(_mm_mul_ps(s,fs),_mm_mul_ps(d,fd));
        case D3DBLENDOP_REVSUBTRACT:return _mm_sub_ps(_mm_mul_ps(d,fd),_mm_mul_ps(s,fs));
        case D3DBLENDOP_MIN:return _mm_min_ps(s,d);
        case D3DBLENDOP_MAX:return _mm_max_ps(s,d);
        }
        return _mm_add_ps(_mm_mul_ps(s,fs),_mm_mul_ps(d,fd));
    }
    /** Writes pixels in the way that the state asks for. */
    void put(std::uint32_t* to,const V* c,int n,unsigned live){
        switch(d->blend){
        case Draw::Replace:
            for(int i=0;i<n;++i)if(live>>i&1)to[i]=(pack(clamp01(c[i]))&d->writes)|(to[i]&~d->writes)|d->force;
            break;
        case Draw::Alpha:mix(to,c,n,live,[](V s,V o){return _mm_add_ps(o,_mm_mul_ps(_mm_sub_ps(s,o),all<3>(s)));});break;
        case Draw::Add:mix(to,c,n,live,[](V s,V o){return _mm_add_ps(o,_mm_mul_ps(s,all<3>(s)));});break;
        default:mix(to,c,n,live,[k=d](V s,V o){
            const V rgb=join(k->op,s,o,weight(k->source,s,o,k->factor),weight(k->dest,s,o,k->factor));
            const V a=join(k->opA,s,o,weight(k->sourceA,s,o,k->factor),weight(k->destA,s,o,k->factor));
            return _mm_blend_ps(rgb,a,8);});
        }
    }
    /** One operation of a texture stage, `D3DTOP_*`. The first argument for an unknown one. */
    static V combine(DWORD op,V a,V b,V c,V tex,V diffuse,V now,V factor){
        const V one=set(1);
        auto lerp=[&](V t){return _mm_add_ps(b,_mm_mul_ps(_mm_sub_ps(a,b),t));};
        switch(op){
        case D3DTOP_SELECTARG1:return a;
        case D3DTOP_SELECTARG2:return b;
        case D3DTOP_MODULATE:return _mm_mul_ps(a,b);
        case D3DTOP_MODULATE2X:return _mm_mul_ps(_mm_mul_ps(a,b),set(2));
        case D3DTOP_MODULATE4X:return _mm_mul_ps(_mm_mul_ps(a,b),set(4));
        case D3DTOP_ADD:return _mm_add_ps(a,b);
        case D3DTOP_ADDSIGNED:return _mm_sub_ps(_mm_add_ps(a,b),set(.5f));
        case D3DTOP_ADDSIGNED2X:return _mm_mul_ps(_mm_sub_ps(_mm_add_ps(a,b),set(.5f)),set(2));
        case D3DTOP_SUBTRACT:return _mm_sub_ps(a,b);
        case D3DTOP_ADDSMOOTH:return _mm_add_ps(a,_mm_mul_ps(_mm_sub_ps(one,a),b));
        case D3DTOP_BLENDDIFFUSEALPHA:return lerp(all<3>(diffuse));
        case D3DTOP_BLENDTEXTUREALPHA:return lerp(all<3>(tex));
        case D3DTOP_BLENDFACTORALPHA:return lerp(all<3>(factor));
        case D3DTOP_BLENDCURRENTALPHA:return lerp(all<3>(now));
        case D3DTOP_BLENDTEXTUREALPHAPM:return _mm_add_ps(a,_mm_mul_ps(b,_mm_sub_ps(one,all<3>(tex))));
        case D3DTOP_MODULATEALPHA_ADDCOLOR:return _mm_add_ps(a,_mm_mul_ps(all<3>(a),b));
        case D3DTOP_MODULATECOLOR_ADDALPHA:return _mm_add_ps(_mm_mul_ps(a,b),all<3>(a));
        case D3DTOP_MODULATEINVALPHA_ADDCOLOR:return _mm_add_ps(a,_mm_mul_ps(_mm_sub_ps(one,all<3>(a)),b));
        case D3DTOP_MODULATEINVCOLOR_ADDALPHA:return _mm_add_ps(_mm_mul_ps(_mm_sub_ps(one,a),b),all<3>(a));
        case D3DTOP_DOTPRODUCT3:return _mm_mul_ps(dot3(_mm_sub_ps(a,set(.5f)),_mm_sub_ps(b,set(.5f))),set(4));
        case D3DTOP_MULTIPLYADD:return _mm_add_ps(c,_mm_mul_ps(a,b));
        case D3DTOP_LERP:return _mm_add_ps(b,_mm_mul_ps(_mm_sub_ps(a,b),c));
        }
        return a;
    }
    /** Colors `n` pixels by the texture stages. */
    void fixed(int n){
        const V* diffuse=m.reg[RegIn+SlotColor];
        V tex[N],other[N];
        std::copy(diffuse,diffuse+n,colors);
        if(!d->stages.empty())std::fill(other,other+n,_mm_setzero_ps());
        for(size_t k=0;k<d->stages.size();++k){
            const Stage& s=d->stages[k];
            if(s.textured){
                const View& view=d->views[k];
                if(view.count)view.sample(m.reg[RegTex+k],n,view.wantsLod()?at(RegTex+int(k),view):0,tex);
                else std::fill(tex,tex+n,set(1));                      // no texture leaves the colour alone
            }
            if(s.same&&s.color==D3DTOP_MODULATE&&!s.temp&&s.colorArg[1]==D3DTA_TEXTURE&&(s.colorArg[2]==D3DTA_CURRENT||s.colorArg[2]==D3DTA_DIFFUSE)){
                const V* by=s.colorArg[2]==D3DTA_DIFFUSE?diffuse:colors;
                for(int i=0;i<n;++i)colors[i]=_mm_mul_ps(tex[i],by[i]);
                continue;
            }
            for(int i=0;i<n;++i){
                auto argument=[&](DWORD a){
                    V v;
                    switch(a&D3DTA_SELECTMASK){
                    case D3DTA_DIFFUSE:v=diffuse[i];break;
                    case D3DTA_CURRENT:v=colors[i];break;
                    case D3DTA_TEXTURE:v=tex[i];break;
                    case D3DTA_TFACTOR:v=d->textureFactor;break;
                    case D3DTA_SPECULAR:v=m.reg[RegIn+SlotSpecular][i];break;
                    case D3DTA_TEMP:v=other[i];break;
                    default:v=s.constant;
                    }
                    if(a&D3DTA_COMPLEMENT)v=_mm_sub_ps(set(1),v);
                    if(a&D3DTA_ALPHAREPLICATE)v=all<3>(v);
                    return v;
                };
                auto run=[&](DWORD op,const DWORD* a){
                    return combine(op,argument(a[1]),argument(a[2]),argument(a[0]),tex[i],diffuse[i],colors[i],d->textureFactor);
                };
                V v=run(s.color,s.colorArg);
                if(!s.same&&!(s.color==D3DTOP_DOTPRODUCT3))v=_mm_blend_ps(v,s.alpha==D3DTOP_DISABLE?colors[i]:run(s.alpha,s.alphaArg),8);
                (s.temp?other:colors)[i]=clamp01(v);
            }
        }
        if(d->specular)for(int i=0;i<n;++i)colors[i]=_mm_blend_ps(_mm_add_ps(colors[i],m.reg[RegIn+SlotSpecular][i]),colors[i],8);
    }
};
/** Draws bands until all are taken. Every thread runs this. */
void paintBands(Queue& q){
    _mm_setcsr(0x1f80|0x8040);           // small numbers are 0
    thread_local std::unique_ptr<Painter> painter;
    if(!painter)painter=std::make_unique<Painter>(q);
    for(int b;(b=q.next++)<int(q.bands.size());)if(!q.bands[size_t(b)].empty())painter->band(b);
}
void Queue::start(){
    const int count=std::clamp(int(std::thread::hardware_concurrency()),1,8)-1;
    for(int i=0;i<count;++i)threads.emplace_back([this]{
        unsigned seen=0;
        for(;;){
            {
                std::unique_lock lock(mutex);
                wake.wait(lock,[&]{return ending||round!=seen;});
                if(ending)return;
                seen=round;
            }
            paintBands(*this);
            std::lock_guard lock(mutex);
            if(!--busy)done.notify_one();
        }
    });
}
void Queue::stop(){
    {std::lock_guard lock(mutex);ending=true;}
    wake.notify_all();
    for(auto& t:threads)t.join();
    threads.clear();ending=false;round=0;
}
void Queue::flush(){
    static const bool blind=!variable(L"SOFT9_BLIND").empty();
    if(blind){for(auto& b:bands)b.clear();prims.clear();work=0;}
    if(prims.empty()){draws.clear();planes.clear();++number;return;}
    const auto from=std::chrono::steady_clock::now();
    next=0;
    const bool shared=work>30000;
    if(shared){
        if(threads.empty())start();
        std::lock_guard lock(mutex);
        busy=int(threads.size());++round;
        wake.notify_all();
    }
    paintBands(*this);
    if(shared){std::unique_lock lock(mutex);done.wait(lock,[&]{return !busy;});}
    for(auto& b:bands)b.clear();
    draws.clear();planes.clear();prims.clear();work=0;++number;
    seconds+=std::chrono::duration<double>(std::chrono::steady_clock::now()-from).count();
}
/** Sets rounding to the nearest, whatever the program has set, and sets it back at the end. */
struct FloatMode {
    /** The program's setting. */
    unsigned old=_mm_getcsr();
    /** Sets it. */
    FloatMode(){_mm_setcsr(0x1f80|0x8040);}
    /** Sets the program's setting again. */
    ~FloatMode(){_mm_setcsr(old);}
};
/** The only queue. It is never destroyed, because threads must not be joined while the DLL unloads. */
Queue& queue=*new Queue;

// ---- objects ---------------------------------------------------------------------------
class Device;
void addDevice(Device*);void releaseDevice(Device*);
HRESULT deviceOf(Device*,IDirect3DDevice9**);
int pinned=0;                      ///< Default-pool things that the program still holds. Reset needs 0.
/**
 * Base for all that a device makes. Counts what the program holds apart from what the device holds.
 * The device lives as long as the program holds anything of it.
 */
template<class I> class Child:public I {
    ULONG refs=1;                  ///< References of the program.
    unsigned held=0;               ///< References of the device.
public:
    Device* const device;          ///< The device that made it.
    bool pins=false;               ///< Whether it keeps the device from being reset.
    /** Starts with one reference of the program. */
    explicit Child(Device* d,bool pin=false):device(d),pins(pin){addDevice(d);if(pins)++pinned;}
    /** Called when nobody holds it any more. */
    virtual ~Child()=default;
    /** Whether it has this interface. */
    virtual bool is(REFIID id)const{return id==__uuidof(I)||id==__uuidof(IUnknown);}
    /** Gives itself for an interface that it has. */
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** out)override{
        if(!out)return E_POINTER;
        *out=nullptr;
        if(!is(id))return E_NOINTERFACE;
        *out=static_cast<I*>(this);AddRef();return S_OK;
    }
    /** The program takes a reference. */
    ULONG STDMETHODCALLTYPE AddRef()override{
        if(!refs++){addDevice(device);if(pins)++pinned;}
        return refs;
    }
    /** The program gives a reference back. */
    ULONG STDMETHODCALLTYPE Release()override{
        if(!refs){refuse("Release of an object without references");return 0;}
        const ULONG left=--refs;
        if(!left){
            Device* d=device;
            if(pins)--pinned;
            if(!held)delete this;
            releaseDevice(d);
        }
        return left;
    }
    /** The device takes a reference. */
    virtual void hold(){++held;}
    /** The device gives a reference back. */
    virtual void drop(){if(!--held&&!refs)delete this;}
    /** Gives the device with a new reference. */
    HRESULT STDMETHODCALLTYPE GetDevice(IDirect3DDevice9** out)override{return deviceOf(device,out);}
};
/** A reference that the device keeps. */
template<class T> class Held {
    T* p=nullptr;                  ///< The object, or null.
public:
    /** Holds nothing. */
    Held()=default;
    /** Holds an object, or nothing for null. */
    Held(T* t):p(t){if(p)p->hold();}
    /** Holds the same object. */
    Held(const Held& o):Held(o.p){}
    /** Changes to the other's object. */
    Held& operator=(const Held& o){if(o.p)o.p->hold();T* old=p;p=o.p;if(old)old->drop();return *this;}
    /** Lets the object go. */
    ~Held(){if(p)p->drop();}
    /** The object, or null. */
    T* get()const{return p;}
    /** The object. */
    T* operator->()const{return p;}
    /** Whether there is one. */
    explicit operator bool()const{return p!=nullptr;}
};
/** Gives an object to the program with a new reference. Null is given as null. */
template<class T,class I> HRESULT give(T* t,I** out){
    if(!out)return D3DERR_INVALIDCALL;
    *out=t;
    if(t)t->AddRef();
    return D3D_OK;
}
/** Base for textures, surfaces and buffers. */
template<class I> class Resource:public Child<I> {
    DWORD priority=0;              ///< Kept for the program. Nothing else uses it.
    std::vector<std::pair<GUID,std::vector<char>>> marks; ///< What SetPrivateData() keeps.
public:
    using Child<I>::Child;
    /** Whether it has this interface. */
    bool is(REFIID id)const override{return id==__uuidof(IDirect3DResource9)||Child<I>::is(id);}
    /** Keeps bytes of the program. Objects in the place of bytes are not supported. */
    HRESULT STDMETHODCALLTYPE SetPrivateData(REFGUID id,const void* data,DWORD size,DWORD flags)override{
        if(flags||!data)return refuse("SetPrivateData");
        FreePrivateData(id);
        marks.push_back({id,{static_cast<const char*>(data),static_cast<const char*>(data)+size}});
        return D3D_OK;
    }
    /** Gives them back. */
    HRESULT STDMETHODCALLTYPE GetPrivateData(REFGUID id,void* data,DWORD* size)override{
        for(auto& [key,bytes]:marks)if(IsEqualGUID(key,id)){
            const DWORD room=*size;
            *size=DWORD(bytes.size());
            if(!data)return D3D_OK;
            if(room<bytes.size())return D3DERR_MOREDATA;
            memcpy(data,bytes.data(),bytes.size());
            return D3D_OK;
        }
        return D3DERR_NOTFOUND;
    }
    /** Forgets them. */
    HRESULT STDMETHODCALLTYPE FreePrivateData(REFGUID id)override{
        return std::erase_if(marks,[&](auto& m){return IsEqualGUID(m.first,id);})?D3D_OK:D3DERR_NOTFOUND;
    }
    /** Remembers the priority and gives the old one. */
    DWORD STDMETHODCALLTYPE SetPriority(DWORD p)override{return std::exchange(priority,p);}
    /** The priority. */
    DWORD STDMETHODCALLTYPE GetPriority()override{return priority;}
    /** Does nothing. */
    void STDMETHODCALLTYPE PreLoad()override{}
};
/** A surface: a target, a depth buffer or a level of a texture. */
class Surface final:public Resource<IDirect3DSurface9> {
    HDC dc=nullptr;                ///< Drawing context that the program holds. Null for none.
    HBITMAP bitmap=nullptr;        ///< Its bitmap.
    HGDIOBJ before=nullptr;        ///< What the context had before.
    std::uint32_t* shown=nullptr;  ///< Pixels of the bitmap.
public:
    Picture image;                 ///< The picture.
    DWORD usage;                   ///< What the program asked for, `D3DUSAGE_*`.
    D3DPOOL pool;                  ///< Where the program wanted it.
    bool lockable;                 ///< Whether it can be locked.
    Resource<IDirect3DTexture9>* parent; ///< The texture that counts for its levels. Null for a surface of its own.
    bool locked=false;             ///< Whether the program has it locked.
    /** Makes a surface of a picture. */
    Surface(Device* d,Picture i,DWORD u,D3DPOOL p,bool canLock,Resource<IDirect3DTexture9>* owner=nullptr)
        :Resource(d,!owner&&p==D3DPOOL_DEFAULT),image(std::move(i)),usage(u),pool(p),lockable(canLock),parent(owner){}
    /** Counts for the texture, if it is a level. */
    ULONG STDMETHODCALLTYPE AddRef()override{return parent?parent->AddRef():Resource::AddRef();}
    /** Counts for the texture, if it is a level. */
    ULONG STDMETHODCALLTYPE Release()override{return parent?parent->Release():Resource::Release();}
    /** Counts for the texture, if it is a level. */
    void hold()override{if(parent)parent->hold();else Resource::hold();}
    /** Counts for the texture, if it is a level. */
    void drop()override{if(parent)parent->drop();else Resource::drop();}
    /** Is a surface. */
    D3DRESOURCETYPE STDMETHODCALLTYPE GetType()override{return D3DRTYPE_SURFACE;}
    /** Gives the texture of a level. A surface of its own has none here. */
    HRESULT STDMETHODCALLTYPE GetContainer(REFIID id,void** out)override{
        if(parent)return parent->QueryInterface(id,out);
        return lacking("GetContainer of a plain surface");
    }
    /** Tells size, format and use. */
    HRESULT STDMETHODCALLTYPE GetDesc(D3DSURFACE_DESC* d)override{
        if(!d)return D3DERR_INVALIDCALL;
        *d={image->format,D3DRTYPE_SURFACE,usage,pool,D3DMULTISAMPLE_NONE,0,image->width,image->height};
        return D3D_OK;
    }
    /** Gives the memory, after drawing what waits for it. */
    HRESULT STDMETHODCALLTYPE LockRect(D3DLOCKED_RECT* out,const RECT* r,DWORD flags)override{
        if(!out)return D3DERR_INVALIDCALL;
        *out={};
        if(!lockable)return refuse("LockRect of a default-pool picture that cannot be locked");
        if(locked)return refuse("LockRect of a locked surface");
        const RECT whole{0,0,LONG(image->width),LONG(image->height)};
        if(r&&(empty(*r)||r->left<0||r->top<0||r->right>whole.right||r->bottom>whole.bottom))return refuse("LockRect outside the surface");
        settle();
        locked=true;
        out->Pitch=int(image->pitch);
        out->pBits=image->bytes()+(r?size_t(r->top)*image->pitch+size_t(r->left)*sizeOf(image->format):0);
        return D3D_OK;
    }
    /** Takes the changed memory over. */
    HRESULT STDMETHODCALLTYPE UnlockRect()override{
        if(!locked)return refuse("UnlockRect without LockRect");
        locked=false;image->changed();return D3D_OK;
    }
    /** Gives a drawing context with a copy of the picture. */
    HRESULT STDMETHODCALLTYPE GetDC(HDC* out)override{
        if(!out||dc||locked||!image->wide()||image->pitch!=image->width*4)return refuse("GetDC");
        settle();
        BITMAPINFO info{};
        info.bmiHeader={sizeof info.bmiHeader,LONG(image->width),-LONG(image->height),1,32,BI_RGB};
        void* bits=nullptr;
        dc=CreateCompatibleDC(nullptr);
        bitmap=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&bits,nullptr,0);
        if(!bitmap){DeleteDC(dc);dc=nullptr;return D3DERR_INVALIDCALL;}
        before=SelectObject(dc,bitmap);
        shown=static_cast<std::uint32_t*>(bits);
        std::copy(image->raw.begin(),image->raw.end(),shown);
        *out=dc;return D3D_OK;
    }
    /** Copies the context's picture back. */
    HRESULT STDMETHODCALLTYPE ReleaseDC(HDC h)override{
        if(!dc||h!=dc)return refuse("ReleaseDC");
        GdiFlush();
        std::copy(shown,shown+image->raw.size(),image->raw.begin());
        if(image->opaque())for(auto& p:image->raw)p|=0xff000000;
        SelectObject(dc,before);DeleteObject(bitmap);DeleteDC(dc);
        dc=nullptr;return D3D_OK;
    }
    /** Draws what waits, if it uses this picture. */
    void settle(){if(image->queued==queue.number){FloatMode mode;queue.flush();}}
};
/** A texture. */
class Texture final:public Resource<IDirect3DTexture9> {
    std::vector<std::unique_ptr<Surface>> levels; ///< Its levels.
    DWORD lod=0;                   ///< First level that is used.
public:
    /** Makes all levels, each half as large as the one before. */
    Texture(Device* d,UINT w,UINT h,UINT count,DWORD usage,D3DFORMAT f,D3DPOOL pool):Resource(d,pool==D3DPOOL_DEFAULT){
        const bool lockable=pool!=D3DPOOL_DEFAULT||(usage&D3DUSAGE_DYNAMIC);
        static const UINT most=UINT(std::max(4,_wtoi(variable(L"SOFT9_PAD").c_str())))&~3u;
        const UINT pad=usage&D3DUSAGE_DYNAMIC?most:4;
        if(w*sizeOf(f)%pad)note("rows are filled up to a multiple of %u bytes",pad);
        for(UINT i=0;i<count;++i){
            levels.push_back(std::make_unique<Surface>(d,std::make_shared<Image>(w,h,f,pad),usage,pool,lockable,this));
            releaseDevice(d);            // the texture counts, not its levels
            w=std::max(1u,w/2);h=std::max(1u,h/2);
        }
    }
    /** Whether it has this interface. */
    bool is(REFIID id)const override{return id==__uuidof(IDirect3DBaseTexture9)||Resource::is(id);}
    /** A level, or null. */
    Surface* level(UINT i)const{return i<levels.size()?levels[i].get():nullptr;}
    /** First level that is used. */
    UINT first()const{return lod;}
    /** Is a texture. */
    D3DRESOURCETYPE STDMETHODCALLTYPE GetType()override{return D3DRTYPE_TEXTURE;}
    /** Sets the first level and gives the old one. */
    DWORD STDMETHODCALLTYPE SetLOD(DWORD v)override{return std::exchange(lod,std::min(v,DWORD(levels.size()-1)));}
    /** First level that is used. */
    DWORD STDMETHODCALLTYPE GetLOD()override{return lod;}
    /** Number of levels. */
    DWORD STDMETHODCALLTYPE GetLevelCount()override{return DWORD(levels.size());}
    /** Does nothing. */
    HRESULT STDMETHODCALLTYPE SetAutoGenFilterType(D3DTEXTUREFILTERTYPE)override{return D3D_OK;}
    /** Always linear. */
    D3DTEXTUREFILTERTYPE STDMETHODCALLTYPE GetAutoGenFilterType()override{return D3DTEXF_LINEAR;}
    /** Not supported. */
    void STDMETHODCALLTYPE GenerateMipSubLevels()override{lacking("GenerateMipSubLevels");}
    /** Tells about a level. */
    HRESULT STDMETHODCALLTYPE GetLevelDesc(UINT i,D3DSURFACE_DESC* d)override{return level(i)?level(i)->GetDesc(d):D3DERR_INVALIDCALL;}
    /** Gives a level. */
    HRESULT STDMETHODCALLTYPE GetSurfaceLevel(UINT i,IDirect3DSurface9** out)override{return level(i)?give(level(i),out):D3DERR_INVALIDCALL;}
    /** Locks a level. */
    HRESULT STDMETHODCALLTYPE LockRect(UINT i,D3DLOCKED_RECT* o,const RECT* r,DWORD f)override{return level(i)?level(i)->LockRect(o,r,f):D3DERR_INVALIDCALL;}
    /** Unlocks a level. */
    HRESULT STDMETHODCALLTYPE UnlockRect(UINT i)override{return level(i)?level(i)->UnlockRect():D3DERR_INVALIDCALL;}
    /** Does nothing. Nothing is copied to a graphics card. */
    HRESULT STDMETHODCALLTYPE AddDirtyRect(const RECT*)override{return D3D_OK;}
};
/** A vertex or index buffer. Draw calls read it at once, so a lock never waits. */
template<class I,class Desc,D3DRESOURCETYPE Type> class Buffer final:public Resource<I> {
    int locks=0;                   ///< How often it is locked.
public:
    Bytes data;                    ///< The contents.
    Desc desc;                     ///< What the program asked for.
    /** Makes a buffer filled with 0. */
    Buffer(Device* d,const Desc& s):Resource<I>(d,s.Pool==D3DPOOL_DEFAULT),data(s.Size),desc(s){}
    /** Is this kind of buffer. */
    D3DRESOURCETYPE STDMETHODCALLTYPE GetType()override{return Type;}
    /** Gives the memory from a place on. */
    HRESULT STDMETHODCALLTYPE Lock(UINT at,UINT size,void** out,DWORD)override{
        if(!out)return D3DERR_INVALIDCALL;
        *out=nullptr;
        if(at>data.size()||size>data.size()-at)return refuse("Lock outside a buffer");
        ++locks;*out=data.data()+at;return D3D_OK;
    }
    /** Ends a lock. */
    HRESULT STDMETHODCALLTYPE Unlock()override{
        if(!locks)return refuse("Unlock without Lock");
        --locks;return D3D_OK;
    }
    /** Tells what the program asked for. */
    HRESULT STDMETHODCALLTYPE GetDesc(Desc* d)override{if(!d)return D3DERR_INVALIDCALL;*d=desc;return D3D_OK;}
};
/** A vertex buffer. */
using VertexBuffer=Buffer<IDirect3DVertexBuffer9,D3DVERTEXBUFFER_DESC,D3DRTYPE_VERTEXBUFFER>;
/** An index buffer. */
using IndexBuffer=Buffer<IDirect3DIndexBuffer9,D3DINDEXBUFFER_DESC,D3DRTYPE_INDEXBUFFER>;
/** A vertex layout. */
class Declaration final:public Child<IDirect3DVertexDeclaration9> {
public:
    std::vector<D3DVERTEXELEMENT9> parts; ///< Its elements, without the end mark.
    DWORD fvf;                     ///< The code it was made from. 0 for none.
    /** Makes a layout. */
    Declaration(Device* d,std::vector<D3DVERTEXELEMENT9> p,DWORD f=0):Child(d),parts(std::move(p)),fvf(f){}
    /** Gives the elements with an end mark, or only their number. */
    HRESULT STDMETHODCALLTYPE GetDeclaration(D3DVERTEXELEMENT9* out,UINT* count)override{
        if(!count)return D3DERR_INVALIDCALL;
        *count=UINT(parts.size())+1;
        if(out){std::copy(parts.begin(),parts.end(),out);out[parts.size()]=D3DDECL_END();}
        return D3D_OK;
    }
};
/** A vertex or pixel shader. */
template<class I> class Shader final:public Child<I> {
public:
    std::shared_ptr<const Program> program; ///< What it does.
    /** Makes a shader of a program. */
    Shader(Device* d,std::shared_ptr<const Program> p):Child<I>(d),program(std::move(p)){}
    /** Gives the code, or only its size. */
    HRESULT STDMETHODCALLTYPE GetFunction(void* out,UINT* size)override{
        if(!size)return D3DERR_INVALIDCALL;
        const UINT bytes=UINT(program->code.size()*4);
        if(out)memcpy(out,program->code.data(),std::min(*size,bytes));
        *size=bytes;return D3D_OK;
    }
};
using VertexShader=Shader<IDirect3DVertexShader9>; ///< A vertex shader.
using PixelShader=Shader<IDirect3DPixelShader9>; ///< A pixel shader.
/** A question whether all is drawn. The answer is always yes. */
class Query final:public Child<IDirect3DQuery9> {
    D3DQUERYTYPE type;             ///< Its kind.
    int late=0;                    ///< So many times it still answers no.
public:
    /** Makes a query. */
    Query(Device* d,D3DQUERYTYPE t):Child(d),type(t){}
    /** Its kind. */
    D3DQUERYTYPE STDMETHODCALLTYPE GetType()override{return type;}
    /** Size of the answer. */
    DWORD STDMETHODCALLTYPE GetDataSize()override{return sizeof(BOOL);}
    /** Only counts for `SOFT9_LATE`. */
    HRESULT STDMETHODCALLTYPE Issue(DWORD)override{
        static const int times=_wtoi(variable(L"SOFT9_LATE").c_str());
        late=times;return D3D_OK;
    }
    /** Answers yes, but for `SOFT9_LATE`. */
    HRESULT STDMETHODCALLTYPE GetData(void* out,DWORD size,DWORD)override{
        if(late>0){--late;return S_FALSE;}
        if(out&&size>=sizeof(BOOL))*static_cast<BOOL*>(out)=TRUE;
        return S_OK;
    }
};

// ---- the device's state ------------------------------------------------------------------
/** Everything that the program can set on a device. A new one has Direct3D's starting values. */
struct State {
    /** A stream of vertices. */
    struct Stream {
        Held<VertexBuffer> buffer; ///< Its buffer.
        UINT offset=0,             ///< Where it starts, in bytes.
            stride=0;              ///< Bytes of a vertex.
    };
    DWORD render[256]{},           ///< Render states, `D3DRS_*`.
        sampler[21][16]{},         ///< Sampler states, `D3DSAMP_*`, in the order of samplerAt().
        stage[8][33]{};            ///< Texture stage states, `D3DTSS_*`.
    Held<Texture> textures[21];    ///< 16 pixel samplers, the displacement map, 4 vertex samplers.
    Stream streams[16];            ///< The streams.
    UINT freq[16];                 ///< How often each is used, for many copies of a model.
    Held<IndexBuffer> indices;     ///< The indices.
    Held<Declaration> declaration; ///< The vertex layout.
    Held<VertexShader> vs;         ///< Vertex shader. None for fixed function.
    Held<PixelShader> ps;          ///< Pixel shader. None for texture stages.
    V vsConstants[256]{},          ///< Constants of vertex shaders.
        psConstants[224]{};        ///< Constants of pixel shaders.
    int vsInts[16][4]{},           ///< Their whole numbers.
        psInts[16][4]{};           ///< The same for pixel shaders.
    BOOL vsBools[16]{},            ///< Their yes or no values.
        psBools[16]{};             ///< The same for pixel shaders.
    D3DMATRIX transforms[14];      ///< View, projection, 8 textures, 4 worlds.
    D3DVIEWPORT9 viewport{};       ///< Part of the target that is drawn into.
    RECT scissor{};                ///< Further limit, if it is switched on.
    D3DMATERIAL9 material{{1,1,1,1}}; ///< Material for lighting.

    /** Place of a sampler in #sampler and #textures. -1 for an unknown one. */
    static int samplerAt(DWORD i){return i<16?int(i):i>=D3DDMAPSAMPLER&&i<=D3DVERTEXTEXTURESAMPLER3?int(i-D3DDMAPSAMPLER)+16:-1;}
    /** Place of a matrix in #transforms. -1 for an unknown one. */
    static int transformAt(DWORD t){
        return t==D3DTS_VIEW?0:t==D3DTS_PROJECTION?1:t>=D3DTS_TEXTURE0&&t<=D3DTS_TEXTURE7?int(t-D3DTS_TEXTURE0)+2:t>=256&&t<260?int(t-256)+10:-1;
    }
    /** Sets the starting values. */
    State(){
        const DWORD one=std::bit_cast<DWORD>(1.f);
        const std::pair<DWORD,DWORD> start[]={{D3DRS_ZENABLE,1},{D3DRS_FILLMODE,D3DFILL_SOLID},{D3DRS_SHADEMODE,D3DSHADE_GOURAUD},
            {D3DRS_ZWRITEENABLE,1},{D3DRS_LASTPIXEL,1},{D3DRS_SRCBLEND,D3DBLEND_ONE},{D3DRS_DESTBLEND,D3DBLEND_ZERO},{D3DRS_CULLMODE,D3DCULL_CCW},
            {D3DRS_ZFUNC,D3DCMP_LESSEQUAL},{D3DRS_ALPHAFUNC,D3DCMP_ALWAYS},{D3DRS_FOGEND,one},{D3DRS_FOGDENSITY,one},
            {D3DRS_STENCILFAIL,1},{D3DRS_STENCILZFAIL,1},{D3DRS_STENCILPASS,1},{D3DRS_STENCILFUNC,8},{D3DRS_STENCILMASK,~0u},{D3DRS_STENCILWRITEMASK,~0u},
            {D3DRS_TEXTUREFACTOR,~0u},{D3DRS_CLIPPING,1},{D3DRS_LIGHTING,1},{D3DRS_COLORVERTEX,1},{D3DRS_LOCALVIEWER,1},
            {D3DRS_DIFFUSEMATERIALSOURCE,D3DMCS_COLOR1},{D3DRS_SPECULARMATERIALSOURCE,D3DMCS_COLOR2},{D3DRS_POINTSIZE,one},{D3DRS_POINTSIZE_MIN,one},
            {D3DRS_POINTSCALE_A,one},{D3DRS_MULTISAMPLEANTIALIAS,1},{D3DRS_MULTISAMPLEMASK,~0u},{D3DRS_PATCHEDGESTYLE,0},
            {D3DRS_POINTSIZE_MAX,std::bit_cast<DWORD>(64.f)},{D3DRS_COLORWRITEENABLE,15},{D3DRS_BLENDOP,D3DBLENDOP_ADD},{D3DRS_POSITIONDEGREE,3},
            {D3DRS_NORMALDEGREE,1},{D3DRS_MINTESSELLATIONLEVEL,one},{D3DRS_MAXTESSELLATIONLEVEL,one},{D3DRS_CCW_STENCILFAIL,1},
            {D3DRS_CCW_STENCILZFAIL,1},{D3DRS_CCW_STENCILPASS,1},{D3DRS_CCW_STENCILFUNC,8},{D3DRS_COLORWRITEENABLE1,15},{D3DRS_COLORWRITEENABLE2,15},
            {D3DRS_COLORWRITEENABLE3,15},{D3DRS_BLENDFACTOR,~0u},{D3DRS_SRCBLENDALPHA,D3DBLEND_ONE},{D3DRS_DESTBLENDALPHA,D3DBLEND_ZERO},
            {D3DRS_BLENDOPALPHA,D3DBLENDOP_ADD}};
        for(auto [s,v]:start)render[s]=v;
        for(auto& s:sampler){
            s[D3DSAMP_ADDRESSU]=s[D3DSAMP_ADDRESSV]=s[D3DSAMP_ADDRESSW]=D3DTADDRESS_WRAP;
            s[D3DSAMP_MAGFILTER]=s[D3DSAMP_MINFILTER]=D3DTEXF_POINT;s[D3DSAMP_MAXANISOTROPY]=1;
        }
        for(DWORD i=0;i<8;++i){
            auto& s=stage[i];
            s[D3DTSS_COLOROP]=i?D3DTOP_DISABLE:D3DTOP_MODULATE;s[D3DTSS_ALPHAOP]=i?D3DTOP_DISABLE:D3DTOP_SELECTARG1;
            s[D3DTSS_COLORARG1]=s[D3DTSS_ALPHAARG1]=D3DTA_TEXTURE;s[D3DTSS_COLORARG2]=s[D3DTSS_ALPHAARG2]=D3DTA_CURRENT;
            s[D3DTSS_COLORARG0]=s[D3DTSS_ALPHAARG0]=s[D3DTSS_RESULTARG]=D3DTA_CURRENT;s[D3DTSS_TEXCOORDINDEX]=i;
        }
        for(auto& f:freq)f=1;
        for(auto& m:transforms)m=identity();
    }
};
/** Saved state. It always holds everything. */
class Block final:public Child<IDirect3DStateBlock9> {
public:
    State state;                   ///< What was saved.
    /** Saves the state given. */
    Block(Device* d,const State& s):Child(d,true),state(s){}
    /** Saves the device's present state. */
    HRESULT STDMETHODCALLTYPE Capture()override;
    /** Sets the saved state on the device. */
    HRESULT STDMETHODCALLTYPE Apply()override;
};
/** The vertex elements for an FVF code. */
std::vector<D3DVERTEXELEMENT9> partsOf(DWORD fvf){
    std::vector<D3DVERTEXELEMENT9> out;
    WORD at=0;
    auto add=[&](D3DDECLTYPE type,int bytes,D3DDECLUSAGE usage,int index=0){
        out.push_back({0,at,BYTE(type),0,BYTE(usage),BYTE(index)});at=WORD(at+bytes);
    };
    switch(fvf&D3DFVF_POSITION_MASK){
    case D3DFVF_XYZ:add(D3DDECLTYPE_FLOAT3,12,D3DDECLUSAGE_POSITION);break;
    case D3DFVF_XYZW:add(D3DDECLTYPE_FLOAT4,16,D3DDECLUSAGE_POSITION);break;
    case D3DFVF_XYZRHW:add(D3DDECLTYPE_FLOAT4,16,D3DDECLUSAGE_POSITIONT);break;
    case D3DFVF_XYZB1:if(fvf&D3DFVF_LASTBETA_UBYTE4){add(D3DDECLTYPE_FLOAT3,12,D3DDECLUSAGE_POSITION);add(D3DDECLTYPE_UBYTE4,4,D3DDECLUSAGE_BLENDINDICES);break;}lacking("FVF with blend weights");break;
    case 0:break;
    default:lacking("FVF with blend weights");
    }
    if(fvf&D3DFVF_NORMAL)add(D3DDECLTYPE_FLOAT3,12,D3DDECLUSAGE_NORMAL);
    if(fvf&D3DFVF_PSIZE)add(D3DDECLTYPE_FLOAT1,4,D3DDECLUSAGE_PSIZE);
    if(fvf&D3DFVF_DIFFUSE)add(D3DDECLTYPE_D3DCOLOR,4,D3DDECLUSAGE_COLOR);
    if(fvf&D3DFVF_SPECULAR)add(D3DDECLTYPE_D3DCOLOR,4,D3DDECLUSAGE_COLOR,1);
    for(int i=0;i<int((fvf&D3DFVF_TEXCOUNT_MASK)>>D3DFVF_TEXCOUNT_SHIFT);++i){
        static constexpr int sizes[]={2,3,4,1};
        const int n=sizes[fvf>>(16+2*i)&3];
        add(D3DDECLTYPE(D3DDECLTYPE_FLOAT1+n-1),4*n,D3DDECLUSAGE_TEXCOORD,i);
    }
    return out;
}
/** Reads a vertex element. Missing parts are 0, the last one 1. */
V element(const std::uint8_t* p,int type){
    float f[4]={0,0,0,1};
    std::int16_t s[4]{};
    switch(type){
    case D3DDECLTYPE_FLOAT1:case D3DDECLTYPE_FLOAT2:case D3DDECLTYPE_FLOAT3:case D3DDECLTYPE_FLOAT4:memcpy(f,p,size_t(type+1)*4);break;
    case D3DDECLTYPE_D3DCOLOR:{D3DCOLOR c;memcpy(&c,p,4);return color(c);}
    case D3DDECLTYPE_UBYTE4:for(int i=0;i<4;++i)f[i]=p[i];break;
    case D3DDECLTYPE_UBYTE4N:for(int i=0;i<4;++i)f[i]=p[i]/255.f;break;
    case D3DDECLTYPE_SHORT2:memcpy(s,p,4);f[0]=s[0];f[1]=s[1];break;
    case D3DDECLTYPE_SHORT4:memcpy(s,p,8);for(int i=0;i<4;++i)f[i]=s[i];break;
    case D3DDECLTYPE_SHORT2N:memcpy(s,p,4);f[0]=s[0]/32767.f;f[1]=s[1]/32767.f;break;
    case D3DDECLTYPE_SHORT4N:memcpy(s,p,8);for(int i=0;i<4;++i)f[i]=s[i]/32767.f;break;
    default:note("not supported: vertex element type %d",type);
    }
    return _mm_loadu_ps(f);
}
/** Bytes of a vertex element. 0 for an unknown type. */
int sizeOfElement(int type){
    static constexpr int sizes[]={4,8,12,16,4,4,4,8,4,4,8,4,8,4,4,4,8};
    return type<17?sizes[type]:0;
}

// ---- the device ----------------------------------------------------------------------------
/** What the device claims to be able to do. */
D3DCAPS9 capabilities(){
    D3DCAPS9 c{};
    c.DeviceType=D3DDEVTYPE_HAL;
    c.Caps2=D3DCAPS2_DYNAMICTEXTURES;c.Caps3=D3DCAPS3_ALPHA_FULLSCREEN_FLIP_OR_DISCARD|D3DCAPS3_COPY_TO_VIDMEM|D3DCAPS3_COPY_TO_SYSTEMMEM;
    c.PresentationIntervals=D3DPRESENT_INTERVAL_ONE|D3DPRESENT_INTERVAL_IMMEDIATE;
    c.DevCaps=D3DDEVCAPS_EXECUTESYSTEMMEMORY|D3DDEVCAPS_TLVERTEXSYSTEMMEMORY|D3DDEVCAPS_TLVERTEXVIDEOMEMORY|D3DDEVCAPS_TEXTUREVIDEOMEMORY|
        D3DDEVCAPS_DRAWPRIMTLVERTEX|D3DDEVCAPS_DRAWPRIMITIVES2|D3DDEVCAPS_DRAWPRIMITIVES2EX|D3DDEVCAPS_HWTRANSFORMANDLIGHT|D3DDEVCAPS_HWRASTERIZATION|D3DDEVCAPS_PUREDEVICE;
    c.PrimitiveMiscCaps=D3DPMISCCAPS_MASKZ|D3DPMISCCAPS_CULLNONE|D3DPMISCCAPS_CULLCW|D3DPMISCCAPS_CULLCCW|D3DPMISCCAPS_COLORWRITEENABLE|
        D3DPMISCCAPS_CLIPTLVERTS|D3DPMISCCAPS_TSSARGTEMP|D3DPMISCCAPS_BLENDOP|D3DPMISCCAPS_SEPARATEALPHABLEND|D3DPMISCCAPS_PERSTAGECONSTANT;
    c.RasterCaps=D3DPRASTERCAPS_ZTEST|D3DPRASTERCAPS_FOGTABLE|D3DPRASTERCAPS_MIPMAPLODBIAS|D3DPRASTERCAPS_WFOG|D3DPRASTERCAPS_ZFOG|D3DPRASTERCAPS_SCISSORTEST;
    c.ZCmpCaps=c.AlphaCmpCaps=0xff;c.SrcBlendCaps=c.DestBlendCaps=0x3fff;
    c.ShadeCaps=D3DPSHADECAPS_COLORGOURAUDRGB|D3DPSHADECAPS_SPECULARGOURAUDRGB|D3DPSHADECAPS_ALPHAGOURAUDBLEND|D3DPSHADECAPS_FOGGOURAUD;
    c.TextureCaps=D3DPTEXTURECAPS_PERSPECTIVE|D3DPTEXTURECAPS_ALPHA|D3DPTEXTURECAPS_PROJECTED|D3DPTEXTURECAPS_MIPMAP;
    c.TextureFilterCaps=D3DPTFILTERCAPS_MINFPOINT|D3DPTFILTERCAPS_MINFLINEAR|D3DPTFILTERCAPS_MIPFPOINT|D3DPTFILTERCAPS_MIPFLINEAR|D3DPTFILTERCAPS_MAGFPOINT|D3DPTFILTERCAPS_MAGFLINEAR;
    c.StretchRectFilterCaps=D3DPTFILTERCAPS_MINFPOINT|D3DPTFILTERCAPS_MINFLINEAR|D3DPTFILTERCAPS_MAGFPOINT|D3DPTFILTERCAPS_MAGFLINEAR;
    c.VertexTextureFilterCaps=D3DPTFILTERCAPS_MINFPOINT|D3DPTFILTERCAPS_MAGFPOINT;
    c.TextureAddressCaps=0x3f;
    c.LineCaps=D3DLINECAPS_TEXTURE|D3DLINECAPS_ZTEST|D3DLINECAPS_BLEND|D3DLINECAPS_ALPHACMP|D3DLINECAPS_FOG;
    c.MaxTextureWidth=c.MaxTextureHeight=4096;c.MaxTextureRepeat=8192;c.MaxTextureAspectRatio=4096;c.MaxAnisotropy=1;c.MaxVertexW=1e10f;
    c.GuardBandLeft=c.GuardBandTop=-32768;c.GuardBandRight=c.GuardBandBottom=32768;
    c.FVFCaps=8|D3DFVFCAPS_PSIZE;c.TextureOpCaps=0x03feffff;
    c.MaxTextureBlendStages=c.MaxSimultaneousTextures=8;
    c.VertexProcessingCaps=D3DVTXPCAPS_MATERIALSOURCE7;c.MaxActiveLights=8;c.MaxPointSize=64;
    c.MaxPrimitiveCount=c.MaxVertexIndex=0xffffff;c.MaxStreams=16;c.MaxStreamStride=508;
    c.VertexShaderVersion=D3DVS_VERSION(3,0);c.MaxVertexShaderConst=256;c.PixelShaderVersion=D3DPS_VERSION(3,0);c.PixelShader1xMaxValue=65504;
    c.DevCaps2=D3DDEVCAPS2_STREAMOFFSET;c.NumberOfAdaptersInGroup=1;c.NumSimultaneousRTs=1;
    c.DeclTypes=D3DDTCAPS_UBYTE4|D3DDTCAPS_UBYTE4N|D3DDTCAPS_SHORT2N|D3DDTCAPS_SHORT4N;
    c.VS20Caps={D3DVS20CAPS_PREDICATION,24,32,4};c.PS20Caps={D3DPS20CAPS_ARBITRARYSWIZZLE|D3DPS20CAPS_PREDICATION,24,32,4,512};
    c.MaxVShaderInstructionsExecuted=c.MaxPShaderInstructionsExecuted=65535;
    c.MaxVertexShader30InstructionSlots=c.MaxPixelShader30InstructionSlots=32768;
    return c;
}
/** Memory that vertices come from. */
struct Feed {
    const std::uint8_t* data=nullptr; ///< First byte. Null for none.
    size_t size=0;                 ///< Bytes there.
    UINT stride=0;                 ///< Bytes of a vertex.
};
/** The device. */
class Device final:public IDirect3DDevice9Ex {
    IDirect3D9* const parent;      ///< The factory that made it.
    bool newer=false;              ///< Was made by CreateDeviceEx().
    ULONG refs=1;                  ///< References, also one for each object that the program holds.
    D3DDEVICE_CREATION_PARAMETERS made{}; ///< How the program asked for it.
    D3DPRESENT_PARAMETERS present{}; ///< Size and format of the back buffer.
    State s;                       ///< The state.
    Held<Surface> target,          ///< What is drawn into.
        depth,                     ///< Depth buffer in use, or none.
        back,                      ///< The back buffer.
        ownDepth;                  ///< The depth buffer made with it, or none.
    std::map<DWORD,Held<Declaration>> fvfs; ///< Layouts made from FVF codes, by code.
    bool scene=false,              ///< Between BeginScene and EndScene.
        dirty=true,                ///< The state has changed since the last draw call.
        dying=false;               ///< Is being destroyed.
    const Draw* current=nullptr;   ///< State of the last draw call. Only compared, never read.
    unsigned presents=0;           ///< Pictures shown.
    unsigned long long calls=0;    ///< Draw calls.
    /** When it was made, for the speed in the log. */
    std::chrono::steady_clock::time_point born=std::chrono::steady_clock::now();
    Machine* const machine=new Machine; ///< Runs the vertex shaders.

    // ---- making the state of a draw
    /** Copies the texture stages in use. */
    void stages(Draw& d){
        for(DWORD i=0;i<8;++i){
            const DWORD* t=s.stage[i];
            if(t[D3DTSS_COLOROP]==D3DTOP_DISABLE)break;
            Stage out{t[D3DTSS_COLOROP],{t[D3DTSS_COLORARG0],t[D3DTSS_COLORARG1],t[D3DTSS_COLORARG2]},
                      t[D3DTSS_ALPHAOP],{t[D3DTSS_ALPHAARG0],t[D3DTSS_ALPHAARG1],t[D3DTSS_ALPHAARG2]}};
            for(auto* list:{out.colorArg,out.alphaArg})for(int k=0;k<3;++k){
                if(!i&&(list[k]&D3DTA_SELECTMASK)==D3DTA_CURRENT)list[k]=(list[k]&~D3DTA_SELECTMASK)|D3DTA_DIFFUSE;
                if((list[k]&D3DTA_SELECTMASK)==D3DTA_TEXTURE)out.textured=true;
            }
            if((out.color>=D3DTOP_BLENDTEXTUREALPHA&&out.color<=D3DTOP_BLENDTEXTUREALPHAPM)||out.color==D3DTOP_PREMODULATE)out.textured=true;
            if(out.color==D3DTOP_PREMODULATE||out.color==D3DTOP_BUMPENVMAP||out.color==D3DTOP_BUMPENVMAPLUMINANCE)note("not supported: texture stage operation %u",unsigned(out.color));
            out.same=out.color==out.alpha&&!memcmp(out.colorArg+1,out.alphaArg+1,8)&&(out.color<D3DTOP_MULTIPLYADD||out.colorArg[0]==out.alphaArg[0]);
            out.temp=(t[D3DTSS_RESULTARG]&D3DTA_SELECTMASK)==D3DTA_TEMP;
            out.constant=color(t[D3DTSS_CONSTANT]);
            d.stages.push_back(out);
        }
    }
    /** Makes a sampler with its texture. With `d`, the texture stays alive until it is drawn. */
    void view(Draw* d,View& v,int i){
        auto* t=s.textures[i].get();
        const DWORD* p=s.sampler[i];
        if(!t)return;
        for(UINT l=t->first();l<t->GetLevelCount()&&v.count<14;++l){
            const auto& image=t->level(l)->image;
            if(t->level(l)->locked)note("drew with a locked texture");
            if(d){
                if(image.get()==target->image.get())note("sampled the render target itself");
                image->queued=queue.number;d->kept.push_back(image);
            }
            v.levels[v.count++]={image->pixels(),int(image->width),int(image->height),image->stride()};
            v.opaque=image->opaque();
        }
        v.u=p[D3DSAMP_ADDRESSU];v.v=p[D3DSAMP_ADDRESSV];
        v.mag=std::min<DWORD>(p[D3DSAMP_MAGFILTER],2);v.min=std::min<DWORD>(p[D3DSAMP_MINFILTER],2);v.mip=std::min<DWORD>(p[D3DSAMP_MIPFILTER],2);
        v.bias=std::bit_cast<float>(p[D3DSAMP_MIPMAPLODBIAS]);
        v.border=texel(p[D3DSAMP_BORDERCOLOR]);
        if(v.mip==D3DTEXF_NONE)v.count=1;
        if(p[D3DSAMP_SRGBTEXTURE])note("not supported: SRGBTEXTURE");
        if(p[D3DSAMP_MAXMIPLEVEL])note("not supported: MAXMIPLEVEL");
    }
    /** Gives the last of Queue::draws the present state. Does nothing if nothing has changed. */
    void prepare(){
        if(!dirty&&!queue.draws.empty()&&queue.draws.back().get()==current)return;
        const DWORD* r=s.render;
        auto made_=std::make_unique<Draw>();
        Draw& d=*made_;
        const Picture& to=target->image;
        to->queued=queue.number;d.kept.push_back(to);
        d.target=to->raw.data();d.pitch=int(to->pitch/4);d.force=to->opaque()?0xff000000:0;
        const DWORD w=r[D3DRS_COLORWRITEENABLE];
        d.writes=(w&1?0xff0000:0)|(w&2?0xff00:0)|(w&4?0xff:0)|(w&8?0xff000000:0);
        d.clip=area();
        if(r[D3DRS_ZENABLE]&&depth){
            const Picture& z=depth->image;
            if(z->width<to->width||z->height<to->height)refuse("drawing with a depth buffer smaller than the target");
            else if(r[D3DRS_ZFUNC]!=D3DCMP_ALWAYS||r[D3DRS_ZWRITEENABLE]){
                z->queued=queue.number;d.kept.push_back(z);
                d.depth=reinterpret_cast<float*>(z->raw.data());d.depthPitch=int(z->pitch/4);
                d.depthWrite=r[D3DRS_ZWRITEENABLE]!=0;d.depthFunc=r[D3DRS_ZFUNC];
            }
        }
        d.alphaTest=r[D3DRS_ALPHATESTENABLE]&&r[D3DRS_ALPHAFUNC]!=D3DCMP_ALWAYS;d.alphaFunc=r[D3DRS_ALPHAFUNC];d.alphaRef=float(r[D3DRS_ALPHAREF]&255);
        if(r[D3DRS_ALPHABLENDENABLE]){
            d.source=r[D3DRS_SRCBLEND];d.dest=r[D3DRS_DESTBLEND];d.op=r[D3DRS_BLENDOP];
            if(d.source==D3DBLEND_BOTHSRCALPHA){d.source=D3DBLEND_SRCALPHA;d.dest=D3DBLEND_INVSRCALPHA;}
            if(d.source==D3DBLEND_BOTHINVSRCALPHA){d.source=D3DBLEND_INVSRCALPHA;d.dest=D3DBLEND_SRCALPHA;}
            const bool apart=r[D3DRS_SEPARATEALPHABLENDENABLE]!=0;
            d.sourceA=apart?r[D3DRS_SRCBLENDALPHA]:d.source;d.destA=apart?r[D3DRS_DESTBLENDALPHA]:d.dest;d.opA=apart?r[D3DRS_BLENDOPALPHA]:d.op;
            d.blend=Draw::Any;
            if(!apart&&d.op==D3DBLENDOP_ADD){
                if(d.source==D3DBLEND_SRCALPHA&&d.dest==D3DBLEND_INVSRCALPHA)d.blend=Draw::Alpha;
                if(d.source==D3DBLEND_SRCALPHA&&d.dest==D3DBLEND_ONE)d.blend=Draw::Add;
                if(d.source==D3DBLEND_ONE&&d.dest==D3DBLEND_ZERO)d.blend=Draw::Replace;
            }
            d.factor=color(r[D3DRS_BLENDFACTOR]);
        }
        const bool pixel=bool(s.ps);
        if(r[D3DRS_FOGENABLE]&&(!pixel||s.ps->program->major<3)){
            d.fog=r[D3DRS_FOGTABLEMODE];
            if(d.fog==D3DFOG_NONE)note("not supported: vertex fog");
            const auto& m=s.transforms[1].m;
            d.fogW=!(m[0][3]==0&&m[1][3]==0&&m[2][3]==0&&m[3][3]==1);
            d.fogStart=std::bit_cast<float>(r[D3DRS_FOGSTART]);d.fogEnd=std::bit_cast<float>(r[D3DRS_FOGEND]);
            d.fogDensity=std::bit_cast<float>(r[D3DRS_FOGDENSITY]);d.fogColor=color(r[D3DRS_FOGCOLOR]);
        }
        auto slot=[&](int which,int reg){d.slot[d.slots]=which;d.slotReg[d.slots++]=reg;};
        if(pixel){
            d.shader=s.ps->program;
            const auto& p=*d.shader;
            for(auto& in:p.inputs)if(in.usage!=99){
                if(d.slots<16)slot(slotOf(in.usage,in.index),in.reg);else note("not supported: more than 16 pixel shader inputs");
            }
            d.constants.assign(s.psConstants,s.psConstants+std::min(p.constants,224));
            for(auto& [i,v]:p.defs)if(size_t(i)<d.constants.size())d.constants[size_t(i)]=v;
            memcpy(d.ints,s.psInts,sizeof d.ints);memcpy(d.bools,s.psBools,sizeof d.bools);
            for(auto& [i,v]:p.intDefs)std::copy(v.begin(),v.end(),d.ints[i&15]);
            for(auto& [i,v]:p.boolDefs)d.bools[i&15]=v;
            for(int i=0;i<16;++i)if(p.samplers>>i&1){view(&d,d.views[i],i);if(!s.textures[i])note("a pixel shader sampled no texture");}
        }else{
            stages(d);
            d.specular=r[D3DRS_SPECULARENABLE]!=0;
            bool second=d.specular;
            for(size_t i=0;i<d.stages.size();++i)for(auto* list:{d.stages[i].colorArg,d.stages[i].alphaArg})for(int k=0;k<3;++k)
                second|=(list[k]&D3DTA_SELECTMASK)==D3DTA_SPECULAR;
            slot(SlotColor,RegIn+SlotColor);
            if(second)slot(SlotSpecular,RegIn+SlotSpecular);
            for(size_t i=0;i<d.stages.size();++i)if(d.stages[i].textured){
                view(&d,d.views[i],int(i));
                if(d.views[i].count)slot(SlotTex+int(i),RegTex+int(i));
                else if(s.declaration)for(auto& e:s.declaration->parts)if(e.Usage==D3DDECLUSAGE_TEXCOORD){
                    note("no texture in stage %u, but texture coordinates (%s vertex shader)",unsigned(i),s.vs?"with a":"no");break;
                }
            }
            d.textureFactor=color(r[D3DRS_TEXTUREFACTOR]);
        }
        d.cull=r[D3DRS_CULLMODE];d.flat=r[D3DRS_SHADEMODE]==D3DSHADE_FLAT;
        if(r[D3DRS_STENCILENABLE]&&depth){
            const Picture& z=depth->image;
            if(z->stencil.empty())z->stencil.assign(size_t(z->width)*z->height,0);
            z->queued=queue.number;d.kept.push_back(z);
            d.stencil=z->stencil.data();d.stencilPitch=int(z->width);d.stencilFunc=r[D3DRS_STENCILFUNC];
            d.stencilRef=std::uint8_t(r[D3DRS_STENCILREF]);d.stencilWrite=r[D3DRS_STENCILPASS]==D3DSTENCILOP_REPLACE;
            if(r[D3DRS_STENCILFAIL]!=D3DSTENCILOP_KEEP||r[D3DRS_STENCILZFAIL]!=D3DSTENCILOP_KEEP||(!d.stencilWrite&&r[D3DRS_STENCILPASS]!=D3DSTENCILOP_KEEP))
                note("not supported: stencil operation");
        }
        if(r[D3DRS_FILLMODE]!=D3DFILL_SOLID)note("not supported: wireframe and point fill");
        if(r[D3DRS_CLIPPLANEENABLE])note("not supported: clip planes");
        if(r[D3DRS_SRGBWRITEENABLE])note("not supported: SRGBWRITEENABLE");
        if(r[D3DRS_POINTSPRITEENABLE]||r[D3DRS_POINTSCALEENABLE])note("not supported: point sprites and scaling");
        if(r[D3DRS_ANTIALIASEDLINEENABLE])note("approximated: antialiased lines are drawn plain");
        if(r[D3DRS_DEPTHBIAS]||r[D3DRS_SLOPESCALEDEPTHBIAS])note("not supported: depth bias");
        queue.draws.push_back(std::move(made_));
        dirty=false;current=&d;
    }
    /** What viewport and scissor leave of the target. */
    RECT area(){
        const auto& v=s.viewport;
        RECT a{LONG(v.X),LONG(v.Y),LONG(v.X+v.Width),LONG(v.Y+v.Height)};
        a=meet(a,{0,0,LONG(target->image->width),LONG(target->image->height)});
        return s.render[D3DRS_SCISSORTESTENABLE]?meet(a,s.scissor):a;
    }

    // ---- corners. Each is its place and then the values of the draw's slots.
    /** The vertices of a draw call. Each is its place and then the values of the draw's slots. */
    std::vector<V> corners;
    int width=1;                   ///< Values of one vertex in #corners.
    bool ready=false;              ///< Whether the program gave places on the screen.
    std::vector<V> merged;         ///< Constants of the vertex shader with those it defines itself.
    int mergedInts[16][4]{};       ///< The same for whole numbers.
    BOOL mergedBools[16]{};        ///< The same for yes or no values.
    View vertexViews[16];          ///< Samplers of the vertex shader.
    /** How one input of the vertices is read. */
    struct Fetch {
        int reg,                   ///< Register where it goes.
            usage,                 ///< Its meaning, `D3DDECLUSAGE_*`.
            index;                 ///< Number of that meaning.
        const std::uint8_t* data;  ///< First one. Null for none.
        size_t size;               ///< Bytes there.
        UINT stride;               ///< Bytes of a vertex.
        int type,                  ///< How it is stored, `D3DDECLTYPE_*`.
            bytes;                 ///< Its size.
        bool perInstance;          ///< Whether it changes per copy of the model and not per vertex.
        UINT divider;              ///< Copies that share one.
    };
    std::vector<Fetch> fetches;    ///< The inputs of the running draw call.

    /** Finds where each input comes from and puts the shader's constants together. */
    void gather(const Feed* feeds){
        fetches.clear();ready=false;
        auto add=[&](int usage,int index,int reg){
            for(auto& e:s.declaration->parts){
                if(e.UsageIndex!=index||(e.Usage!=usage&&!(usage==D3DDECLUSAGE_POSITION&&e.Usage==D3DDECLUSAGE_POSITIONT)))continue;
                if(e.Usage==D3DDECLUSAGE_POSITIONT)ready=true;
                const Feed& f=feeds[e.Stream&15];
                const int bytes=sizeOfElement(e.Type);
                const UINT freq=s.freq[e.Stream&15];
                if(!f.data)note("a vertex element reads stream %d, which is empty",e.Stream);
                fetches.push_back({reg,usage,index,f.data?f.data+e.Offset:nullptr,f.size>e.Offset?f.size-e.Offset:0,f.stride,e.Type,bytes,
                                   (freq&D3DSTREAMSOURCE_INSTANCEDATA)!=0,std::max(1u,UINT(freq&0x3fffffff))});
                return;
            }
        };
        if(s.vs){for(auto& in:s.vs->program->inputs)add(int(in.usage),int(in.index),in.reg);}
        else{
            add(D3DDECLUSAGE_POSITION,0,0);add(D3DDECLUSAGE_COLOR,0,1);add(D3DDECLUSAGE_COLOR,1,2);add(D3DDECLUSAGE_PSIZE,0,3);
            for(int i=0;i<8;++i)add(D3DDECLUSAGE_TEXCOORD,i,8+i);
            add(D3DDECLUSAGE_NORMAL,0,4);
        }
        if(!s.vs)return;
        const auto& p=*s.vs->program;
        merged.assign(s.vsConstants,s.vsConstants+std::min(p.constants,256));
        for(auto& [i,v]:p.defs)if(size_t(i)<merged.size())merged[size_t(i)]=v;
        merged.resize(p.relative?256:merged.size()+1);
        memcpy(mergedInts,s.vsInts,sizeof mergedInts);memcpy(mergedBools,s.vsBools,sizeof mergedBools);
        for(auto& [i,v]:p.intDefs)std::copy(v.begin(),v.end(),mergedInts[i&15]);
        for(auto& [i,v]:p.boolDefs)mergedBools[i&15]=v;
        for(int i=0;i<4;++i)if(p.samplers>>i&1){
            vertexViews[i]=View{};view(nullptr,vertexViews[i],17+i);
            if(s.textures[17+i])s.textures[17+i]->level(0)->settle();
        }
    }
    /**
     * Transforms up to N vertices and adds them to #corners, by shader or fixed function. `list` holds their indices,
     * or null for consecutive ones.
     */
    void transform(const Draw& d,const unsigned* list,long long first,int n,UINT instance){
        Machine& m=*machine;
        for(auto& f:fetches)for(int i=0;i<n;++i){
            const long long at=f.perInstance?instance/f.divider:list?first+list[i]:first+i;
            const unsigned long long place=(unsigned long long)at*f.stride;
            m.reg[RegIn+(s.vs?f.reg-RegIn:f.reg)][i]=f.data&&at>=0&&place+f.bytes<=f.size?element(f.data+place,f.type):set(0,0,0,1);
        }
        const size_t from=corners.size();
        corners.resize(from+size_t(n)*width);
        V* out=&corners[from];
        if(s.vs){
            for(int k=0;k<d.slots;++k){V* o=m.reg[RegOut+d.slot[k]];std::fill(o,o+n,d.slot[k]==SlotColor?set(1):_mm_setzero_ps());}
            m.constants=merged.data();m.ints=mergedInts;m.bools=mergedBools;m.views=vertexViews;m.lods=nullptr;
            m.run(*s.vs->program,n);
            for(int i=0;i<n;++i){
                V* o=out+size_t(i)*width;
                o[0]=m.reg[RegPos][i];
                for(int k=0;k<d.slots;++k){
                    const V v=m.reg[RegOut+d.slot[k]][i];
                    o[1+k]=d.slot[k]<=SlotSpecular?clamp01(v):v;
                }
            }
            return;
        }
        // Fixed function.
        unsigned has=0;
        for(auto& f:fetches)has|=1u<<f.reg;
        const D3DMATRIX all_=product(product(s.transforms[10],s.transforms[0]),s.transforms[1]);
        const bool lit=!ready&&s.render[D3DRS_LIGHTING];
        for(int i=0;i<n;++i){
            V* o=out+size_t(i)*width;
            const V at=m.reg[RegIn][i];
            o[0]=ready?at:times(at,all_);
            for(int k=0;k<d.slots;++k){
                const int slot=d.slot[k];
                V v;
                if(slot==SlotColor){
                    v=has&2?m.reg[RegIn+1][i]:set(1);
                    if(lit){             // no lights: what glows and what the ambient light shows
                        auto load=[](const D3DCOLORVALUE& c){return _mm_loadu_ps(&c.r);};
                        const V from_=has&2?v:load(s.material.Diffuse);
                        v=_mm_add_ps(load(s.material.Emissive),_mm_mul_ps(load(s.material.Ambient),color(s.render[D3DRS_AMBIENT])));
                        v=clamp01(_mm_blend_ps(v,from_,8));
                    }
                }else if(slot==SlotSpecular)v=has&4?m.reg[RegIn+2][i]:_mm_setzero_ps();
                else{
                    const int stage=slot-SlotTex;
                    const DWORD source=s.stage[stage&7][D3DTSS_TEXCOORDINDEX],how=s.stage[stage&7][D3DTSS_TEXTURETRANSFORMFLAGS];
                    if(source>>16)note("not supported: generated texture coordinates");
                    const int which=int(source&7);
                    v=has>>(8+which)&1?m.reg[RegIn+8+which][i]:_mm_setzero_ps();
                    if(how&&!ready){
                        if(how&D3DTTFF_PROJECTED)note("not supported: projected texture coordinates");
                        int count=2;     // the first missing coordinate is 1
                        for(auto& f:fetches)if(f.reg==8+which)count=f.type+1;
                        if(count<4)v=_mm_blendv_ps(v,set(0),_mm_castsi128_ps(_mm_setr_epi32(0,0,0,-1)));
                        if(count==1)v=_mm_blend_ps(v,set(1),2);
                        if(count==2)v=_mm_blend_ps(v,set(1),4);
                        if(count==3)v=_mm_blend_ps(v,set(1),8);
                        v=times(v,s.transforms[2+stage]);
                    }
                }
                o[1+k]=v;
            }
        }
    }

    // ---- primitives
    /** From the shader's place to the screen: x, y, depth and 1/w. */
    V screen(V p)const{
        const auto& v=s.viewport;
        alignas(16) float f[4];_mm_store_ps(f,p);
        const float over=1/f[3];
        return set((f[0]*over+1)*float(v.Width)*.5f+float(v.X),(1-f[1]*over)*float(v.Height)*.5f+float(v.Y),v.MinZ+f[2]*over*(v.MaxZ-v.MinZ),over);
    }
    /** The way back, for a corner far outside. */
    V unscreen(V p)const{
        const auto& v=s.viewport;
        const float w=1/part(p,3);
        return set(((part(p,0)-float(v.X))/float(v.Width)*2-1)*w,(1-(part(p,1)-float(v.Y))/float(v.Height)*2)*w,part(p,2)*w,w);
    }
    static constexpr int planes=7; ///< Number of planes that cut triangles.
    /** How far a corner is inside a plane. Negative outside. */
    float inside(V p,int plane,bool depthToo)const{
        alignas(16) float f[4];_mm_store_ps(f,p);
        constexpr float guard=6;         // times the viewport; the edges stay exact that far
        switch(plane){
        case 0:return f[3]-1e-6f;
        case 1:return depthToo?f[2]:1;
        case 2:return depthToo?f[3]-f[2]:1;
        case 3:return guard*f[3]+f[0];case 4:return guard*f[3]-f[0];
        case 5:return guard*f[3]+f[1];default:return guard*f[3]-f[1];
        }
    }
    /** The corner where an edge meets a plane, with all its values. */
    void cut(const V* a,const V* b,float da,float db,V* out)const{
        const V t=set(da/(da-db));
        for(int i=0;i<width;++i)out[i]=_mm_add_ps(a[i],_mm_mul_ps(_mm_sub_ps(b[i],a[i]),t));
    }
    /** A place in steps of 1/256 pixel, as graphics cards keep it. */
    static V fixedPlace(V p){
        const V r=_mm_mul_ps(_mm_round_ps(_mm_mul_ps(p,set(256)),_MM_FROUND_TO_NEAREST_INT|_MM_FROUND_NO_EXC),set(1/256.f));
        return _mm_blend_ps(r,p,12);
    }
    /** Whether a place is too far out, or behind, for exact numbers. */
    static bool wild(V p){
        const V a=absolute(p);
        return part(a,0)>8000||part(a,1)>8000||!(part(p,3)>0);
    }
    /** Adds a triangle. Cuts it first where it leaves the screen by far or passes the eye. */
    void triangle(const V* a,const V* b,const V* c,bool cull=true){
        V flat[3][17];
        const Draw& d=*queue.draws.back();
        if(d.flat){                      // the first corner's colours
            const V* from[3]={a,b,c};
            for(int i=0;i<3;++i){
                std::copy(from[i],from[i]+width,flat[i]);
                for(int k=0;k<d.slots;++k)if(d.slot[k]<=SlotSpecular)flat[i][1+k]=a[1+k];
            }
            a=flat[0];b=flat[1];c=flat[2];
        }
        const V* corner[3]={a,b,c};
        V place[3];
        bool whole=true;
        if(ready){
            for(int i=0;i<3;++i){
                place[i]=corner[i][0];
                if(part(place[i],3)==0)place[i]=_mm_blend_ps(place[i],set(1),8);
                whole&=!wild(place[i]);
            }
            if(!whole)for(auto& p:place)p=unscreen(p);
        }else for(int i=0;i<3;++i)place[i]=corner[i][0];
        if(!ready||!whole){
            unsigned any=0,every=~0u;
            for(const V& p:place){
                unsigned out=0;
                for(int k=0;k<planes;++k)out|=unsigned(!(inside(p,k,!ready)>=0))<<k;
                any|=out;every&=out;
            }
            if(every)return;
            if(any){                     // cut the polygon at each plane
                V room[2][3+planes][18];
                int n=3,now=0;
                for(int i=0;i<3;++i){room[0][i][0]=place[i];std::copy(corner[i]+1,corner[i]+width,room[0][i]+1);}
                for(int k=0;k<planes;++k){
                    if(!(any>>k&1)&&k>2)continue;
                    int m=0;
                    for(int i=0;i<n;++i){
                        const V* p=room[now][i];const V* q=room[now][(i+1)%n];
                        const float dp=inside(p[0],k,!ready),dq=inside(q[0],k,!ready);
                        if(dp>=0)std::copy(p,p+width,room[1-now][m++]);
                        if((dp>=0)!=(dq>=0)){if(dp>=0)cut(p,q,dp,dq,room[1-now][m++]);else cut(q,p,dq,dp,room[1-now][m++]);}
                    }
                    n=m;now=1-now;
                    if(n<3)return;
                }
                for(int i=0;i<n;++i)room[now][i][0]=ready?back_(room[now][i][0]):screen(room[now][i][0]);
                for(int i=2;i<n;++i)raster(room[now][0],room[now][i-1],room[now][i],room[now][0][0],room[now][i-1][0],room[now][i][0],cull);
                return;
            }
            for(auto& p:place)p=ready?back_(p):screen(p);
        }
        raster(a,b,c,place[0],place[1],place[2],cull);
    }
    /** Like screen(), but the depth is as given. */
    V back_(V p)const{
        const V q=screen(p);
        return _mm_blend_ps(q,set(part(p,2)/part(p,3)),4);
    }
    /**
     * Adds the values of a triangle or line to the queue. `x10` and so on are the corners' distances from the first.
     */
    void values(Prim& p,const V* const* corner,const V* place,int count,float x10,float y10,float x20,float y20){
        // Values over w are straight in screen space.
        const float r0=part(place[0],3),r1=part(place[1],3),r2=count>2?part(place[2],3):r0;
        p.affine=r0==r1&&r1==r2;
        p.plane=unsigned(queue.planes.size());p.draw=unsigned(queue.draws.size()-1);
        p.ox=part(place[0],0);p.oy=part(place[0],1);
        const float over=count>2?1/(x10*y20-x20*y10):0;
        auto add=[&](V a,V b,V c){
            Plane k{a};
            const V e=_mm_sub_ps(b,a);
            if(count>2){
                const V f=_mm_sub_ps(c,a);
                k.dx=_mm_mul_ps(_mm_sub_ps(_mm_mul_ps(e,set(y20)),_mm_mul_ps(f,set(y10))),set(over));
                k.dy=_mm_mul_ps(_mm_sub_ps(_mm_mul_ps(f,set(x10)),_mm_mul_ps(e,set(x20))),set(over));
            }else{
                k.dx=p.kind==1?_mm_mul_ps(e,set(1/x10)):_mm_setzero_ps();
                k.dy=p.kind==2?_mm_mul_ps(e,set(1/y10)):_mm_setzero_ps();
            }
            queue.planes.push_back(k);
        };
        auto zw=[](V v){return _mm_shuffle_ps(v,v,_MM_SHUFFLE(3,3,3,2));};
        add(zw(place[0]),zw(place[1]),count>2?zw(place[2]):V{});
        for(int i=1;i<width;++i){
            if(p.affine)add(corner[0][i],corner[1][i],count>2?corner[2][i]:V{});
            else add(_mm_mul_ps(corner[0][i],set(r0)),_mm_mul_ps(corner[1][i],set(r1)),count>2?_mm_mul_ps(corner[2][i],set(r2)):V{});
        }
    }
    /** Adds a triangle whose corners are on the screen. */
    void raster(const V* a,const V* b,const V* c,V pa,V pb,V pc,bool cull){
        const Draw& d=*queue.draws.back();
        const V* corner[3]={a,b,c};
        V place[3]={fixedPlace(pa),fixedPlace(pb),fixedPlace(pc)};
        float x[3],y[3];
        for(int i=0;i<3;++i){x[i]=part(place[i],0);y[i]=part(place[i],1);}
        float x10=x[1]-x[0],y10=y[1]-y[0],x20=x[2]-x[0],y20=y[2]-y[0];
        const double size=double(x10)*y20-double(x20)*y10;             // positive: clockwise on the screen
        if(size==0||size!=size)return;
        if(cull&&((size>0&&d.cull==D3DCULL_CW)||(size<0&&d.cull==D3DCULL_CCW)))return;
        if(size<0){std::swap(corner[1],corner[2]);std::swap(place[1],place[2]);std::swap(x[1],x[2]);std::swap(y[1],y[2]);std::swap(x10,x20);std::swap(y10,y20);}
        Prim p{};
        p.x0=std::max(int(std::ceil(std::min({x[0],x[1],x[2]}))),int(d.clip.left));p.x1=std::min(int(std::floor(std::max({x[0],x[1],x[2]}))),int(d.clip.right)-1);
        p.y0=std::max(int(std::ceil(std::min({y[0],y[1],y[2]}))),int(d.clip.top));p.y1=std::min(int(std::floor(std::max({y[0],y[1],y[2]}))),int(d.clip.bottom)-1);
        if(p.x0>p.x1||p.y0>p.y1)return;
        for(int i=0;i<3;++i){            // exact in doubles
            const int j=(i+1)%3;
            p.a[i]=-(double(y[j])-y[i]);p.b[i]=double(x[j])-x[i];p.c[i]=-(p.a[i]*x[i]+p.b[i]*y[i]);
            p.edge[i]=p.a[i]>0||(p.a[i]==0&&p.b[i]>0);
        }
        values(p,corner,place,3,x10,y10,x20,y20);
        queue.add(p,std::min(std::fabs(size)*.5,double(p.x1-p.x0+1)*(p.y1-p.y0+1))+8);
    }
    /** Adds a line. */
    void line(const V* a,const V* b){
        const Draw& d=*queue.draws.back();
        V ends[2][18];
        std::copy(a,a+width,ends[0]);std::copy(b,b+width,ends[1]);
        if(d.flat)for(int k=0;k<d.slots;++k)if(d.slot[k]<=SlotSpecular)ends[1][1+k]=ends[0][1+k];
        V place[2]={ends[0][0],ends[1][0]};
        bool clip=!ready;
        if(ready){
            for(auto& p:place)if(part(p,3)==0)p=_mm_blend_ps(p,set(1),8);
            if(wild(place[0])||wild(place[1])){clip=true;for(auto& p:place)p=unscreen(p);}
        }
        if(clip){
            ends[0][0]=place[0];ends[1][0]=place[1];
            for(int k=0;k<planes;++k){
                const float p=inside(ends[0][0],k,!ready),q=inside(ends[1][0],k,!ready);
                if(!(p>=0)&&!(q>=0))return;
                V now[18];
                if(!(p>=0)){cut(ends[1],ends[0],q,p,now);std::copy(now,now+width,ends[0]);}
                else if(!(q>=0)){cut(ends[0],ends[1],p,q,now);std::copy(now,now+width,ends[1]);}
            }
            for(int i=0;i<2;++i)place[i]=ready?back_(ends[i][0]):screen(ends[i][0]);
        }
        const V* corner[2]={ends[0],ends[1]};
        for(auto& p:place)p=fixedPlace(p);
        const float dx=part(place[1],0)-part(place[0],0),dy=part(place[1],1)-part(place[0],1);
        if(dx==0&&dy==0)return;
        Prim p{};
        p.kind=std::fabs(dx)>=std::fabs(dy)?1:2;
        const int axis=p.kind-1;
        const float from=part(place[0],axis),to=part(place[1],axis);
        int low=int(std::floor(from+.5f)),high=int(std::floor(to+.5f));                    // the last pixel is left out
        if(low==high)return;
        if(low<high)--high;else{std::swap(low,high);++low;}
        p.minor=part(place[0],1-axis);p.slope=axis?dx/dy:dy/dx;
        const float other=part(place[1],1-axis);
        const int side0=int(std::floor(std::min(p.minor,other)))-1,side1=int(std::floor(std::max(p.minor,other)))+2;
        p.x0=std::max(axis?side0:low,int(d.clip.left));p.x1=std::min(axis?side1:high,int(d.clip.right)-1);
        p.y0=std::max(axis?low:side0,int(d.clip.top));p.y1=std::min(axis?high:side1,int(d.clip.bottom)-1);
        if(p.x0>p.x1||p.y0>p.y1)return;
        values(p,corner,place,2,dx,dy,0,0);
        queue.add(p,double(std::max(p.x1-p.x0,p.y1-p.y0)+1)*2);
    }
    /** Adds a point as a small square. */
    void point(const V* a){
        V place=a[0];
        if(!ready){
            for(int k=0;k<planes;++k)if(!(inside(place,k,true)>=0))return;
            place=screen(place);
        }else if(part(place,3)==0)place=_mm_blend_ps(place,set(1),8);
        if(wild(place))return;
        const float h=std::clamp(std::bit_cast<float>(s.render[D3DRS_POINTSIZE]),1.f,64.f)*.5f;
        const V p[4]={_mm_add_ps(place,set(-h,-h,0,0)),_mm_add_ps(place,set(h,-h,0,0)),_mm_add_ps(place,set(-h,h,0,0)),_mm_add_ps(place,set(h,h,0,0))};
        raster(a,a,a,p[0],p[1],p[2],false);raster(a,a,a,p[2],p[1],p[3],false);
    }

    std::vector<unsigned> order;   ///< Indices of the running draw call, moved so that the lowest is 0.
    /** Does one draw call. `index` is null without indices, `wide` for those of 4 bytes, `base` is added to each. */
    HRESULT draw(D3DPRIMITIVETYPE type,UINT count,long long base,const Feed* feeds,const std::uint8_t* index,size_t indexBytes,bool wide,UINT instances){
        FloatMode mode;
        ++calls;
        if(!count)return D3D_OK;
        if(!scene)note("drew outside BeginScene and EndScene");
        if(!s.declaration)return refuse("drawing without a vertex declaration");
        if(made.DeviceType==D3DDEVTYPE_NULLREF)return D3D_OK;
        if(s.vs&&s.declaration->fvf&&(s.declaration->fvf&D3DFVF_POSITION_MASK)==D3DFVF_XYZRHW)note("drew screen vertices with a vertex shader");
        UINT n=0;
        switch(type){
        case D3DPT_POINTLIST:n=count;break;
        case D3DPT_LINELIST:n=2*count;break;case D3DPT_LINESTRIP:n=count+1;break;
        case D3DPT_TRIANGLELIST:n=3*count;break;
        case D3DPT_TRIANGLESTRIP:case D3DPT_TRIANGLEFAN:n=count+2;break;
        default:return refuse("primitive type");
        }
        if(queue.prims.size()>400000)flush();
        prepare();
        const Draw& d=*queue.draws.back();
        if(empty(d.clip))return D3D_OK;
        gather(feeds);
        if(s.vs)ready=false;
        width=1+d.slots;
        // Indices, moved so that the lowest is 0.
        UINT vertices=n;
        bool byIndex=false;
        if(index){
            if(size_t(n)*(wide?4:2)>indexBytes)return refuse("drawing past the end of the index buffer");
            order.resize(n);
            unsigned low=~0u,high=0;
            for(UINT i=0;i<n;++i){
                const unsigned v=wide?reinterpret_cast<const std::uint32_t*>(index)[i]:reinterpret_cast<const std::uint16_t*>(index)[i];
                order[i]=v;low=std::min(low,v);high=std::max(high,v);
            }
            if(high-low>4*n+64)byIndex=true;                            // few of many: one each
            else{for(auto& v:order)v-=low;base+=low;vertices=high-low+1;}
        }
        const unsigned* at=index&&!byIndex?order.data():nullptr;
        for(UINT instance=0;instance<instances;++instance){
            corners.clear();
            for(UINT i=0;i<vertices;i+=N)transform(d,byIndex?&order[i]:nullptr,byIndex?base:base+i,int(std::min(vertices-i,UINT(N))),instance);
            auto c=[&](UINT i){return &corners[size_t(at?at[i]:i)*width];};
            switch(type){
            case D3DPT_POINTLIST:for(UINT i=0;i<count;++i)point(c(i));break;
            case D3DPT_LINELIST:for(UINT i=0;i<count;++i)line(c(2*i),c(2*i+1));break;
            case D3DPT_LINESTRIP:for(UINT i=0;i<count;++i)line(c(i),c(i+1));break;
            case D3DPT_TRIANGLELIST:for(UINT i=0;i<count;++i)triangle(c(3*i),c(3*i+1),c(3*i+2));break;
            case D3DPT_TRIANGLESTRIP:for(UINT i=0;i<count;++i)triangle(c(i),c(i+1+(i&1)),c(i+2-(i&1)));break;
            default:for(UINT i=0;i<count;++i)triangle(c(i+1),c(i+2),c(0));
            }
        }
        return D3D_OK;
    }
    /** The streams as memory. */
    void bound(Feed* feeds){
        for(int i=0;i<16;++i)if(auto& f=s.streams[i];f.buffer&&f.offset<=f.buffer->data.size())
            feeds[i]={f.buffer->data.data()+f.offset,f.buffer->data.size()-f.offset,f.stride};
    }
    /** Draws all that waits. */
    void flush(){FloatMode mode;queue.flush();dirty=true;}
    /** Makes the back buffer and its depth buffer, and sets the state to its starting values. */
    void surfaces(){
        auto adopt=[](Surface* made_){Held<Surface> h(made_);made_->Release();return h;};
        back=adopt(new Surface(this,std::make_shared<Image>(present.BackBufferWidth,present.BackBufferHeight,present.BackBufferFormat),
                               D3DUSAGE_RENDERTARGET,D3DPOOL_DEFAULT,(present.Flags&D3DPRESENTFLAG_LOCKABLE_BACKBUFFER)!=0));
        ownDepth={};
        if(present.EnableAutoDepthStencil)
            ownDepth=adopt(new Surface(this,std::make_shared<Image>(present.BackBufferWidth,present.BackBufferHeight,present.AutoDepthStencilFormat),
                                       D3DUSAGE_DEPTHSTENCIL,D3DPOOL_DEFAULT,false));
        s=State();
        s.render[D3DRS_ZENABLE]=present.EnableAutoDepthStencil?1:0;
        depth=ownDepth;aim(back);
        scene=false;dirty=true;
    }
    /** Draws into a surface from now on, all of it. */
    void aim(const Held<Surface>& to){
        target=to;
        s.viewport={0,0,to->image->width,to->image->height,0,1};
        s.scissor={0,0,LONG(to->image->width),LONG(to->image->height)};
        dirty=true;
    }
    /** Fills in the sizes and formats that the program left open. False if it cannot be done. */
    static bool complete(D3DPRESENT_PARAMETERS& p,HWND focus){
        RECT r{};
        GetClientRect(p.hDeviceWindow?p.hDeviceWindow:focus,&r);
        if(!p.BackBufferWidth)p.BackBufferWidth=UINT(std::max(1L,r.right));
        if(!p.BackBufferHeight)p.BackBufferHeight=UINT(std::max(1L,r.bottom));
        if(p.BackBufferFormat==D3DFMT_UNKNOWN)p.BackBufferFormat=D3DFMT_X8R8G8B8;
        if(!p.BackBufferCount)p.BackBufferCount=1;
        if(p.MultiSampleType!=D3DMULTISAMPLE_NONE){refuse("multisampling");return false;}
        if(p.BackBufferCount>1)note("approximated: one back buffer only");
        return (p.BackBufferFormat==D3DFMT_X8R8G8B8||p.BackBufferFormat==D3DFMT_A8R8G8B8)&&(!p.EnableAutoDepthStencil||isDepth(p.AutoDepthStencilFormat));
    }
    /** Saves the back buffer as a picture, if `SOFT9_DUMP` asks for this one. */
    void dump(){
        static const std::wstring how=variable(L"SOFT9_DUMP");
        const auto cutAt=how.rfind(L';');
        if(how.empty())return;
        const int every=cutAt==how.npos?1:std::max(1,_wtoi(how.c_str()+cutAt+1));
        if(presents%every)return;
        wchar_t name[64];
        swprintf_s(name,L"\\present-%06u.bmp",presents);
        const Image& i=*back->image;
        const DWORD bytes=i.width*i.height*4,start=sizeof(BITMAPFILEHEADER)+sizeof(BITMAPINFOHEADER);
        const BITMAPFILEHEADER head{0x4d42,start+bytes,0,0,start};
        const BITMAPINFOHEADER info{sizeof info,LONG(i.width),-LONG(i.height),1,32,BI_RGB};
        if(FILE* f=_wfopen((how.substr(0,cutAt)+name).c_str(),L"wb")){
            fwrite(&head,sizeof head,1,f);fwrite(&info,sizeof info,1,f);fwrite(i.raw.data(),bytes,1,f);fclose(f);
        }else note("cannot write to the SOFT9_DUMP folder");
    }
    /** Changes a part of the state and notes it, if it is not the same. */
    template<class T> void put(T& where,const T& value){if(memcmp(&where,&value,sizeof(T))){where=value;dirty=true;}}
public:
    /** Makes a device with its back buffer. */
    Device(IDirect3D9* d3d,const D3DDEVICE_CREATION_PARAMETERS& c,const D3DPRESENT_PARAMETERS& p):parent(d3d),made(c),present(p){
        parent->AddRef();surfaces();++alive;
    }
    static inline int alive=0;     ///< Devices that exist. The last one ends the threads.
    /** Makes a device. Null if the back buffer is not possible. */
    static IDirect3DDevice9* make(IDirect3D9* d3d,const D3DDEVICE_CREATION_PARAMETERS& c,D3DPRESENT_PARAMETERS* p){
        return complete(*p,c.hFocusWindow)?new Device(d3d,c,*p):nullptr;
    }
    /** Logs the speed and lets everything go. */
    ~Device(){
        dying=true;
        flush();
        const double seconds=std::chrono::duration<double>(std::chrono::steady_clock::now()-born).count();
        char text[200];
        snprintf(text,sizeof text,"device: %.1f s, %u presents, %llu draw calls, %llu triangles and lines, %.1f s filling",seconds,presents,calls,queue.triangles,queue.seconds);
        write(text);
        s=State();fvfs.clear();target=depth=back=ownDepth={};
        if(!--alive)queue.stop();
        delete machine;
        parent->Release();
    }
    /** Takes a reference. Nothing uses it. */
    void add(){++refs;}
    /** Takes a reference. */
    ULONG STDMETHODCALLTYPE AddRef()override{return ++refs;}
    /** Gives a reference back. */
    ULONG STDMETHODCALLTYPE Release()override{
        const ULONG left=--refs;
        if(!left&&!dying)delete this;
        return left;
    }
    /** Gives itself. */
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** out)override{
        if(!out)return E_POINTER;
        *out=nullptr;
        if(id!=__uuidof(IUnknown)&&id!=__uuidof(IDirect3DDevice9)&&!(newer&&id==__uuidof(IDirect3DDevice9Ex)))return E_NOINTERFACE;
        *out=this;AddRef();return S_OK;
    }
    /** Copies the state. */
    void capture(State& to){to=s;}
    /** Sets the state. */
    void apply(const State& from){s=from;dirty=true;}

    /** Always fine. The device is never lost. */
    HRESULT STDMETHODCALLTYPE TestCooperativeLevel()override{return D3D_OK;}
    /** Always 512 MB. */
    UINT STDMETHODCALLTYPE GetAvailableTextureMem()override{return 512u<<20;}
    /** Does nothing. */
    HRESULT STDMETHODCALLTYPE EvictManagedResources()override{return D3D_OK;}
    /** Gives the factory. */
    HRESULT STDMETHODCALLTYPE GetDirect3D(IDirect3D9** out)override{return give(parent,out);}
    /** Tells what it can do. */
    HRESULT STDMETHODCALLTYPE GetDeviceCaps(D3DCAPS9* c)override{if(!c)return D3DERR_INVALIDCALL;*c=capabilities();return D3D_OK;}
    /** Gives the display mode of the factory. */
    HRESULT STDMETHODCALLTYPE GetDisplayMode(UINT,D3DDISPLAYMODE* m)override{return parent->GetAdapterDisplayMode(0,m);}
    /** Tells how the program asked for it. */
    HRESULT STDMETHODCALLTYPE GetCreationParameters(D3DDEVICE_CREATION_PARAMETERS* p)override{if(!p)return D3DERR_INVALIDCALL;*p=made;return D3D_OK;}
    /** Not supported. */
    HRESULT STDMETHODCALLTYPE SetCursorProperties(UINT,UINT,IDirect3DSurface9*)override{return lacking("SetCursorProperties");}
    /** Does nothing. */
    void STDMETHODCALLTYPE SetCursorPosition(int,int,DWORD)override{}
    /** Does nothing. No cursor was shown. */
    BOOL STDMETHODCALLTYPE ShowCursor(BOOL)override{return FALSE;}
    /** Not supported. */
    HRESULT STDMETHODCALLTYPE CreateAdditionalSwapChain(D3DPRESENT_PARAMETERS*,IDirect3DSwapChain9**)override{return lacking("CreateAdditionalSwapChain");}
    /** Not supported. */
    HRESULT STDMETHODCALLTYPE GetSwapChain(UINT,IDirect3DSwapChain9**)override{return lacking("GetSwapChain");}
    /** Always 1. */
    UINT STDMETHODCALLTYPE GetNumberOfSwapChains()override{return 1;}
    /** Makes the back buffer anew. Fails while the program holds default-pool things. */
    HRESULT STDMETHODCALLTYPE Reset(D3DPRESENT_PARAMETERS* p)override{
        if(!p)return D3DERR_INVALIDCALL;
        flush();
        if(pinned){note("Reset with %d default-pool objects or state blocks still held",pinned);return D3DERR_INVALIDCALL;}
        if(!complete(*p,made.hFocusWindow))return D3DERR_INVALIDCALL;
        present=*p;surfaces();return D3D_OK;
    }
    /** Draws what waits, counts the picture and saves it if asked for. Nothing is shown. */
    HRESULT STDMETHODCALLTYPE Present(const RECT*,const RECT*,HWND,const RGNDATA*)override{
        flush();++presents;dump();return D3D_OK;
    }
    /** Gives the back buffer. */
    HRESULT STDMETHODCALLTYPE GetBackBuffer(UINT chain,UINT i,D3DBACKBUFFER_TYPE,IDirect3DSurface9** out)override{
        return chain||i?refuse("GetBackBuffer of another buffer"):give(back.get(),out);
    }
    /** Always between two pictures. */
    HRESULT STDMETHODCALLTYPE GetRasterStatus(UINT,D3DRASTER_STATUS* r)override{if(!r)return D3DERR_INVALIDCALL;*r={TRUE,0};return D3D_OK;}
    /** Does nothing. */
    HRESULT STDMETHODCALLTYPE SetDialogBoxMode(BOOL)override{return D3D_OK;}
    /** Only logs it. */
    void STDMETHODCALLTYPE SetGammaRamp(UINT,DWORD,const D3DGAMMARAMP*)override{note("not supported: gamma");}
    /** Only logs it. */
    void STDMETHODCALLTYPE GetGammaRamp(UINT,D3DGAMMARAMP*)override{note("not supported: gamma");}

    // ---- making things
    /** Makes a texture, up to 4096 pixels wide and high. */
    HRESULT STDMETHODCALLTYPE CreateTexture(UINT w,UINT h,UINT levels,DWORD usage,D3DFORMAT f,D3DPOOL pool,IDirect3DTexture9** out,HANDLE* handle)override{
        if(!out)return D3DERR_INVALIDCALL;
        *out=nullptr;
        if(!w||!h||w>4096||h>4096)return refuse("CreateTexture size");
        if(newer&&pool==D3DPOOL_MANAGED)return refuse("CreateTexture: the managed pool in Direct3D 9Ex");
        if(!sizeOf(f)){note("not supported: texture format %d",int(f));return D3DERR_INVALIDCALL;}
        if(usage&D3DUSAGE_AUTOGENMIPMAP)note("not supported: AUTOGENMIPMAP");
        if((usage&(D3DUSAGE_RENDERTARGET|D3DUSAGE_DYNAMIC))&&pool==D3DPOOL_MANAGED)return refuse("CreateTexture: this usage in the managed pool");
        if((usage&D3DUSAGE_RENDERTARGET)&&(pool!=D3DPOOL_DEFAULT||sizeOf(f)!=4))return refuse("CreateTexture: render target pool or format");
        UINT most=1;
        while(std::max(w,h)>>most)++most;
        if(levels>most)return refuse("CreateTexture levels");
        if(handle&&(!newer||pool!=D3DPOOL_DEFAULT||!(usage&D3DUSAGE_RENDERTARGET)||levels!=1))return refuse("CreateTexture: cannot be shared");
        auto* made_=new Texture(this,w,h,levels?levels:most,usage,f,pool);
        if(handle&&!made_->level(0)->image->share(*handle)){made_->Release();return refuse("CreateTexture: no such shared picture");}
        *out=made_;
        return D3D_OK;
    }
    /** Not supported. */
    HRESULT STDMETHODCALLTYPE CreateVolumeTexture(UINT,UINT,UINT,UINT,DWORD,D3DFORMAT,D3DPOOL,IDirect3DVolumeTexture9**,HANDLE*)override{return lacking("CreateVolumeTexture");}
    /** Not supported. */
    HRESULT STDMETHODCALLTYPE CreateCubeTexture(UINT,UINT,DWORD,D3DFORMAT,D3DPOOL,IDirect3DCubeTexture9**,HANDLE*)override{return lacking("CreateCubeTexture");}
    /** Makes a vertex buffer. */
    HRESULT STDMETHODCALLTYPE CreateVertexBuffer(UINT size,DWORD usage,DWORD fvf,D3DPOOL pool,IDirect3DVertexBuffer9** out,HANDLE*)override{
        if(!out||!size)return refuse("CreateVertexBuffer");
        if(newer&&pool==D3DPOOL_MANAGED)return refuse("CreateVertexBuffer: the managed pool in Direct3D 9Ex");
        if((usage&D3DUSAGE_DYNAMIC)&&pool==D3DPOOL_MANAGED)return refuse("CreateVertexBuffer: dynamic in the managed pool");
        *out=new VertexBuffer(this,{D3DFMT_VERTEXDATA,D3DRTYPE_VERTEXBUFFER,usage,pool,size,fvf});return D3D_OK;
    }
    /** Makes an index buffer. */
    HRESULT STDMETHODCALLTYPE CreateIndexBuffer(UINT size,DWORD usage,D3DFORMAT f,D3DPOOL pool,IDirect3DIndexBuffer9** out,HANDLE*)override{
        if(!out||!size||(f!=D3DFMT_INDEX16&&f!=D3DFMT_INDEX32))return refuse("CreateIndexBuffer");
        if(newer&&pool==D3DPOOL_MANAGED)return refuse("CreateIndexBuffer: the managed pool in Direct3D 9Ex");
        *out=new IndexBuffer(this,{f,D3DRTYPE_INDEXBUFFER,usage,pool,size});return D3D_OK;
    }
    /** Makes a surface to draw into. */
    HRESULT STDMETHODCALLTYPE CreateRenderTarget(UINT w,UINT h,D3DFORMAT f,D3DMULTISAMPLE_TYPE m,DWORD,BOOL lockable,IDirect3DSurface9** out,HANDLE*)override{
        if(!out||!w||!h||sizeOf(f)!=4||m)return refuse("CreateRenderTarget");
        *out=new Surface(this,std::make_shared<Image>(w,h,f),D3DUSAGE_RENDERTARGET,D3DPOOL_DEFAULT,lockable!=0);return D3D_OK;
    }
    /** Makes a depth buffer. */
    HRESULT STDMETHODCALLTYPE CreateDepthStencilSurface(UINT w,UINT h,D3DFORMAT f,D3DMULTISAMPLE_TYPE m,DWORD,BOOL,IDirect3DSurface9** out,HANDLE*)override{
        if(!out||!w||!h||!isDepth(f)||m)return refuse("CreateDepthStencilSurface");
        *out=new Surface(this,std::make_shared<Image>(w,h,f),D3DUSAGE_DEPTHSTENCIL,D3DPOOL_DEFAULT,false);return D3D_OK;
    }
    /** Makes a surface to copy from or to. */
    HRESULT STDMETHODCALLTYPE CreateOffscreenPlainSurface(UINT w,UINT h,D3DFORMAT f,D3DPOOL pool,IDirect3DSurface9** out,HANDLE*)override{
        if(!out||!w||!h||!sizeOf(f)||pool==D3DPOOL_MANAGED)return refuse("CreateOffscreenPlainSurface");
        *out=new Surface(this,std::make_shared<Image>(w,h,f),0,pool,true);return D3D_OK;
    }

    // ---- copying
    /** Whether a rectangle is inside a picture and not empty. */
    static bool within(const RECT& r,const Image& i){return !empty(r)&&r.left>=0&&r.top>=0&&r.right<=LONG(i.width)&&r.bottom<=LONG(i.height);}
    /** Copies a part from system memory to the default pool. */
    HRESULT STDMETHODCALLTYPE UpdateSurface(IDirect3DSurface9* from_,const RECT* r,IDirect3DSurface9* to_,const POINT* at)override{
        if(!from_||!to_)return D3DERR_INVALIDCALL;
        auto &from=*static_cast<Surface*>(from_),&to=*static_cast<Surface*>(to_);
        const RECT whole{0,0,LONG(from.image->width),LONG(from.image->height)},a=r?*r:whole;
        const POINT p=at?*at:POINT{};
        const RECT b{p.x,p.y,p.x+a.right-a.left,p.y+a.bottom-a.top};
        if(from.pool!=D3DPOOL_SYSTEMMEM||to.pool!=D3DPOOL_DEFAULT||from.image->format!=to.image->format||!within(a,*from.image)||!within(b,*to.image))
            return refuse("UpdateSurface");
        flush();
        const int size=sizeOf(from.image->format);
        for(LONG y=0;y<a.bottom-a.top;++y)
            memcpy(to.image->bytes()+size_t(b.top+y)*to.image->pitch+size_t(b.left)*size,from.image->bytes()+size_t(a.top+y)*from.image->pitch+size_t(a.left)*size,size_t(a.right-a.left)*size);
        to.image->changed();return D3D_OK;
    }
    /** Copies all levels of a texture that fit. */
    HRESULT STDMETHODCALLTYPE UpdateTexture(IDirect3DBaseTexture9* from_,IDirect3DBaseTexture9* to_)override{
        if(!from_||!to_)return D3DERR_INVALIDCALL;
        auto &from=*static_cast<Texture*>(from_),&to=*static_cast<Texture*>(to_);
        for(UINT i=0,skip=0;i<to.GetLevelCount();++i){
            while(from.level(i+skip)&&from.level(i+skip)->image->width>to.level(i)->image->width)++skip;
            if(!from.level(i+skip))return refuse("UpdateTexture");
            if(const HRESULT h=UpdateSurface(from.level(i+skip),nullptr,to.level(i),nullptr);FAILED(h))return h;
        }
        return D3D_OK;
    }
    /** Copies a target to system memory. */
    HRESULT STDMETHODCALLTYPE GetRenderTargetData(IDirect3DSurface9* from_,IDirect3DSurface9* to_)override{
        if(!from_||!to_)return D3DERR_INVALIDCALL;
        auto &from=*static_cast<Surface*>(from_),&to=*static_cast<Surface*>(to_);
        if(!(from.usage&D3DUSAGE_RENDERTARGET)||to.pool!=D3DPOOL_SYSTEMMEM||from.image->format!=to.image->format||
           from.image->width!=to.image->width||from.image->height!=to.image->height)return refuse("GetRenderTargetData between unlike surfaces");
        flush();
        to.image->raw=from.image->raw;return D3D_OK;
    }
    /** Not supported. */
    HRESULT STDMETHODCALLTYPE GetFrontBufferData(UINT,IDirect3DSurface9*)override{return lacking("GetFrontBufferData");}
    /** Copies a part to another size. */
    HRESULT STDMETHODCALLTYPE StretchRect(IDirect3DSurface9* from_,const RECT* a_,IDirect3DSurface9* to_,const RECT* b_,D3DTEXTUREFILTERTYPE filter)override{
        if(!from_||!to_)return D3DERR_INVALIDCALL;
        auto &from=*static_cast<Surface*>(from_),&to=*static_cast<Surface*>(to_);
        Image &f=*from.image,&t=*to.image;
        const RECT a=a_?*a_:RECT{0,0,LONG(f.width),LONG(f.height)},b=b_?*b_:RECT{0,0,LONG(t.width),LONG(t.height)};
        if(from.pool!=D3DPOOL_DEFAULT||to.pool!=D3DPOOL_DEFAULT||!f.wide()||!t.wide()||!within(a,f)||!within(b,t)||&f==&t)return refuse("StretchRect");
        flush();
        static const bool blind=!variable(L"SOFT9_BLIND").empty();
        if(blind)return D3D_OK;
        if(f.common)std::copy_n(f.common,f.raw.size(),f.raw.data());
        FloatMode mode;
        View v;
        v.count=1;v.u=v.v=D3DTADDRESS_CLAMP;v.mag=v.min=filter>=D3DTEXF_LINEAR?2:1;v.opaque=f.opaque();
        v.levels[0]={f.raw.data(),int(f.width),int(f.height),int(f.pitch/4)};
        const float sx=float(a.right-a.left)/float(b.right-b.left)/float(f.width),sy=float(a.bottom-a.top)/float(b.bottom-b.top)/float(f.height);
        const std::uint32_t force=t.opaque()?0xff000000:0;
        for(LONG y=b.top;y<b.bottom;++y)for(LONG x=b.left;x<b.right;x+=N){
            const int n=int(std::min(LONG(N),b.right-x));
            V at[N],out[N];
            for(int i=0;i<n;++i)at[i]=set(float(a.left)/float(f.width)+(float(x+i-b.left)+.5f)*sx,float(a.top)/float(f.height)+(float(y-b.top)+.5f)*sy,0,1);
            v.sample(at,n,0,out);
            for(int i=0;i<n;++i)t.raw[size_t(t.pitch/4)*y+x+i]=pack(out[i])|force;
        }
        if(t.common)std::copy_n(t.raw.data(),t.raw.size(),t.common);
        return D3D_OK;
    }
    /** Fills a part of a picture with a value. */
    void fill(Image& i,const RECT& r,std::uint32_t v){
        for(LONG y=r.top;y<r.bottom;++y)std::fill_n(i.raw.data()+size_t(i.pitch/4)*y+r.left,r.right-r.left,v);
    }
    /** Fills a part of a surface with a color. */
    HRESULT STDMETHODCALLTYPE ColorFill(IDirect3DSurface9* to_,const RECT* r,D3DCOLOR c)override{
        if(!to_)return D3DERR_INVALIDCALL;
        Image& to=*static_cast<Surface*>(to_)->image;
        const RECT a=r?*r:RECT{0,0,LONG(to.width),LONG(to.height)};
        if(!to.wide()||!within(a,to))return refuse("ColorFill");
        flush();fill(to,a,c|(to.opaque()?0xff000000:0));return D3D_OK;
    }
    /** Clears target and depth within the viewport. The stencil is ignored. */
    HRESULT STDMETHODCALLTYPE Clear(DWORD count,const D3DRECT* rects,DWORD flags,D3DCOLOR c,float z,DWORD mark)override{
        if((flags&(D3DCLEAR_ZBUFFER|D3DCLEAR_STENCIL))&&!depth)return refuse("Clear of a depth buffer that is not there");
        flush();
        static const bool blind=!variable(L"SOFT9_BLIND").empty();
        if(blind)return D3D_OK;
        for(DWORD i=0;i<std::max(count,1ul);++i){
            RECT a=area();
            if(count&&rects)a=meet(a,{rects[i].x1,rects[i].y1,rects[i].x2,rects[i].y2});
            if(empty(a))continue;
            if(flags&D3DCLEAR_TARGET)fill(*target->image,a,c|(target->image->opaque()?0xff000000:0));
            if(flags&D3DCLEAR_STENCIL)std::fill(depth->image->stencil.begin(),depth->image->stencil.end(),std::uint8_t(mark));
            if(flags&D3DCLEAR_ZBUFFER){
                Image& d=*depth->image;
                a=meet(a,{0,0,LONG(d.width),LONG(d.height)});
                if(!empty(a))fill(d,a,std::bit_cast<std::uint32_t>(std::clamp(z,0.f,1.f)));
            }
        }
        return D3D_OK;
    }

    // ---- targets and scene
    /** Changes the target. Only one is supported. */
    HRESULT STDMETHODCALLTYPE SetRenderTarget(DWORD i,IDirect3DSurface9* t)override{
        if(i)return t?lacking("several render targets"):D3D_OK;
        auto* to=static_cast<Surface*>(t);
        if(!to||!(to->usage&D3DUSAGE_RENDERTARGET))return refuse("SetRenderTarget");
        if(to!=target.get())flush();
        aim(Held<Surface>(to));return D3D_OK;
    }
    /** Gives the target. */
    HRESULT STDMETHODCALLTYPE GetRenderTarget(DWORD i,IDirect3DSurface9** out)override{
        if(i){if(out)*out=nullptr;return D3DERR_NOTFOUND;}
        return give(target.get(),out);
    }
    /** Changes the depth buffer. Null for none. */
    HRESULT STDMETHODCALLTYPE SetDepthStencilSurface(IDirect3DSurface9* t)override{
        auto* to=static_cast<Surface*>(t);
        if(to&&!(to->usage&D3DUSAGE_DEPTHSTENCIL))return refuse("SetDepthStencilSurface");
        if(to!=depth.get())flush();
        depth=Held<Surface>(to);return D3D_OK;
    }
    /** Gives the depth buffer. */
    HRESULT STDMETHODCALLTYPE GetDepthStencilSurface(IDirect3DSurface9** out)override{
        const HRESULT h=give(depth.get(),out);
        return SUCCEEDED(h)&&!depth?D3DERR_NOTFOUND:h;
    }
    /** Begins a picture. */
    HRESULT STDMETHODCALLTYPE BeginScene()override{if(scene)return refuse("BeginScene inside a scene");scene=true;return D3D_OK;}
    /** Ends a picture. */
    HRESULT STDMETHODCALLTYPE EndScene()override{if(!scene)return refuse("EndScene outside a scene");scene=false;return D3D_OK;}

    // ---- state
    /** Sets a matrix. */
    HRESULT STDMETHODCALLTYPE SetTransform(D3DTRANSFORMSTATETYPE t,const D3DMATRIX* m)override{
        const int i=State::transformAt(t);
        if(i<0||!m)return lacking("SetTransform of a further matrix");
        if(i==1)put(s.transforms[i],*m);else s.transforms[i]=*m;       // the fog looks at the projection
        return D3D_OK;
    }
    /** Gives a matrix. */
    HRESULT STDMETHODCALLTYPE GetTransform(D3DTRANSFORMSTATETYPE t,D3DMATRIX* m)override{
        const int i=State::transformAt(t);
        if(i<0||!m)return D3DERR_INVALIDCALL;
        *m=s.transforms[i];return D3D_OK;
    }
    /** Multiplies a matrix. */
    HRESULT STDMETHODCALLTYPE MultiplyTransform(D3DTRANSFORMSTATETYPE t,const D3DMATRIX* m)override{
        const int i=State::transformAt(t);
        if(i<0||!m)return D3DERR_INVALIDCALL;
        s.transforms[i]=product(*m,s.transforms[i]);dirty=true;return D3D_OK;
    }
    /** Sets the part to draw into. */
    HRESULT STDMETHODCALLTYPE SetViewport(const D3DVIEWPORT9* v)override{
        if(!v)return D3DERR_INVALIDCALL;
        if(v->X+v->Width>target->image->width||v->Y+v->Height>target->image->height)return refuse("SetViewport outside the target");
        put(s.viewport,*v);return D3D_OK;
    }
    /** Gives that part. */
    HRESULT STDMETHODCALLTYPE GetViewport(D3DVIEWPORT9* v)override{if(!v)return D3DERR_INVALIDCALL;*v=s.viewport;return D3D_OK;}
    /** Sets the material. */
    HRESULT STDMETHODCALLTYPE SetMaterial(const D3DMATERIAL9* m)override{if(!m)return D3DERR_INVALIDCALL;s.material=*m;return D3D_OK;}
    /** Gives the material. */
    HRESULT STDMETHODCALLTYPE GetMaterial(D3DMATERIAL9* m)override{if(!m)return D3DERR_INVALIDCALL;*m=s.material;return D3D_OK;}
    /** Not supported. */
    HRESULT STDMETHODCALLTYPE SetLight(DWORD,const D3DLIGHT9*)override{return lacking("SetLight");}
    /** There are no lights. */
    HRESULT STDMETHODCALLTYPE GetLight(DWORD,D3DLIGHT9*)override{return D3DERR_INVALIDCALL;}
    /** Only takes lights off. */
    HRESULT STDMETHODCALLTYPE LightEnable(DWORD,BOOL on)override{return on?lacking("LightEnable"):D3D_OK;}
    /** Always off. */
    HRESULT STDMETHODCALLTYPE GetLightEnable(DWORD,BOOL* on)override{if(!on)return D3DERR_INVALIDCALL;*on=FALSE;return D3D_OK;}
    /** Not supported. */
    HRESULT STDMETHODCALLTYPE SetClipPlane(DWORD,const float*)override{return lacking("SetClipPlane");}
    /** There are none. */
    HRESULT STDMETHODCALLTYPE GetClipPlane(DWORD,float*)override{return D3DERR_INVALIDCALL;}
    /** Sets a render state. */
    HRESULT STDMETHODCALLTYPE SetRenderState(D3DRENDERSTATETYPE t,DWORD v)override{
        if(unsigned(t)>=256)return D3DERR_INVALIDCALL;
        put(s.render[t],v);return D3D_OK;
    }
    /** Gives a render state. */
    HRESULT STDMETHODCALLTYPE GetRenderState(D3DRENDERSTATETYPE t,DWORD* v)override{
        if(unsigned(t)>=256||!v)return D3DERR_INVALIDCALL;
        *v=s.render[t];return D3D_OK;
    }
    /** Saves all of the state. The other kinds are not supported. */
    HRESULT STDMETHODCALLTYPE CreateStateBlock(D3DSTATEBLOCKTYPE t,IDirect3DStateBlock9** out)override{
        if(!out)return D3DERR_INVALIDCALL;
        *out=nullptr;
        if(t!=D3DSBT_ALL)return lacking("state blocks other than D3DSBT_ALL");
        *out=new Block(this,s);return D3D_OK;
    }
    /** Not supported. */
    HRESULT STDMETHODCALLTYPE BeginStateBlock()override{return lacking("BeginStateBlock");}
    /** Not supported. */
    HRESULT STDMETHODCALLTYPE EndStateBlock(IDirect3DStateBlock9** out)override{if(out)*out=nullptr;return lacking("EndStateBlock");}
    /** Does nothing. */
    HRESULT STDMETHODCALLTYPE SetClipStatus(const D3DCLIPSTATUS9*)override{return D3D_OK;}
    /** Gives nothing but 0. */
    HRESULT STDMETHODCALLTYPE GetClipStatus(D3DCLIPSTATUS9* c)override{if(!c)return D3DERR_INVALIDCALL;*c={};return D3D_OK;}
    /** Gives the texture of a sampler. */
    HRESULT STDMETHODCALLTYPE GetTexture(DWORD i,IDirect3DBaseTexture9** out)override{
        const int at=State::samplerAt(i);
        return at<0?D3DERR_INVALIDCALL:give(s.textures[at].get(),out);
    }
    /** Sets the texture of a sampler. */
    HRESULT STDMETHODCALLTYPE SetTexture(DWORD i,IDirect3DBaseTexture9* t)override{
        const int at=State::samplerAt(i);
        if(at<0)return D3DERR_INVALIDCALL;
        auto* to=static_cast<Texture*>(static_cast<IDirect3DTexture9*>(t));
        if(to!=s.textures[at].get()){s.textures[at]=Held<Texture>(to);dirty=true;}
        return D3D_OK;
    }
    /** Gives a state of a texture stage. */
    HRESULT STDMETHODCALLTYPE GetTextureStageState(DWORD i,D3DTEXTURESTAGESTATETYPE t,DWORD* v)override{
        if(i>7||unsigned(t)>32||!v)return D3DERR_INVALIDCALL;
        *v=s.stage[i][t];return D3D_OK;
    }
    /** Sets a state of a texture stage. */
    HRESULT STDMETHODCALLTYPE SetTextureStageState(DWORD i,D3DTEXTURESTAGESTATETYPE t,DWORD v)override{
        if(i>7||unsigned(t)>32)return D3DERR_INVALIDCALL;
        put(s.stage[i][t],v);return D3D_OK;
    }
    /** Gives a state of a sampler. */
    HRESULT STDMETHODCALLTYPE GetSamplerState(DWORD i,D3DSAMPLERSTATETYPE t,DWORD* v)override{
        const int at=State::samplerAt(i);
        if(at<0||unsigned(t)>15||!v)return D3DERR_INVALIDCALL;
        *v=s.sampler[at][t];return D3D_OK;
    }
    /** Sets a state of a sampler. */
    HRESULT STDMETHODCALLTYPE SetSamplerState(DWORD i,D3DSAMPLERSTATETYPE t,DWORD v)override{
        const int at=State::samplerAt(i);
        if(at<0||unsigned(t)>15)return D3DERR_INVALIDCALL;
        put(s.sampler[at][t],v);return D3D_OK;
    }
    /** Says that one pass is enough. */
    HRESULT STDMETHODCALLTYPE ValidateDevice(DWORD* passes)override{if(passes)*passes=1;return D3D_OK;}
    /** Not supported. */
    HRESULT STDMETHODCALLTYPE SetPaletteEntries(UINT,const PALETTEENTRY*)override{return lacking("palettes");}
    /** Not supported. */
    HRESULT STDMETHODCALLTYPE GetPaletteEntries(UINT,PALETTEENTRY*)override{return lacking("palettes");}
    /** Not supported. */
    HRESULT STDMETHODCALLTYPE SetCurrentTexturePalette(UINT)override{return lacking("palettes");}
    /** Not supported. */
    HRESULT STDMETHODCALLTYPE GetCurrentTexturePalette(UINT*)override{return lacking("palettes");}
    /** Sets the further limit. */
    HRESULT STDMETHODCALLTYPE SetScissorRect(const RECT* r)override{if(!r)return D3DERR_INVALIDCALL;put(s.scissor,*r);return D3D_OK;}
    /** Gives the further limit. */
    HRESULT STDMETHODCALLTYPE GetScissorRect(RECT* r)override{if(!r)return D3DERR_INVALIDCALL;*r=s.scissor;return D3D_OK;}
    /** Does nothing. All is done in software. */
    HRESULT STDMETHODCALLTYPE SetSoftwareVertexProcessing(BOOL)override{return D3D_OK;}
    /** Always no. */
    BOOL STDMETHODCALLTYPE GetSoftwareVertexProcessing()override{return FALSE;}
    /** Only takes 0, for off. */
    HRESULT STDMETHODCALLTYPE SetNPatchMode(float n)override{return n?lacking("SetNPatchMode"):D3D_OK;}
    /** Always 0. */
    float STDMETHODCALLTYPE GetNPatchMode()override{return 0;}

    // ---- drawing
    /** Draws consecutive vertices of the streams. */
    HRESULT STDMETHODCALLTYPE DrawPrimitive(D3DPRIMITIVETYPE t,UINT start,UINT count)override{
        Feed feeds[16];bound(feeds);
        return draw(t,count,start,feeds,nullptr,0,false,1);
    }
    /** Draws vertices by index, also many copies. */
    HRESULT STDMETHODCALLTYPE DrawIndexedPrimitive(D3DPRIMITIVETYPE t,INT base,UINT,UINT,UINT start,UINT count)override{
        if(!s.indices)return refuse("DrawIndexedPrimitive without indices");
        Feed feeds[16];bound(feeds);
        const bool wide=s.indices->desc.Format==D3DFMT_INDEX32;
        const size_t skip=size_t(start)*(wide?4:2),size=s.indices->data.size();
        if(skip>size)return refuse("DrawIndexedPrimitive past the end");
        const UINT f=s.freq[0];
        return draw(t,count,base,feeds,s.indices->data.data()+skip,size-skip,wide,f&D3DSTREAMSOURCE_INDEXEDDATA?f&0x3fffffff:1);
    }
    /** Draws vertices from the program's memory. The first stream is empty afterwards, as in Direct3D. */
    HRESULT STDMETHODCALLTYPE DrawPrimitiveUP(D3DPRIMITIVETYPE t,UINT count,const void* data,UINT stride)override{
        if(!data)return refuse("DrawPrimitiveUP");
        Feed feeds[16];feeds[0]={static_cast<const std::uint8_t*>(data),~size_t(0)>>1,stride};
        const HRESULT h=draw(t,count,0,feeds,nullptr,0,false,1);
        s.streams[0]={};return h;        // as Direct3D does
    }
    /** The same with indices. */
    HRESULT STDMETHODCALLTYPE DrawIndexedPrimitiveUP(D3DPRIMITIVETYPE t,UINT,UINT,UINT count,const void* index,D3DFORMAT f,const void* data,UINT stride)override{
        if(!data||!index)return refuse("DrawIndexedPrimitiveUP");
        Feed feeds[16];feeds[0]={static_cast<const std::uint8_t*>(data),~size_t(0)>>1,stride};
        const HRESULT h=draw(t,count,0,feeds,static_cast<const std::uint8_t*>(index),~size_t(0)>>1,f==D3DFMT_INDEX32,1);
        s.streams[0]={};s.indices={};return h;
    }
    /** Not supported. */
    HRESULT STDMETHODCALLTYPE ProcessVertices(UINT,UINT,UINT,IDirect3DVertexBuffer9*,IDirect3DVertexDeclaration9*,DWORD)override{return lacking("ProcessVertices");}
    /** Makes a vertex layout. */
    HRESULT STDMETHODCALLTYPE CreateVertexDeclaration(const D3DVERTEXELEMENT9* e,IDirect3DVertexDeclaration9** out)override{
        if(!e||!out)return D3DERR_INVALIDCALL;
        std::vector<D3DVERTEXELEMENT9> parts;
        for(;e->Stream!=0xff;++e){
            if(parts.size()>=64||e->Stream>15||e->Method)return refuse("CreateVertexDeclaration");
            parts.push_back(*e);
        }
        DWORD near_=0;                 // what the real GetFVF() says to the game's layouts
        const auto is=[&](std::initializer_list<int> types){if(parts.size()!=types.size())return false;size_t i=0;for(int t:types)if(parts[i++].Type!=t)return false;return parts[0].Stream==0;};
        if(is({D3DDECLTYPE_FLOAT3,D3DDECLTYPE_D3DCOLOR,D3DDECLTYPE_UBYTE4}))near_=0x1046;
        if(is({D3DDECLTYPE_FLOAT3}))near_=2;
        if(is({D3DDECLTYPE_FLOAT3,D3DDECLTYPE_FLOAT1}))near_=0x30102;
        *out=new Declaration(this,std::move(parts),near_);return D3D_OK;
    }
    /** Sets the vertex layout. */
    HRESULT STDMETHODCALLTYPE SetVertexDeclaration(IDirect3DVertexDeclaration9* d)override{s.declaration=Held<Declaration>(static_cast<Declaration*>(d));return D3D_OK;}
    /** Gives the vertex layout. */
    HRESULT STDMETHODCALLTYPE GetVertexDeclaration(IDirect3DVertexDeclaration9** out)override{return give(s.declaration.get(),out);}
    /** Sets the layout for an FVF code. 0 does nothing. */
    HRESULT STDMETHODCALLTYPE SetFVF(DWORD f)override{
        if(!f)return D3D_OK;
        auto& known_=fvfs[f];
        if(!known_){auto* d=new Declaration(this,partsOf(f),f);known_=Held<Declaration>(d);d->Release();}
        s.declaration=known_;return D3D_OK;
    }
    /** Gives the FVF code of the layout. 0 if it has none. */
    HRESULT STDMETHODCALLTYPE GetFVF(DWORD* f)override{if(!f)return D3DERR_INVALIDCALL;*f=s.declaration?s.declaration->fvf:0;return D3D_OK;}
    /** Makes a shader of either kind. */
    template<class S,class I> HRESULT compile(const DWORD* code,bool pixel,I** out){
        if(!code||!out)return D3DERR_INVALIDCALL;
        *out=nullptr;
        auto p=std::make_shared<Program>();
        if(!p->parse(code)||p->pixel!=pixel)return refuse(pixel?"CreatePixelShader":"CreateVertexShader");
        *out=new S(this,std::move(p));return D3D_OK;
    }
    /** Makes a vertex shader. */
    HRESULT STDMETHODCALLTYPE CreateVertexShader(const DWORD* c,IDirect3DVertexShader9** out)override{return compile<VertexShader>(c,false,out);}
    /** Sets the vertex shader. */
    HRESULT STDMETHODCALLTYPE SetVertexShader(IDirect3DVertexShader9* v)override{s.vs=Held<VertexShader>(static_cast<VertexShader*>(v));return D3D_OK;}
    /** Gives the vertex shader. */
    HRESULT STDMETHODCALLTYPE GetVertexShader(IDirect3DVertexShader9** out)override{return give(s.vs.get(),out);}
    /** Sets constants of four values. Fails outside the range. */
    template<class T,class A> HRESULT constants(A& all_,UINT at,const T* v,UINT n){
        const UINT most=UINT(sizeof all_/16);
        if(!v||at>=most||n>most-at)return refuse("shader constant range");
        memcpy(&all_[at],v,size_t(n)*16);return D3D_OK;
    }
    /** Gives constants of four values. Fails outside the range. */
    template<class T,class A> HRESULT readConstants(const A& all_,UINT at,T* v,UINT n){
        const UINT most=UINT(sizeof all_/16);
        if(!v||at>=most||n>most-at)return D3DERR_INVALIDCALL;
        memcpy(v,&all_[at],size_t(n)*16);return D3D_OK;
    }
    /** Sets yes or no constants. Fails outside the range. */
    HRESULT flags(BOOL* all_,UINT at,const BOOL* v,UINT n){if(!v||at>=16||n>16-at)return refuse("shader constant range");std::copy(v,v+n,all_+at);dirty=true;return D3D_OK;}
    /** Gives yes or no constants. Fails outside the range. */
    HRESULT readFlags(const BOOL* all_,UINT at,BOOL* v,UINT n){if(!v||at>=16||n>16-at)return D3DERR_INVALIDCALL;std::copy(all_+at,all_+at+n,v);return D3D_OK;}
    /** Sets constants. */
    HRESULT STDMETHODCALLTYPE SetVertexShaderConstantF(UINT at,const float* v,UINT n)override{return constants(s.vsConstants,at,v,n);}
    /** Gives constants. */
    HRESULT STDMETHODCALLTYPE GetVertexShaderConstantF(UINT at,float* v,UINT n)override{return readConstants(s.vsConstants,at,v,n);}
    /** Sets constants of whole numbers. */
    HRESULT STDMETHODCALLTYPE SetVertexShaderConstantI(UINT at,const int* v,UINT n)override{return constants(s.vsInts,at,v,n);}
    /** Gives constants of whole numbers. */
    HRESULT STDMETHODCALLTYPE GetVertexShaderConstantI(UINT at,int* v,UINT n)override{return readConstants(s.vsInts,at,v,n);}
    /** Sets yes or no constants. */
    HRESULT STDMETHODCALLTYPE SetVertexShaderConstantB(UINT at,const BOOL* v,UINT n)override{return flags(s.vsBools,at,v,n);}
    /** Gives yes or no constants. */
    HRESULT STDMETHODCALLTYPE GetVertexShaderConstantB(UINT at,BOOL* v,UINT n)override{return readFlags(s.vsBools,at,v,n);}
    /** Sets a stream. */
    HRESULT STDMETHODCALLTYPE SetStreamSource(UINT i,IDirect3DVertexBuffer9* b,UINT offset,UINT stride)override{
        if(i>15)return D3DERR_INVALIDCALL;
        s.streams[i]={Held<VertexBuffer>(static_cast<VertexBuffer*>(b)),offset,stride};return D3D_OK;
    }
    /** Gives a stream. */
    HRESULT STDMETHODCALLTYPE GetStreamSource(UINT i,IDirect3DVertexBuffer9** out,UINT* offset,UINT* stride)override{
        if(i>15||!offset||!stride)return D3DERR_INVALIDCALL;
        *offset=s.streams[i].offset;*stride=s.streams[i].stride;return give(s.streams[i].buffer.get(),out);
    }
    /** Sets how often a stream is used. */
    HRESULT STDMETHODCALLTYPE SetStreamSourceFreq(UINT i,UINT f)override{if(i>15||!f)return D3DERR_INVALIDCALL;s.freq[i]=f;return D3D_OK;}
    /** Tells how often a stream is used. */
    HRESULT STDMETHODCALLTYPE GetStreamSourceFreq(UINT i,UINT* f)override{if(i>15||!f)return D3DERR_INVALIDCALL;*f=s.freq[i];return D3D_OK;}
    /** Sets the indices. */
    HRESULT STDMETHODCALLTYPE SetIndices(IDirect3DIndexBuffer9* b)override{s.indices=Held<IndexBuffer>(static_cast<IndexBuffer*>(b));return D3D_OK;}
    /** Gives the indices. */
    HRESULT STDMETHODCALLTYPE GetIndices(IDirect3DIndexBuffer9** out)override{return give(s.indices.get(),out);}
    /** Makes a pixel shader. */
    HRESULT STDMETHODCALLTYPE CreatePixelShader(const DWORD* c,IDirect3DPixelShader9** out)override{return compile<PixelShader>(c,true,out);}
    /** Sets the pixel shader. */
    HRESULT STDMETHODCALLTYPE SetPixelShader(IDirect3DPixelShader9* p)override{
        if(p!=s.ps.get()){s.ps=Held<PixelShader>(static_cast<PixelShader*>(p));dirty=true;}
        return D3D_OK;
    }
    /** Gives the pixel shader. */
    HRESULT STDMETHODCALLTYPE GetPixelShader(IDirect3DPixelShader9** out)override{return give(s.ps.get(),out);}
    /** Sets constants. */
    HRESULT STDMETHODCALLTYPE SetPixelShaderConstantF(UINT at,const float* v,UINT n)override{dirty=true;return constants(s.psConstants,at,v,n);}
    /** Gives constants. */
    HRESULT STDMETHODCALLTYPE GetPixelShaderConstantF(UINT at,float* v,UINT n)override{return readConstants(s.psConstants,at,v,n);}
    /** Sets constants of whole numbers. */
    HRESULT STDMETHODCALLTYPE SetPixelShaderConstantI(UINT at,const int* v,UINT n)override{dirty=true;return constants(s.psInts,at,v,n);}
    /** Gives constants of whole numbers. */
    HRESULT STDMETHODCALLTYPE GetPixelShaderConstantI(UINT at,int* v,UINT n)override{return readConstants(s.psInts,at,v,n);}
    /** Sets yes or no constants. */
    HRESULT STDMETHODCALLTYPE SetPixelShaderConstantB(UINT at,const BOOL* v,UINT n)override{return flags(s.psBools,at,v,n);}
    /** Gives yes or no constants. */
    HRESULT STDMETHODCALLTYPE GetPixelShaderConstantB(UINT at,BOOL* v,UINT n)override{return readFlags(s.psBools,at,v,n);}
    /** Not supported. */
    HRESULT STDMETHODCALLTYPE DrawRectPatch(UINT,const float*,const D3DRECTPATCH_INFO*)override{return lacking("DrawRectPatch");}
    /** Not supported. */
    HRESULT STDMETHODCALLTYPE DrawTriPatch(UINT,const float*,const D3DTRIPATCH_INFO*)override{return lacking("DrawTriPatch");}
    /** Not supported. */
    HRESULT STDMETHODCALLTYPE DeletePatch(UINT)override{return lacking("DeletePatch");}
    /** Makes a query, for events only. */
    HRESULT STDMETHODCALLTYPE CreateQuery(D3DQUERYTYPE t,IDirect3DQuery9** out)override{
        if(t!=D3DQUERYTYPE_EVENT)return lacking("queries other than events");
        if(out)*out=new Query(this,t);
        return D3D_OK;
    }

    // ---- what Direct3D 9Ex adds
    /** Makes it a device of Direct3D 9Ex. */
    void makeNewer(){newer=true;}
    /** Not supported. */
    HRESULT STDMETHODCALLTYPE SetConvolutionMonoKernel(UINT,UINT,float*,float*)override{return lacking("SetConvolutionMonoKernel");}
    /** Not supported. */
    HRESULT STDMETHODCALLTYPE ComposeRects(IDirect3DSurface9*,IDirect3DSurface9*,IDirect3DVertexBuffer9*,UINT,IDirect3DVertexBuffer9*,D3DCOMPOSERECTSOP,int,int)override{return lacking("ComposeRects");}
    /** The same as Present(). */
    HRESULT STDMETHODCALLTYPE PresentEx(const RECT* a,const RECT* b,HWND w,const RGNDATA* r,DWORD)override{return Present(a,b,w,r);}
    /** Always 0. */
    HRESULT STDMETHODCALLTYPE GetGPUThreadPriority(INT* p)override{if(!p)return D3DERR_INVALIDCALL;*p=0;return D3D_OK;}
    /** Does nothing. */
    HRESULT STDMETHODCALLTYPE SetGPUThreadPriority(INT)override{return D3D_OK;}
    /** Does not wait. */
    HRESULT STDMETHODCALLTYPE WaitForVBlank(UINT)override{return D3D_OK;}
    /** Everything is always there. */
    HRESULT STDMETHODCALLTYPE CheckResourceResidency(IDirect3DResource9**,UINT32)override{return D3D_OK;}
    /** Does nothing. */
    HRESULT STDMETHODCALLTYPE SetMaximumFrameLatency(UINT)override{return D3D_OK;}
    /** Always 3. */
    HRESULT STDMETHODCALLTYPE GetMaximumFrameLatency(UINT* n)override{if(!n)return D3DERR_INVALIDCALL;*n=3;return D3D_OK;}
    /** Always fine. */
    HRESULT STDMETHODCALLTYPE CheckDeviceState(HWND)override{return D3D_OK;}
    /** Not supported. */
    HRESULT STDMETHODCALLTYPE CreateRenderTargetEx(UINT,UINT,D3DFORMAT,D3DMULTISAMPLE_TYPE,DWORD,BOOL,IDirect3DSurface9**,HANDLE*,DWORD)override{return lacking("CreateRenderTargetEx");}
    /** Not supported. */
    HRESULT STDMETHODCALLTYPE CreateOffscreenPlainSurfaceEx(UINT,UINT,D3DFORMAT,D3DPOOL,IDirect3DSurface9**,HANDLE*,DWORD)override{return lacking("CreateOffscreenPlainSurfaceEx");}
    /** Not supported. */
    HRESULT STDMETHODCALLTYPE CreateDepthStencilSurfaceEx(UINT,UINT,D3DFORMAT,D3DMULTISAMPLE_TYPE,DWORD,BOOL,IDirect3DSurface9**,HANDLE*,DWORD)override{return lacking("CreateDepthStencilSurfaceEx");}
    /** The same as Reset(). */
    HRESULT STDMETHODCALLTYPE ResetEx(D3DPRESENT_PARAMETERS* p,D3DDISPLAYMODEEX*)override{return Reset(p);}
    /** Not supported. */
    HRESULT STDMETHODCALLTYPE GetDisplayModeEx(UINT,D3DDISPLAYMODEEX*,D3DDISPLAYROTATION*)override{return lacking("GetDisplayModeEx");}
};
/** Child calls this, because it does not know the device yet. Takes a reference. */
void addDevice(Device* d){d->AddRef();}
/** The same to give it back. */
void releaseDevice(Device* d){d->Release();}
/** The same to give the device to the program. */
HRESULT deviceOf(Device* d,IDirect3DDevice9** out){return give(d,out);}
HRESULT Block::Capture(){device->capture(state);return D3D_OK;}
HRESULT Block::Apply(){device->apply(state);return D3D_OK;}

/** What Direct3DCreate9() and Direct3DCreate9Ex() give: one display adapter that makes devices. */
class Factory final:public IDirect3D9Ex {
    ULONG refs=1;                  ///< References.
    const bool newer;              ///< Was made by Direct3DCreate9Ex().
    /** Display modes that it claims to have. */
    static constexpr D3DDISPLAYMODE modes[]={{640,480,60,D3DFMT_X8R8G8B8},{1280,720,60,D3DFMT_X8R8G8B8},{1920,1080,60,D3DFMT_X8R8G8B8}};
public:
    /** Makes one. `ex` for one of Direct3D 9Ex. */
    explicit Factory(bool ex):newer(ex){}
    /** Release() destroys it. */
    virtual ~Factory()=default;
    /** Takes a reference. */
    ULONG STDMETHODCALLTYPE AddRef()override{return ++refs;}
    /** Gives a reference back. */
    ULONG STDMETHODCALLTYPE Release()override{const ULONG left=--refs;if(!left)delete this;return left;}
    /** Gives itself. */
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** out)override{
        if(!out)return E_POINTER;
        *out=nullptr;
        if(id!=__uuidof(IUnknown)&&id!=__uuidof(IDirect3D9)&&!(newer&&id==__uuidof(IDirect3D9Ex)))return E_NOINTERFACE;
        *out=this;AddRef();return S_OK;
    }
    /** Does nothing. */
    HRESULT STDMETHODCALLTYPE RegisterSoftwareDevice(void*)override{return D3D_OK;}
    /** Always 1. */
    UINT STDMETHODCALLTYPE GetAdapterCount()override{return 1;}
    /** Names itself `soft9`. */
    HRESULT STDMETHODCALLTYPE GetAdapterIdentifier(UINT i,DWORD,D3DADAPTER_IDENTIFIER9* a)override{
        if(i||!a)return D3DERR_INVALIDCALL;
        *a={};strcpy_s(a->Driver,"soft9");strcpy_s(a->Description,"soft9 test renderer");strcpy_s(a->DeviceName,"\\\\.\\DISPLAY1");return D3D_OK;
    }
    /** Number of display modes. 0 for other formats than X8R8G8B8. */
    UINT STDMETHODCALLTYPE GetAdapterModeCount(UINT i,D3DFORMAT f)override{return !i&&f==D3DFMT_X8R8G8B8?UINT(std::size(modes)):0;}
    /** Gives a display mode. */
    HRESULT STDMETHODCALLTYPE EnumAdapterModes(UINT i,D3DFORMAT f,UINT n,D3DDISPLAYMODE* m)override{
        if(!m||n>=GetAdapterModeCount(i,f))return D3DERR_INVALIDCALL;
        *m=modes[n];return D3D_OK;
    }
    /** Always 1920 by 1080 with 60 Hz. */
    HRESULT STDMETHODCALLTYPE GetAdapterDisplayMode(UINT i,D3DDISPLAYMODE* m)override{if(i||!m)return D3DERR_INVALIDCALL;*m=modes[2];return D3D_OK;}
    /** Whether this display and back buffer format work. */
    HRESULT STDMETHODCALLTYPE CheckDeviceType(UINT i,D3DDEVTYPE,D3DFORMAT a,D3DFORMAT b,BOOL)override{
        return !i&&a==D3DFMT_X8R8G8B8&&(b==D3DFMT_X8R8G8B8||b==D3DFMT_A8R8G8B8||b==D3DFMT_UNKNOWN)?D3D_OK:D3DERR_NOTAVAILABLE;
    }
    /** Whether a format works for this use. */
    HRESULT STDMETHODCALLTYPE CheckDeviceFormat(UINT i,D3DDEVTYPE,D3DFORMAT,DWORD usage,D3DRESOURCETYPE type,D3DFORMAT f)override{
        if(i||type==D3DRTYPE_CUBETEXTURE||type==D3DRTYPE_VOLUMETEXTURE)return D3DERR_NOTAVAILABLE;
        if(usage&(D3DUSAGE_QUERY_SRGBREAD|D3DUSAGE_QUERY_SRGBWRITE))return D3DERR_NOTAVAILABLE;
        if(usage&D3DUSAGE_DEPTHSTENCIL)return isDepth(f)&&type==D3DRTYPE_SURFACE?D3D_OK:D3DERR_NOTAVAILABLE;
        if(usage&D3DUSAGE_RENDERTARGET)return sizeOf(f)==4?D3D_OK:D3DERR_NOTAVAILABLE;
        return sizeOf(f)?D3D_OK:D3DERR_NOTAVAILABLE;
    }
    /** Only without multisampling. */
    HRESULT STDMETHODCALLTYPE CheckDeviceMultiSampleType(UINT,D3DDEVTYPE,D3DFORMAT,BOOL,D3DMULTISAMPLE_TYPE m,DWORD* levels)override{
        if(levels)*levels=m?0:1;
        return m?D3DERR_NOTAVAILABLE:D3D_OK;
    }
    /** Whether target and depth buffer work together. */
    HRESULT STDMETHODCALLTYPE CheckDepthStencilMatch(UINT,D3DDEVTYPE,D3DFORMAT,D3DFORMAT to,D3DFORMAT z)override{return sizeOf(to)==4&&isDepth(z)?D3D_OK:D3DERR_NOTAVAILABLE;}
    /** Whether a copy between these formats works. */
    HRESULT STDMETHODCALLTYPE CheckDeviceFormatConversion(UINT,D3DDEVTYPE,D3DFORMAT a,D3DFORMAT b)override{return sizeOf(a)==4&&sizeOf(b)==4?D3D_OK:D3DERR_NOTAVAILABLE;}
    /** Tells what a device can do. */
    HRESULT STDMETHODCALLTYPE GetDeviceCaps(UINT i,D3DDEVTYPE,D3DCAPS9* c)override{if(i||!c)return D3DERR_INVALIDCALL;*c=capabilities();return D3D_OK;}
    /** The main monitor. */
    HMONITOR STDMETHODCALLTYPE GetAdapterMonitor(UINT)override{return MonitorFromPoint({},MONITOR_DEFAULTTOPRIMARY);}
    /** Makes a device. */
    HRESULT STDMETHODCALLTYPE CreateDevice(UINT i,D3DDEVTYPE type,HWND focus,DWORD behaviour,D3DPRESENT_PARAMETERS* p,IDirect3DDevice9** out)override{
        if(i||!p||!out)return D3DERR_INVALIDCALL;
        *out=Device::make(this,{i,type,focus,behaviour},p);
        return *out?D3D_OK:refuse("CreateDevice");
    }
    /** Not supported. */
    UINT STDMETHODCALLTYPE GetAdapterModeCountEx(UINT,const D3DDISPLAYMODEFILTER*)override{note("not supported: GetAdapterModeCountEx");return 0;}
    /** Not supported. */
    HRESULT STDMETHODCALLTYPE EnumAdapterModesEx(UINT,const D3DDISPLAYMODEFILTER*,UINT,D3DDISPLAYMODEEX*)override{return lacking("EnumAdapterModesEx");}
    /** Not supported. */
    HRESULT STDMETHODCALLTYPE GetAdapterDisplayModeEx(UINT,D3DDISPLAYMODEEX*,D3DDISPLAYROTATION*)override{return lacking("GetAdapterDisplayModeEx");}
    /** Makes a device of Direct3D 9Ex. */
    HRESULT STDMETHODCALLTYPE CreateDeviceEx(UINT i,D3DDEVTYPE type,HWND focus,DWORD behaviour,D3DPRESENT_PARAMETERS* p,D3DDISPLAYMODEEX*,IDirect3DDevice9Ex** out)override{
        if(i||!p||!out)return D3DERR_INVALIDCALL;
        auto* d=static_cast<Device*>(Device::make(this,{i,type,focus,behaviour},p));
        if(d)d->makeNewer();
        *out=d;
        return d?D3D_OK:refuse("CreateDeviceEx");
    }
    /** Always 0, which no graphics card has. So a program finds no way from here to DXGI. */
    HRESULT STDMETHODCALLTYPE GetAdapterLUID(UINT i,LUID* id)override{if(i||!id)return D3DERR_INVALIDCALL;*id={};return D3D_OK;}
};
}

extern "C" {
/** What a program calls first. The version is not checked. */
IDirect3D9* WINAPI Direct3DCreate9(UINT){return new Factory(false);}
/** The same for Direct3D 9Ex. Not supported without `SOFT9_EX`. */
HRESULT WINAPI Direct3DCreate9Ex(UINT,IDirect3D9Ex** out){
    if(!out)return D3DERR_INVALIDCALL;
    *out=nullptr;
    if(variable(L"SOFT9_EX").empty())return lacking("Direct3DCreate9Ex");
    *out=new Factory(true);
    return D3D_OK;
}
/** Does nothing. */
int WINAPI D3DPERF_BeginEvent(D3DCOLOR,LPCWSTR){return 0;}
/** Does nothing. */
int WINAPI D3DPERF_EndEvent(){return 0;}
/** Does nothing. */
void WINAPI D3DPERF_SetMarker(D3DCOLOR,LPCWSTR){}
/** Does nothing. */
void WINAPI D3DPERF_SetRegion(D3DCOLOR,LPCWSTR){}
/** Always no. */
BOOL WINAPI D3DPERF_QueryRepeatFrame(){return FALSE;}
/** Does nothing. */
void WINAPI D3DPERF_SetOptions(DWORD){}
/** Always 0: no tool watches. */
DWORD WINAPI D3DPERF_GetStatus(){return 0;}
}
