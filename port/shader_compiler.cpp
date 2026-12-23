/**
 * @file
 * D3DXCompileShader() for the shaders in `decomp/src/renderers.cpp`, in place of Direct3D's helper library (D3DX).
 *
 * Windows brings a compiler for the same language. The table of constants, which D3DX made, is read from what that
 * compiler writes into the finished shader.
 */
/** Keeps `windows.h` from defining `min` and `max`. */
#define NOMINMAX
#include <windows.h>
#include <d3d9.h>
#include <d3dcompiler.h>
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
#pragma warning(push)
#pragma warning(disable:4100)
namespace compiler {
#include "../decomp/src/d3dx.h"

namespace {
/** A variable of a shader and the registers it lies in. */
struct Constant {
    std::string name;              ///< Its name.
    UINT first,                    ///< First register. One holds four floats.
        count;                     ///< Number of registers.
    bool columns;                  ///< A matrix with a column in each register, instead of a row.
};
/**
 * The constants of a compiled shader. Made by D3DXCompileShader().
 *
 * Only what the game calls does something, besides SetFloat() and SetVectorArray(). The others return `E_NOTIMPL` or
 * nothing. Values always go to the vertex shader, because the game sets none for a pixel shader. A `D3DXHANDLE` is a
 * pointer into #list.
 */
class Table final:public ID3DXConstantTable {
    ULONG users=1;                 ///< Number of holders. The last one deletes the table.
    std::vector<Constant> list;    ///< The constants.
    /**
     * What a handle stands for.
     * @param h  The handle. Must not be null.
     * @return The constant.
     */
    static const Constant& at(D3DXHANDLE h){return *reinterpret_cast<const Constant*>(h);}
    /**
     * Sets the registers of a constant.
     * @param d     The device.
     * @param h     The constant. Must not be null.
     * @param rows  The values, four floats for each register.
     * @param n     Number of registers. Limited to those of the constant.
     * @return `S_OK` or an error of Direct3D.
     */
    static HRESULT set(IDirect3DDevice9* d,D3DXHANDLE h,const float* rows,UINT n){
        return d->SetVertexShaderConstantF(at(h).first,rows,std::min(n,at(h).count));
    }
public:
    /**
     * Makes a table with one holder.
     * @param l  The constants.
     */
    explicit Table(std::vector<Constant> l):list(std::move(l)){}
    /** Release() deletes the table. */
    virtual ~Table()=default;
    /** Knows no other interface. Always `E_NOINTERFACE`, and leaves the result unset. */
    HRESULT __stdcall QueryInterface(REFIID,void**)override{return E_NOINTERFACE;}
    /** Counts one more holder. Returns how many there are. */
    ULONG __stdcall AddRef()override{return ++users;}
    /** Counts one holder less. The last one deletes the table. Returns how many are left. */
    ULONG __stdcall Release()override{const auto left=--users;if(!left)delete this;return left;}
    void* __stdcall GetBufferPointer()override{return nullptr;}
    DWORD __stdcall GetBufferSize()override{return 0;}
    HRESULT __stdcall GetDesc(void*)override{return E_NOTIMPL;}
    HRESULT __stdcall GetConstantDesc(D3DXHANDLE,void*,UINT*)override{return E_NOTIMPL;}
    UINT __stdcall GetSamplerIndex(D3DXHANDLE)override{return UINT(-1);}
    D3DXHANDLE __stdcall GetConstant(D3DXHANDLE,UINT)override{return nullptr;}
    D3DXHANDLE __stdcall GetConstantByName(D3DXHANDLE,const char* name)override{
        for(auto& c:list)if(c.name==name)return reinterpret_cast<D3DXHANDLE>(&c);
        return nullptr;
    }
    D3DXHANDLE __stdcall GetConstantElement(D3DXHANDLE,UINT)override{return nullptr;}
    HRESULT __stdcall SetDefaults(IDirect3DDevice9*)override{return S_OK;}
    HRESULT __stdcall SetValue(IDirect3DDevice9*,D3DXHANDLE,const void*,UINT)override{return E_NOTIMPL;}
    HRESULT __stdcall SetBool(IDirect3DDevice9*,D3DXHANDLE,BOOL)override{return E_NOTIMPL;}
    HRESULT __stdcall SetBoolArray(IDirect3DDevice9*,D3DXHANDLE,const BOOL*,UINT)override{return E_NOTIMPL;}
    HRESULT __stdcall SetInt(IDirect3DDevice9*,D3DXHANDLE,int)override{return E_NOTIMPL;}
    HRESULT __stdcall SetIntArray(IDirect3DDevice9*,D3DXHANDLE,const int*,UINT)override{return E_NOTIMPL;}
    HRESULT __stdcall SetFloat(IDirect3DDevice9* d,D3DXHANDLE h,float v)override{return SetFloatArray(d,h,&v,1);}
    HRESULT __stdcall SetFloatArray(IDirect3DDevice9* d,D3DXHANDLE h,const float* v,UINT n)override{
        if(!h)return D3DERR_INVALIDCALL;
        float rows[32][4]{};
        n=std::min({n,at(h).count,32u});
        for(UINT i=0;i<n;++i)rows[i][0]=v[i];
        return set(d,h,rows[0],n);
    }
    HRESULT __stdcall SetVector(IDirect3DDevice9* d,D3DXHANDLE h,const D3DXVECTOR4* v)override{return h?set(d,h,&v->x,1):D3DERR_INVALIDCALL;}
    HRESULT __stdcall SetVectorArray(IDirect3DDevice9* d,D3DXHANDLE h,const D3DXVECTOR4* v,UINT n)override{return h?set(d,h,&v->x,n):D3DERR_INVALIDCALL;}
    HRESULT __stdcall SetMatrix(IDirect3DDevice9* d,D3DXHANDLE h,const D3DXMATRIX* m)override{
        if(!h)return D3DERR_INVALIDCALL;
        float rows[4][4];
        for(int r=0;r<4;++r)for(int c=0;c<4;++c)rows[r][c]=at(h).columns?m->m[c][r]:m->m[r][c];
        return set(d,h,rows[0],4);
    }
};
/**
 * Reads the constants out of a compiled shader. The compiler puts a comment with the mark `CTAB` in front of the
 * instructions, laid out as `D3DXSHADER_CONSTANTTABLE`.
 * @param code   The shader.
 * @param words  Its length, in units of 4 bytes.
 * @return The constants made of floats. Empty when there is no such comment.
 */
std::vector<Constant> constants(const std::uint32_t* code,size_t words){
    std::vector<Constant> out;
    for(size_t i=1;i<words&&(code[i]&0xffff)==D3DSIO_COMMENT;i+=1+(code[i]>>16&0x7fff)){
        const size_t size=(code[i]>>16&0x7fff)*4;
        if(size<32||i+1+size/4>words||code[i+1]!=MAKEFOURCC('C','T','A','B'))continue;
        const auto* base=reinterpret_cast<const char*>(code+i+2);
        const auto u32=[&](size_t at){std::uint32_t v;std::memcpy(&v,base+at,4);return v;};
        const auto u16=[&](size_t at){std::uint16_t v;std::memcpy(&v,base+at,2);return v;};
        for(std::uint32_t k=0,at=u32(16);k<u32(12);++k,at+=20)
            if(u16(at+4)==2)out.push_back({base+u32(at),u16(at+6),u16(at+8),u16(u32(at+12))==3});             // registers for floats
    }
    return out;
}
}
}
#pragma warning(pop)

