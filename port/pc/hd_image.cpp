/**
 * @file
 * Reading and shrinking the pictures of an HD pack, see `hd_image.hpp`.
 */
#include "hd_image.hpp"
#ifndef NOMINMAX
/** Keeps `windows.h` from defining `min` and `max`. */
#define NOMINMAX
#endif
#include <windows.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <algorithm>
#include <array>
#include <cstring>
#include <fstream>
#include <stdexcept>
#pragma comment(lib,"windowscodecs.lib")
using Microsoft::WRL::ComPtr;

namespace pc {
struct HdReader::Tools {
    HRESULT com=CoInitializeEx(nullptr,COINIT_MULTITHREADED); ///< Whether COM has to be ended.
    ComPtr<IWICImagingFactory> factory; ///< Makes decoders.
};
HdReader::HdReader():tools(new Tools){
    CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&tools->factory));
}
HdReader::~HdReader(){
    tools->factory.Reset();
    if(SUCCEEDED(tools->com))CoUninitialize();
    delete tools;
}
/** Throws when a PNG file is not complete and undamaged. Windows shows what it can of such a file and says nothing. */
static void checkPng(std::span<const char> file){
    static constexpr unsigned char mark[8]={0x89,'P','N','G','\r','\n',0x1a,'\n'};
    if(file.size()<8||memcmp(file.data(),mark,8))throw std::runtime_error("it is no PNG file");
    const auto number=[&](size_t at){std::uint32_t v=0;for(size_t i=0;i<4;++i)v=v<<8|std::uint8_t(file[at+i]);return v;};
    for(size_t at=8;at+12<=file.size();){                              // length, name, content and checksum of each part
        const size_t size=number(at);
        if(size>file.size()-at-12||crc32(file.subspan(at+4,size+4))!=number(at+8+size))break;
        if(!memcmp(&file[at+4],"IEND",4))return;
        at+=size+12;
    }
    throw std::runtime_error("the file is damaged");
}
HdPixels HdReader::read(const std::filesystem::path& file,unsigned width,unsigned height,HdRect part){
    const auto need=[](HRESULT h,const char* what){if(FAILED(h))throw std::runtime_error(what);};
    if(!tools->factory)throw std::runtime_error("Windows cannot read pictures");
    std::error_code e;
    const auto size=std::filesystem::file_size(file,e);
    if(e)throw std::runtime_error("the file is missing");
    if(size>64*1024*1024)throw std::runtime_error("the file is too large");
    std::vector<char> bytes(static_cast<size_t>(size));
    std::ifstream in(file,std::ios::binary);
    if(!in.read(bytes.data(),std::streamsize(bytes.size())))throw std::runtime_error("the file cannot be read");
    in.close();
    checkPng(bytes);
    ComPtr<IWICStream> stream;
    ComPtr<IWICBitmapDecoder> decoder;
    ComPtr<IWICBitmapFrameDecode> frame;
    ComPtr<IWICFormatConverter> plain;
    GUID kind{};
    UINT w=0,h=0;
    need(tools->factory->CreateStream(&stream),"no memory");
    need(stream->InitializeFromMemory(reinterpret_cast<BYTE*>(bytes.data()),DWORD(bytes.size())),"no memory");
    need(tools->factory->CreateDecoderFromStream(stream.Get(),nullptr,WICDecodeMetadataCacheOnDemand,&decoder),"it is no picture");
    need(decoder->GetContainerFormat(&kind),"it is no picture");
    if(kind!=GUID_ContainerFormatPng)throw std::runtime_error("it is no PNG file");
    need(decoder->GetFrame(0,&frame),"it is damaged");
    need(frame->GetSize(&w,&h),"it is damaged");
    if(w!=width||h!=height||w>kHdLargest||h>kHdLargest)throw std::runtime_error("it has another size than the index says");
    need(tools->factory->CreateFormatConverter(&plain),"no converter");
    need(plain->Initialize(frame.Get(),GUID_WICPixelFormat32bppBGRA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom),"its colors are unknown");
    if(!part.width)part={0,0,int(w),int(h)};
    if(part.x<0||part.y<0||part.width<1||part.height<1||part.x+part.width>int(w)||part.y+part.height>int(h))throw std::runtime_error("a part lies outside");
    HdPixels out{unsigned(part.width),unsigned(part.height),{}};
    out.dots.resize(size_t(out.width)*out.height);
    const WICRect where{part.x,part.y,part.width,part.height};
    need(plain->CopyPixels(&where,out.width*4,UINT(out.bytes()),reinterpret_cast<BYTE*>(out.dots.data())),"it is damaged");
    return out;
}
HdPixels halved(const HdPixels& from){
    HdPixels out{std::max(1u,from.width/2),std::max(1u,from.height/2),{}};
    out.dots.resize(size_t(out.width)*out.height);
    for(unsigned y=0;y<out.height;++y){
        const auto* a=&from.dots[size_t(std::min(2*y,from.height-1))*from.width];
        const auto* b=&from.dots[size_t(std::min(2*y+1,from.height-1))*from.width];
        auto* to=&out.dots[size_t(y)*out.width];
        for(unsigned x=0;x<out.width;++x){
            const unsigned x0=std::min(2*x,from.width-1),x1=std::min(2*x+1,from.width-1);
            const std::uint32_t c[4]={a[x0],a[x1],b[x0],b[x1]};
            if((c[0]&c[1]&c[2]&c[3])>>24==255){                         // the usual case: solid
                std::uint32_t odd=0x00020002,even=2;                   // red and blue together, then green
                for(const auto v:c){odd+=v&0xff00ff;even+=v>>8&255;}
                to[x]=0xff000000|(odd>>2&0xff00ff)|(even>>2&255)<<8;
                continue;
            }
            unsigned sum[4]{};
            for(const auto v:c){const unsigned alpha=v>>24;sum[3]+=alpha;for(int i=0;i<3;++i)sum[i]+=(v>>(8*i)&255)*alpha;}
            if(!sum[3]){to[x]=c[0]&0xffffff;continue;}
            std::uint32_t mixed=(sum[3]+2)/4<<24;
            for(int i=0;i<3;++i)mixed|=std::min(255u,(sum[i]+sum[3]/2)/sum[3])<<(8*i);
            to[x]=mixed;
        }
    }
    return out;
}
std::vector<HdPixels> levelsOf(HdPixels picture,int first,bool all){
    for(;first>0&&picture.width>1&&picture.height>1;--first)picture=halved(picture);
    std::vector<HdPixels> out;
    out.push_back(std::move(picture));
    while(all&&(out.back().width>1||out.back().height>1))out.push_back(halved(out.back()));
    // From the smallest one up: what is invisible takes the color of the level below, where neighbors are mixed in.
    for(size_t n=out.size()-1;n-->0;){
        auto& level=out[n];
        const auto& less=out[n+1];
        for(unsigned y=0;y<level.height;++y)for(unsigned x=0;x<level.width;++x){
            auto& dot=level.dots[size_t(y)*level.width+x];
            if(!(dot>>24))dot=less.dots[size_t(std::min(y/2,less.height-1))*less.width+std::min(x/2,less.width-1)]&0xffffff;
        }
    }
    return out;
}
std::uint32_t crc32(std::span<const char> bytes,std::uint32_t before){
    // Eight bytes at a time, with a table for each of them.
    static const auto table=[]{
        std::array<std::array<std::uint32_t,256>,8> t{};
        for(std::uint32_t i=0;i<256;++i){
            std::uint32_t c=i;
            for(int k=0;k<8;++k)c=c&1?0xedb88320u^c>>1:c>>1;
            t[0][i]=c;
        }
        for(size_t i=0;i<256;++i)for(size_t k=1;k<8;++k)t[k][i]=t[0][t[k-1][i]&255]^t[k-1][i]>>8;
        return t;
    }();
    std::uint32_t c=~before;
    size_t at=0;
    for(;at+8<=bytes.size();at+=8){
        std::uint32_t a,b;
        memcpy(&a,&bytes[at],4);memcpy(&b,&bytes[at+4],4);
        a^=c;
        c=table[7][a&255]^table[6][a>>8&255]^table[5][a>>16&255]^table[4][a>>24]^table[3][b&255]^table[2][b>>8&255]^table[1][b>>16&255]^table[0][b>>24];
    }
    for(;at<bytes.size();++at)c=table[0][(c^std::uint8_t(bytes[at]))&255]^c>>8;
    return ~c;
}
}
