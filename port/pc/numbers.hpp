/**
 * @file
 * Numbers in a stream of bytes, for plays and for messages between players: seven bits in each byte, the lowest first, and the
 * eighth says that more follow.
 */
#pragma once
#include <cstdint>
#include <string>
#include <vector>
namespace pc {
/** Adds a number. */
inline void putNumber(std::vector<std::uint8_t>& out,unsigned v){
    for(;v>127;v>>=7)out.push_back(std::uint8_t(v|128));
    out.push_back(std::uint8_t(v));
}
/** Adds a number that may be negative. */
inline void putSigned(std::vector<std::uint8_t>& out,int v){putNumber(out,unsigned(v)<<1^unsigned(v>>31));}
/** Adds a short text: its length, then its bytes. */
inline void putText(std::vector<std::uint8_t>& out,const std::string& s){
    putNumber(out,unsigned(s.size()));
    out.insert(out.end(),s.begin(),s.end());
}
/** Takes numbers from a part of a stream. Never reads behind its end, whatever the bytes say. */
struct Taker {
    const std::uint8_t* from;      ///< The next byte.
    const std::uint8_t* to;        ///< The one behind the last.
    bool enough=true,              ///< There were enough bytes.
        good=true;                 ///< They made sense.
    /** A byte. */
    unsigned byte(){if(from==to){enough=false;return 0;}return *from++;}
    /** A number. */
    unsigned number(){
        unsigned v=0;
        for(int shift=0;shift<35;shift+=7){
            const unsigned b=byte();
            if(!enough)return 0;
            if(shift==28&&b>15)break;
            v|=(b&127)<<shift;
            if(b<128)return v;
        }
        good=false;
        return 0;
    }
    /** A number that may be negative. */
    int either(){const unsigned v=number();return int(v>>1^(0u-(v&1)));}
    /** A text of `most` bytes or less. */
    std::string text(size_t most){
        const size_t size=number();
        if(!enough||!good)return {};
        if(size>most){good=false;return {};}
        if(size>size_t(to-from)){enough=false;return {};}
        from+=size;
        return {from-size,from};
    }
    /** Whether everything was there and made sense. */
    bool fine()const{return enough&&good;}
};
}
