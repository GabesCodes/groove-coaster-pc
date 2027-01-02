/**
 * @file
 * Reads title, artist and cover out of a sound file: FLAC and MP3 (ID3v2.2 to 2.4). Other kinds are left to Windows.
 * The file comes from anywhere, so every length is checked.
 */
#pragma once
#include <windows.h>
#include <algorithm>
#include <string>
namespace editor {
/** What stands in a sound file about its song. UTF-8, empty when it is not there. */
struct Tags {std::string title,artist,cover;};
/** UTF-8 from a text of a file in another alphabet. */
inline std::string textFrom(const std::string& s,int kind){         // 0 Latin, 1 UTF-16 with a mark, 2 UTF-16 with the higher byte first, 3 UTF-8
    std::wstring w;
    if(kind==3){auto t=s;while(!t.empty()&&!t.back())t.pop_back();return t.substr(0,t.find('\0'));}
    if(kind==0){for(unsigned char c:s)w+=wchar_t(c);}
    else{
        bool big=kind==2;
        size_t at=0;
        if(s.size()>1&&kind==1){const unsigned m=static_cast<unsigned char>(s[0])<<8|static_cast<unsigned char>(s[1]);if(m==0xfeff){big=true;at=2;}else if(m==0xfffe)at=2;}
        for(;at+1<s.size();at+=2){const unsigned a=static_cast<unsigned char>(s[at]),b=static_cast<unsigned char>(s[at+1]);w+=wchar_t(big?a<<8|b:b<<8|a);}
    }
    w=w.substr(0,w.find(L'\0'));
    std::string o(w.size()*3,0);
    o.resize(size_t(WideCharToMultiByte(CP_UTF8,0,w.data(),int(w.size()),o.data(),int(o.size()),nullptr,nullptr)));
    return o;
}
/** Reads them. */
inline Tags tagsOf(const std::string& f){
    Tags out;
    const auto byte=[&](size_t i){return i<f.size()?unsigned(static_cast<unsigned char>(f[i])):0u;};
    const auto big=[&](size_t i,int n){unsigned v=0;for(int k=0;k<n;++k)v=v<<8|byte(i+size_t(k));return v;};
    const auto low=[&](size_t i){return byte(i)|byte(i+1)<<8|byte(i+2)<<16|byte(i+3)<<24;};
    if(f.compare(0,4,"fLaC")==0){
        for(size_t at=4;at+4<f.size();){
            const unsigned kind=byte(at)&127,size=big(at+1,3);
            const bool last=(byte(at)&128)!=0;
            size_t p=at+4;
            const size_t end=std::min(f.size(),p+size);
            if(kind==4&&size>8){
                p+=4+size_t(low(p));
                for(unsigned n=low(p),i=(p+=4,0);i<n&&p+4<=end;++i){
                    const size_t k=low(p);
                    p+=4;
                    if(k>end-std::min(p,end))break;
                    auto t=f.substr(p,k);
                    p+=k;
                    const auto eq=t.find('=');
                    if(eq==t.npos)continue;
                    auto name=t.substr(0,eq);
                    for(char& c:name)if(c>='a'&&c<='z')c=char(c-32);
                    if(name=="TITLE"&&out.title.empty())out.title=t.substr(eq+1);
                    if(name=="ARTIST"){if(!out.artist.empty())out.artist+=", ";out.artist+=t.substr(eq+1);}
                }
            }
            if(kind==6&&size>32&&out.cover.empty()){
                p+=4;p+=4+size_t(big(p,4));p+=4+size_t(big(p,4))+16;
                const size_t k=big(p,4);
                p+=4;
                if(p<end&&k<=end-p)out.cover=f.substr(p,k);
            }
            if(last||end<=at)break;
            at=at+4+size;
        }
    }else if(f.compare(0,3,"ID3")==0){
        const unsigned version=byte(3);
        const auto seven=[&](size_t i){return byte(i)<<21|byte(i+1)<<14|byte(i+2)<<7|byte(i+3);};
        const size_t end=std::min(f.size(),size_t(seven(6))+10),head=version==2?6:10;
        size_t at=10;
        if(byte(5)&64&&version>2)at+=version==4?seven(10):big(10,4)+4;
        while(at+head<end&&byte(at)){
            const auto id=f.substr(at,version==2?3:4);
            const size_t size=version==2?big(at+3,3):version==4?seven(at+4):big(at+4,4),p=at+head;
            if(!size||size>end-p)break;
            const int kind=int(byte(p));
            if(id=="TIT2"||id=="TT2")out.title=textFrom(f.substr(p+1,size-1),kind);
            if(id=="TPE1"||id=="TP1")out.artist=textFrom(f.substr(p+1,size-1),kind);
            if((id=="APIC"||id=="PIC")&&out.cover.empty()){
                size_t q=p+1;
                if(id=="PIC")q+=3;else{while(q<p+size&&f[q])++q;++q;}
                ++q;                                                   // what kind of picture it is
                if(kind==1||kind==2){while(q+1<p+size&&(f[q]||f[q+1]))q+=2;q+=2;}else{while(q<p+size&&f[q])++q;++q;}
                if(q<p+size)out.cover=f.substr(q,p+size-q);
            }
            at=p+size;
        }
    }
    const auto valid=[](std::string& s){while(!s.empty()&&static_cast<unsigned char>(s.back())<=32)s.pop_back();if(s.size()>180||(!s.empty()&&!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),int(s.size()),nullptr,0)))s.clear();};
    valid(out.title);valid(out.artist);
    return out;
}
}
