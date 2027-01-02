/**
 * @file
 * SongCheck.exe looks through custom songs and charts without the game, with the same code as the game.
 *
 *     SongCheck <song.gcsong>...            what is in it, or why it cannot be used
 *     SongCheck --charts <list.txt>         a line for each chart named in the list. Its `_ext.dat` is looked for beside it
 *     SongCheck --sound <song> <level> <f>  writes the two tracks of a difficulty, 0 to 3, as <f>_BGM.wav and <f>_SHOT.wav
 *
 * The models are those of the folders in `GC471_GAME_DIR` and `GC474_DIFF_DIR`.
 */
/** Keeps the macros min and max of Windows out of the standard library. */
#define NOMINMAX
#include <windows.h>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <vector>
#include "custom/package.hpp"
#include "custom/sound.hpp"
namespace fs=std::filesystem;
/** The names of all models and motions, in small letters. */
static std::set<std::string> models(){
    std::set<std::string> out;
    for(auto [name,below]:std::initializer_list<std::pair<const wchar_t*,const wchar_t*>>{{L"GC471_GAME_DIR",L"data/model"},{L"GC474_DIFF_DIR",L"model"}}){
        wchar_t path[MAX_PATH]{};
        std::error_code e;
        if(GetEnvironmentVariableW(name,path,MAX_PATH))for(auto& f:fs::directory_iterator(fs::path(path)/below,e)){
            auto s=f.path().filename().string();
            for(char& c:s)c=char(std::tolower(static_cast<unsigned char>(c)));
            out.insert(s);
        }
    }
    return out;
}
/**
 * Reads a whole file.
 * @param p  The file.
 * @return Its bytes. Empty when it is missing.
 */
static std::string content(const fs::path& p){std::ifstream in(p,std::ios::binary);return {std::istreambuf_iterator<char>(in),{}};}
/**
 * Where Windows starts the program.
 * @param n  How many words the command line has.
 * @param v  These words.
 * @return 0 when everything was as it should be.
 */
int wmain(int n,wchar_t** v){
    const auto known=models();
    const auto there=[&](std::string s){for(char& c:s)c=char(std::tolower(static_cast<unsigned char>(c)));return known.contains(s);};
    int bad=0;
    if(n==3&&!wcscmp(v[1],L"--charts")){
        std::ifstream list{fs::path(v[2])};
        for(std::string line;std::getline(list,line);){
            const fs::path p(std::u8string(line.begin(),line.end()));
            auto more=p;more.replace_filename(p.stem().wstring()+L"_ext.dat");
            const auto a=content(p),b=content(more);
            try{const auto c=custom::check(custom::bytesOf(a),custom::bytesOf(b),there);printf("ok\t%s\t%d notes, %.1f s, sum %08x\n",p.filename().string().c_str(),c.notes,c.duration,c.sum);}
            catch(const custom::Refused& r){++bad;printf("no\t%s\t%s\n",p.filename().string().c_str(),r.why.c_str());}
        }
        return bad>0;
    }
    if(n==5&&!wcscmp(v[1],L"--sound"))try{
        custom::Package p(v[2]);
        const auto a=custom::about(p);
        const auto l=custom::level(p,_wtoi(v[3])&3,there);
        std::string name;
        for(const char* one:custom::kMusic)if(name.empty()&&p.has(one))name=one;
        auto music=custom::music(name,custom::bytesOf(p.read(name,120u<<20)));
        const auto hits=custom::takeHits(music,l.found.hits,a.hitPart);
        for(auto [s,end]:std::initializer_list<std::pair<const custom::Samples*,const wchar_t*>>{{&music,L"_BGM.wav"},{&hits,L"_SHOT.wav"}}){const auto f=custom::waveFile(*s);std::ofstream(std::wstring(v[4])+end,std::ios::binary).write(f.data(),std::streamsize(f.size()));}
        printf("%u samples\n",unsigned(music.size()/2));
        return 0;
    }catch(const custom::Refused& r){printf("no: %s\n",r.why.c_str());return 1;}
    for(int i=1;i<n;++i)try{
        custom::Package p(v[i]);
        const auto a=custom::about(p);
        const auto music=std::find_if(std::begin(custom::kMusic),std::end(custom::kMusic),[&](auto* m){return p.has(m);});
        if(music==std::end(custom::kMusic))custom::refuse("the music is missing");
        custom::lookAtMusic(*music,custom::bytesOf(p.read(*music,100u<<20)));
        std::string levels;
        for(int k=0;k<4;++k){
            if(!p.has(std::string(custom::kLevels[k])+".dat")){if(k<3)custom::refuse(std::string(custom::kLevels[k])+": the chart is missing");continue;}
            if(!a.levels[k])custom::refuse(std::string("song.json has no level for: ")+custom::kLevels[k]);
            const auto l=custom::level(p,k,there);
            char line[160];
            sprintf_s(line,"  %s: level %d, %d notes, %.1f s, sum %08x\n",custom::kLevels[k],a.levels[k],l.found.notes,l.found.duration,l.found.sum);
            levels+=line;
        }
        printf("ok\t%s\t%s\n%s",a.title.c_str(),a.id.c_str(),levels.c_str());
    }catch(const custom::Refused& r){++bad;printf("no\t%ls\t%s\n",fs::path(v[i]).filename().c_str(),r.why.c_str());}
    return bad>0;
}
