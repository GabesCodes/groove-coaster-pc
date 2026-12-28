/**
 * @file
 * Reads JSON that comes from outside, for the launcher and for the PC edition. Nothing in it is trusted: neither its form, nor how deep it
 * goes, nor how many values it has.
 */
#pragma once
#ifndef NOMINMAX
/** Keeps the macros min and max of Windows out of the standard library. */
#define NOMINMAX
#endif
#include <windows.h>
#include <algorithm>
#include <charconv>
#include <cstring>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>
/** Thrown when a text is not JSON, or has more in it than anybody would send. */
struct BadJson : std::runtime_error {
    /** Makes one. */
    BadJson():runtime_error("bad JSON"){}
};
/** A value of JSON. Numbers, `true`, `false` and `null` stay as they are written. */
struct Json {
    std::string value;                 ///< Text of a string or of a plain value.
    std::map<std::string,Json> fields; ///< Members of an object.
    std::vector<Json> items;           ///< Items of a list.
    /** Gets a member.
     * @param key  Its name.
     * @return The member, or an empty value. */
    const Json& operator[](const std::string& key) const {
        static const Json none;
        const auto at=fields.find(key);
        return at==fields.end()?none:at->second;
    }
};
/** Reads JSON. */
class JsonReader {
    const std::string& s;              ///< The text.
    size_t at=0;                       ///< Next character.
    int left=200000;                   ///< Values that may still come. Each takes far more memory than its text.
    /** Stops, because the text is not JSON. */
    [[noreturn]] static void fail(){throw BadJson();}
    /** Passes over white space.
     * @return The next character. */
    char next(){
        while(at<s.size()&&std::strchr(" \t\r\n",s[at])&&s[at])++at;
        if(at>=s.size())fail();
        return s[at];
    }
    /** Reads four hexadecimal digits.
     * @return Their value. */
    unsigned four(){
        unsigned n=0;
        if(at+4>s.size())fail();
        const auto r=std::from_chars(s.data()+at,s.data()+at+4,n,16);
        if(r.ec!=std::errc{}||r.ptr!=s.data()+at+4)fail();
        at+=4;return n;
    }
    /** Reads a string.
     * @return Its text in UTF-8. */
    std::string string(){
        std::string out;
        if(next()!='"')fail();
        for(++at;;){
            if(at>=s.size())fail();
            const char c=s[at++];
            if(c=='"')return out;
            if(c!='\\'){out+=c;continue;}
            if(at>=s.size())fail();
            const char e=s[at++];
            if(e=='u'){
                wchar_t w[2]={wchar_t(four())};
                int n=1;
                if(w[0]>=0xd800&&w[0]<0xdc00&&s.compare(at,2,"\\u")==0){at+=2;w[n++]=wchar_t(four());}
                char part[8];
                out.append(part,size_t(WideCharToMultiByte(CP_UTF8,0,w,n,part,sizeof part,nullptr,nullptr)));
            }else if(const char* p=std::strchr("n\nt\tr\rb\bf\f",e);p&&std::strchr("ntrbf",e))out+=p[1];
            else out+=e;
        }
    }
public:
    /** Begins at the start of a text.
     * @param source  The text. It has to stay as long as the reader. */
    explicit JsonReader(const std::string& source):s(source){}
    /** Reads one value with everything in it.
     * @param depth  How many values are around it.
     * @return The value. */
    Json read(int depth=0){
        Json out;
        if(depth>40||--left<0)fail();
        const char c=next();
        if(c=='"'){out.value=string();return out;}
        if(c=='{'||c=='['){
            const char end=c=='{'?'}':']';
            ++at;
            if(next()==end){++at;return out;}
            for(;;){
                if(c=='{'){
                    next();
                    auto key=string();
                    if(next()!=':')fail();
                    ++at;
                    out.fields[key]=read(depth+1);
                }else out.items.push_back(read(depth+1));
                const char d=next();
                ++at;
                if(d==end)return out;
                if(d!=',')fail();
            }
        }
        const auto end=std::min(s.find_first_of(",]} \t\r\n",at),s.size());
        out.value=s.substr(at,end-at);
        if(out.value.empty())fail();
        at=end;return out;
    }
};