/**
 * Compiles a shader.
 *
 * The third and fourth parameter, definitions and include files, are not used. The game passes NULL.
 * @param code         Its text, with a zero at the end.
 * @param size         Size of the text in bytes. Not used, because the game counts the zero too.
 * @param function     Name of the function to begin with, such as `VS`.
 * @param profile      Kind and version, such as `vs_2_0`.
 * @param flags        Options of the compiler. The game passes 0.
 * @param[out] shader  The compiled shader. NULL when it failed.
 * @param[out] errors  The messages when it failed, otherwise NULL. Warnings are thrown away.
 * @param[out] table   Its constants, NULL when it failed. May be NULL if nobody wants them.
 * @return `S_OK` or an error.
 */
extern "C" HRESULT __stdcall D3DXCompileShader(const char* code,UINT size,const void*,void*,const char* function,const char* profile,DWORD flags,
                                               ID3DBlob** shader,ID3DBlob** errors,compiler::ID3DXConstantTable** table){
    *shader=nullptr;*errors=nullptr;
    if(table)*table=nullptr;
    const auto result=D3DCompile(code,std::strlen(code),nullptr,nullptr,nullptr,function,profile,flags,0,shader,errors);
    (void)size;                    // counts the zero behind the text too
    if(SUCCEEDED(result)&&*errors){(*errors)->Release();*errors=nullptr;}                // warnings
    if(SUCCEEDED(result)&&table)*table=new compiler::Table(compiler::constants(
        static_cast<const std::uint32_t*>((*shader)->GetBufferPointer()),(*shader)->GetBufferSize()/4));
    return result;
}
