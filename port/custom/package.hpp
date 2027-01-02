/**
 * @file
 * The file of a custom song, `<name>.gcsong`: a ZIP with plain names.
 *
 * | Name | What it is |
 * |---|---|
 * | `song.json` | Title, artist, levels and so on, see About |
 * | `music.gcm`, `music.opus` or `music.wav` | The whole music, 44,100 samples a second, or 48,000 for Opus |
 * | `cover.png` or `cover.jpg` | The cover. May be missing |
 * | `title.png` | 1024 x 256: title and artist for the beginning of the song, white on nothing. Without it the game writes them |
 * | `simple.dat`, `normal.dat`, `hard.dat`, `extra.dat` | The charts in the form of the game. Extra may be missing |
 * | `simple_ext.dat` and so on | A second lane of notes. May be missing |
 * | `editor/...` | For an editor. The game does not look at it |
 *
 * It comes from outside, so nothing in it is trusted. Needs `windows.h` and the headers that `archive.hpp` uses before it.
 */
#pragma once
#include "check.hpp"
#include "../json.hpp"
#include "../launcher/archive.hpp"
#include <array>
#include <charconv>
#include <filesystem>
#include <fstream>
#include <memory>
namespace custom {
constexpr int kFormat=1;               ///< Version of the file that this build knows.
constexpr const char* kLevels[4]={"simple","normal","hard","extra"}; ///< Names of the difficulties.
/** What `song.json` says. */
struct About {
    std::string id,                    ///< Identifies the song for ever, whatever its file is called. 8 to 64 letters, digits and `-`.
        title,                         ///< Title, UTF-8.
        artist,                        ///< Artist, UTF-8.
        charter,                       ///< Who made the charts, UTF-8.
        tempo;                         ///< Beats per minute, as the song list shows them.
    int genre=7,                       ///< 1 anime and pop, 2 Vocaloid, 3 Touhou, 4 game music, 5 game, 6 variety, 7 original. Only kept: custom songs have a folder of their own.
        levels[4]{},                   ///< Level of each difficulty, 0 for none.
        volume=88,                     ///< Volume in percent.
        previewFrom=0,                 ///< Where the preview begins, in ms.
        previewTo=15000;               ///< Where it ends.
    double hitPart=.42;                ///< How much of the music is only heard when notes are hit, 0 to 0.8.
};
/** An open file of a song. Reads single files out of it. */
class Package {
    /** A file in the ZIP. */
    struct Entry {
        size_t way,                    ///< 0 as it is, 8 packed.
            check,                     ///< Its CRC-32.
            packed,                    ///< Bytes in the ZIP.
            size,                      ///< Bytes of the file.
            at;                        ///< Where its own head is.
    };
    std::ifstream in;                  ///< The ZIP.
    size_t all=0;                      ///< Its size.
    std::map<std::string,Entry> files; ///< What is in it.
    /** Reads bytes from a place. */
    std::string piece(size_t at,size_t n){
        if(at>all||n>all-at)refuse("the file is damaged");
        std::string s(n,0);
        in.clear();in.seekg(std::streamoff(at));
        if(!in.read(s.data(),std::streamsize(n)))refuse("the file cannot be read");
        return s;
    }
    /** A number in bytes, the lowest first. */
    static size_t number(const std::string& s,size_t at,int n){
        size_t v=0;
        if(at>s.size()||s.size()-at<size_t(n))refuse("the file is damaged");
        for(int i=n;i--;)v=v<<8|static_cast<unsigned char>(s[at+size_t(i)]);
        return v;
    }
public:
    /** Opens a file and reads its list. */
    explicit Package(const std::filesystem::path& file):in(file,std::ios::binary){
        std::error_code e;
        const auto size=std::filesystem::file_size(file,e);
        if(!in||e)refuse("the file cannot be read");
        if(size<100||size>(200u<<20))refuse("the file has an impossible size");
        all=size_t(size);
        const size_t tail=std::min<size_t>(all,65557);
        const auto last=piece(all-tail,tail);
        const auto end=last.rfind("PK\5\6");
        if(end==last.npos)refuse("this is no file of a custom song");
        const size_t n=number(last,end+10,2),length=number(last,end+12,4),begin=number(last,end+16,4);
        if(!n||n>2000||length>(1u<<20))refuse("the file is damaged");
        const auto list=piece(begin,length);
        for(size_t i=0,at=0;i<n;++i){
            if(number(list,at,4)!=0x02014b50)refuse("the file is damaged");
            const size_t name=number(list,at+28,2);
            if(number(list,at+8,2)&1)refuse("the file is locked with a password");
            const Entry f{number(list,at+10,2),number(list,at+16,4),number(list,at+20,4),number(list,at+24,4),number(list,at+42,4)};
            if(at+46+name>list.size())refuse("the file is damaged");
            files.try_emplace(list.substr(at+46,name),f);              // of two with the same name the first one counts
            at+=46+name+number(list,at+30,2)+number(list,at+32,2);
        }
    }
    /** Whether there is a file. */
    bool has(const std::string& name)const{return files.contains(name);}
    /** Reads a file. Stops when it is missing, or larger than it may be. */
    std::string read(const std::string& name,size_t most){
        const auto it=files.find(name);
        if(it==files.end())refuse(name+" is missing");
        const auto& f=it->second;
        if(f.size>most||f.packed>most+1000||(f.way!=0&&f.way!=8)||(!f.way&&f.packed!=f.size))refuse(name+" has an impossible size");
        const auto head=piece(f.at,30);
        if(number(head,0,4)!=0x04034b50)refuse("the file is damaged");
        auto bytes=piece(f.at+30+number(head,26,2)+number(head,28,2),f.packed);
        if(f.way)try{bytes=launch::Inflater(bytes.data(),f.packed,f.size).run();}catch(const launch::Broken&){refuse(name+" is damaged");}
        static const auto table=[]{std::array<unsigned,256> t{};for(unsigned i=0;i<256;++i){unsigned c=i;for(int b=8;b--;)c=c>>1^(c&1?0xedb88320u:0u);t[i]=c;}return t;}();
        unsigned crc=~0u;
        for(unsigned char c:bytes)crc=crc>>8^table[(crc^c)&255];
        if(size_t(~crc)!=f.check)refuse(name+" is damaged");
        return bytes;
    }
};
/** Bytes of a text. */
inline Bytes bytesOf(const std::string& s){return {reinterpret_cast<const unsigned char*>(s.data()),s.size()};}
/** Reads `song.json`. */
inline About about(Package& p){
    About a;
    Json j;
    const auto text=p.read("song.json",64<<10);
    try{j=JsonReader(text).read();}catch(const BadJson&){refuse("song.json is no JSON");}
    const auto whole=[&](const Json& v,const char* what,int least,int most,int other){
        if(v.value.empty())return other;
        int n=0;
        const auto r=std::from_chars(v.value.data(),v.value.data()+v.value.size(),n);
        if(r.ec!=std::errc{}||r.ptr!=v.value.data()+v.value.size()||n<least||n>most)refuse(std::string("song.json has an impossible number: ")+what);
        return n;
    };
    if(whole(j["format"],"format",1,1000000,0)!=kFormat)refuse("the song is of another format than this build knows");
    const auto words=[&](const char* name,size_t most,bool needed){
        auto s=j[name].value;
        for(char& c:s)if(static_cast<unsigned char>(c)<32)c=' ';
        while(!s.empty()&&s.back()==' ')s.pop_back();
        if(s.size()>most)refuse(std::string("song.json has a text that is too long: ")+name);
        if(!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),int(s.size()),nullptr,0)&&!s.empty())refuse(std::string("song.json has a text that is no UTF-8: ")+name);
        if(needed&&s.empty())refuse(std::string("song.json does not say: ")+name);
        return s;
    };
    a.id=words("id",64,true);a.title=words("title",200,true);a.artist=words("artist",200,false);a.charter=words("charter",200,false);a.tempo=words("tempo",12,false);
    if(a.id.size()<8||a.id.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-")!=a.id.npos)refuse("song.json has an impossible id");
    a.genre=whole(j["genre"],"genre",1,7,7);a.volume=whole(j["volume"],"volume",1,100,88);
    for(int i=0;i<4;++i)a.levels[i]=whole(j["levels"][kLevels[i]],"level",0,15,0);
    const auto& preview=j["preview"].items;
    if(preview.size()==2){
        a.previewFrom=whole(preview[0],"preview",0,600000,0);a.previewTo=whole(preview[1],"preview",0,600000,0);
        if(a.previewTo<a.previewFrom+2000)refuse("the preview of the song is too short");
    }
    a.hitPart=whole(j["hitsound"],"hitsound",0,80,42)/100.;
    return a;
}
/** A chart as the game gets it. */
struct Level {
    std::string chart,                 ///< The file `.dat`.
        more;                          ///< The file `_ext.dat`, or empty.
    Chart found;                       ///< What the check says about it.
};
/** Reads and checks one difficulty. */
inline Level level(Package& p,int n,const std::function<bool(const std::string&)>& model){
    Level l;
    const std::string name=kLevels[n];
    l.chart=p.read(name+".dat",16u<<20);
    if(p.has(name+"_ext.dat"))l.more=p.read(name+"_ext.dat",8u<<20);
    try{l.found=check(bytesOf(l.chart),bytesOf(l.more),model);}catch(Refused& r){r.why=name+": "+r.why;throw;}
    if(!l.found.notes)refuse(name+": the chart has no notes");
    return l;
}
}
