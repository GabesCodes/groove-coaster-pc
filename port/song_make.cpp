/**
 * @file
 * SongMake.exe does from a command line what the editor of custom songs does, for tests:
 *
 *     SongMake --pulse <sound file>...          tempo and first bar line that are found
 *     SongMake --new <sound file> <out.gcsong>  a whole song by itself: tempo, sections, stage and the notes of all difficulties
 *     SongMake --again <in.gcsong> <out>        opens a song and saves it
 *     SongMake --scene <n> <sound file> <out>   the same as --new, but one scenery for the whole song, for pictures of it
 *     SongMake --clicks <tempo> <first> <out>   a WAV with clicks at known times, to measure #editor::kPulseLate
 *     SongMake --look <list.txt>                opens every song of a list and says what came of it
 *     SongMake --wild <seed> <count> [folder]   random songs: every chart has to pass the game's check. Keeps the first ones in the folder
 *     SongMake --parts <file> [tempo] [shift]   the parts of a song: first bar, energy, and i for intro or c for chorus
 *     SongMake --easier <file> <tempo> <notes> <out>   SIMPLE and NORMAL out of the notes of a HARD chart
 *     SongMake --live <in.gcsong> <out>         the same without music, as the live picture gets it
 *     SongMake --packed <sound file>               how far the packed music is from the music, in dB
 */
/** Keeps the macros min and max of Windows out of the standard library. */
#define NOMINMAX
#include <windows.h>
#include <shlwapi.h>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <thread>
#include <utility>
#include <vector>
#include "custom/package.hpp"
#include "editor/files.hpp"
using namespace editor;
/**
 * Fills all four difficulties.
 * @param s     The song.
 * @param w     Its music.
 * @param seed  Another number makes other notes.
 */
static void fill(Song& s,const Sound& w,unsigned seed){
    const auto slots=slotsOf(w.heard,s.tempo,s.shift(),s.bars()*16);
    const auto parts=findParts(w.heard,s.tempo,s.shift(),s.bars());
    for(int d=0;d<4;++d)s.notes[d]=draft(s,slots,parts,d,seed);
}
/**
 * Says what a song is like.
 * @param s  The song.
 */
static void tell(const Song& s){
    printf("%s | %s | %.3f BPM, first %.3f s, shift %.3f s, %d bars, %.1f s\n",s.title.c_str(),s.artist.c_str(),s.tempo,s.first,s.shift(),s.bars(),s.end);
    for(auto& x:s.sections)printf("  bar %d %s: %s, %s, energy %d move %d\n",x.bar,x.name.c_str(),x.from.empty()?sceneName(x.scene):x.from.c_str(),kPalettes[x.palette],x.energy,x.move);
    for(int d=0;d<4;++d){
        std::map<char,int> k;
        for(auto& n:s.notes[d])++k[n.kind];
        printf("  %s %d: %d notes, %.2f a second, %u problems, ",kLevelNames[d],levelOf(s,d),countNotes(s.notes[d]),density(s,d),unsigned(problemsOf(s,d).size()));
        for(auto& [c,n]:k)printf("%c%d ",c,n);
        for(auto& p:problemsOf(s,d))printf("\n    bar %d: %s",p.at/kBar+1,p.why.c_str());
        printf("\n");
    }
}
/**
 * Where Windows starts the program.
 * @param n  How many words the command line has.
 * @param v  These words.
 * @return 0 when everything was as it should be.
 */
int wmain(int n,wchar_t** v){
    CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    const auto began=std::chrono::steady_clock::now();
    const std::wstring what=n>1?v[1]:L"";
    try{
        wchar_t g[MAX_PATH]{},u[MAX_PATH]{};
        GetEnvironmentVariableW(L"GC471_GAME_DIR",g,MAX_PATH);GetEnvironmentVariableW(L"GC474_DIFF_DIR",u,MAX_PATH);
        ArcadeShelf::get().use(g,u);
        Song s;
        Sound w;
        if(what==L"--pulse")for(int i=2;i<n;++i){
            const auto m=readMusic(v[i]);
            const auto h=listen(m);
            const auto p=findPulse(h);
            printf("%ls\t%.3f\t%.4f\t%.2f\n",fs::path(v[i]).filename().c_str(),p.tempo,p.first,p.sure);
        }else if(what==L"--parts"&&n>=3){                                // file, tempo, seconds before the file
            const auto h=listen(readMusic(v[2]));
            const auto q=n>3?Pulse{_wtof(v[3]),0,1}:findPulse(h);
            const double shift=n>4?_wtof(v[4]):-q.first;
            for(auto& f:findParts(h,q.tempo,shift,int((double(h.beat.size())*kHop/kRate+shift)*q.tempo/240+.98)))printf("%d:%.2f:%c ",f.bar,f.energy,"-ic"[f.kind]);
            printf("\n");
        }else if(what==L"--easier"&&n==6){                              // sound file, tempo, a file with the notes of HARD, where the three levels go
            const auto h=listen(readMusic(v[2]));
            s.tempo=_wtof(v[3]);s.end=double(h.beat.size())*kHop/kRate;
            s.notes[2]=textNotes(content(v[4]));
            const auto parts=findParts(h,s.tempo,0,s.bars());
            s.sections=planStage(s,parts);
            const auto slots=slotsOf(h,s.tempo,0,s.bars()*16);
            for(int d=1;d>=0;--d)s.notes[d]=easier(s,slots,parts,s.notes[d+1],d);
            writeWhole(v[5],notesText(s.notes[0])+"\n"+notesText(s.notes[1])+"\n"+notesText(s.notes[2]));
            printf("%u %u problems\n",unsigned(problemsOf(s,0).size()),unsigned(problemsOf(s,1).size())); for(int d:{0,1,2})for(auto& q:problemsOf(s,d))printf("%d bar %d: %s\n",d,q.at/kBar+1,q.why.c_str());
        }else if((what==L"--new"&&n>=4)||(what==L"--scene"&&n==5)){
            const int at=what==L"--new"?2:3;
            newSong(v[at],s,w);
            fill(s,w,1);
            if(at==3){int k=0;for(auto& x:s.sections){x.scene=_wtoi(v[2]);x.palette=k%10;x.energy=k%3;x.move=k%4;x.camera=1;++k;}}
            tell(s);
            const auto c=chartsOf(s);
            printf("  stage: %u objects, %u models\n",unsigned(c.props),unsigned(c.models));
            writeWhole(v[at+1],packSong(s,w,false));
        }else if(what==L"--again"&&n==4){openSong(v[2],s,w);tell(s);writeWhole(v[3],packSong(s,w,false));}
        else if(what==L"--live"&&n==4){openSong(v[2],s,w);const auto c=chartsOf(s,true);printf("%u objects, %u models of %u\n",unsigned(c.props),unsigned(c.models),unsigned(c.wanted));writeWhole(v[3],packLive(s));}
        else if(what==L"--look"&&n==3){
            std::ifstream list{fs::path(v[2])};
            int good=0,bad=0;
            for(std::string line;std::getline(list,line);){
                const auto from=std::chrono::steady_clock::now();
                struct Slow {const std::string& l;std::chrono::steady_clock::time_point f;~Slow(){const double t=std::chrono::duration<double>(std::chrono::steady_clock::now()-f).count();if(t>1.5)printf("slow\t%s\t%.1f s\n",l.c_str(),t);fflush(stdout);}} slow{line,from};
                try{openSong(fs::path(std::u8string(line.begin(),line.end())),s,w);const auto c=chartsOf(s,true);for(int d=0;d<4;++d)custom::check(custom::bytesOf(c.dat[d]),custom::bytesOf(c.ext[d]),[](auto&){return true;});problemsOf(s,2);++good;}
                catch(const Trouble& t){++bad;printf("no\t%s\n",t.why.c_str());}
                catch(const custom::Refused& r){printf("WRONG\t%s: %s\n",line.c_str(),r.why.c_str());return 3;}
            }
            printf("%d opened, %d refused\n",good,bad);
        }else if(what==L"--wild"&&n>=4){
            std::set<std::string> models;
            for(auto [name,below]:{std::pair{L"GC471_GAME_DIR",L"data/model"},std::pair{L"GC474_DIFF_DIR",L"model"}}){wchar_t p[MAX_PATH]{};std::error_code e;if(GetEnvironmentVariableW(name,p,MAX_PATH))for(auto& f:fs::directory_iterator(fs::path(p)/below,e)){auto x=f.path().filename().string();for(char& c:x)c=char(std::tolower(static_cast<unsigned char>(c)));models.insert(x);}}
            std::mt19937 dice(unsigned(_wtoi(v[2])));
            const auto any=[&](int k){return int(dice()%unsigned(k));};
            size_t most=0,mostModels=0,bytes=0,object=size_t(_wtoi(v[2])-1)*71;
            for(int i=0;i<_wtoi(v[3]);++i){
                s=Song{};
                s.id=freshId();s.title="Wild "+std::to_string(i);
                s.tempo=any(3)?40+any(260):40+any(26000)/100.;s.end=12+any(400);s.sound=any(300)/100.;s.first=any(200)/100.;s.settle();
                for(int b=0;b<s.bars();b+=1+any(any(3)?24:3)){Section x;x.bar=b;x.scene=any(kSceneCount);x.palette=any(kPaletteCount);x.energy=any(3);x.camera=any(kCameraCount);x.move=any(kMoveCount);x.enter=any(ENTERS);x.pattern=any(9)-1;x.seed=dice();
                    for(int k=any(3)?any(4):any(13);k--;){Layer l;l.object=kObjects[object++%std::size(kObjects)].name;l.way=any(WAYS);l.size=any(5);l.amount=any(3);l.color=any(6);l.motion=any(5);l.lines=any(4);x.extra.push_back(l);}
                    if(!any(4)){const auto& a=kArcade[any(kArcadeCount)];x.from=a.chart;x.take=any(3)?a.takes[any(3)]:any(200);x.tinted=any(2);}
                    s.sections.push_back(x);}
                for(int k=any(60);k--;){
                    Moment m{any(std::max(1,int(s.place(s.end)))),12+any(any(4)?400:64*kBeat-12),any(Moment::KINDS),any(6),any(3),""};
                    if(m.kind==Moment::TEXT){static constexpr const char* words[]={"HELLO WORLD","ゴゴゴゴ","a|b|c","","|","0123456789 ABCDEFGHIJKLMNOPQRSTUVWXYZ","オラオラ!?","\xc3\xa9"};m.object=words[any(8)];}
                    else if(showsObject(m.kind)&&any(4))m.object=kObjects[object++%std::size(kObjects)].name;
                    s.moments.push_back(m);
                }
                std::stable_sort(s.moments.begin(),s.moments.end(),[](auto& a,auto& b){return a.at<b.at;});
                for(auto& all:s.notes){
                    std::set<int> used;
                    for(int k=any(900);k--;){Note q{any(std::max(1,int(s.place(s.end))))};q.kind="oxSDHCVWBa"[any(10)];q.dir=q.kind=='D'?any(3):q.kind=='S'||q.kind=='V'?any(8):0;if(isLong(q.kind))q.len=6+any(any(4)?200:kHeld-6);q.fly=any(9)==0;if(s.seconds(q.at+q.len)<=s.end&&used.insert(q.at).second)all.push_back(q);}
                    sortNotes(all);
                }
                const auto c=chartsOf(s,true);
                most=std::max(most,c.props);mostModels=std::max(mostModels,c.models);
                for(int d=0;d<4;++d){
                    bytes=std::max(bytes,c.dat[d].size());
                    try{const auto f=custom::check(custom::bytesOf(c.dat[d]),custom::bytesOf(c.ext[d]),[&](std::string m){for(char& x:m)x=char(std::tolower(static_cast<unsigned char>(x)));return models.contains(m);});
                        // what is read again has to be what was written
                        Stage again;
                        const auto back=readChart(c.dat[d],c.ext[d],again);
                        int off=0;
                        if(std::abs(s.tempo-std::round(s.tempo))<1e-9&&!c.shortened){if(back.size()!=s.notes[d].size())off=1000000;else for(size_t k=0;k<back.size();++k){const auto& a=back[k];const auto& b=s.notes[d][k];if(a.at!=b.at||a.kind!=b.kind||a.dir!=b.dir||a.fly!=(b.fly&&(b.kind=='o'||b.kind=='x'))||std::abs(a.len-b.len)>1)++off;}}
                        if(off){for(size_t k=0;k<std::min(back.size(),s.notes[d].size());++k)if(const auto& a=back[k];a.at!=s.notes[d][k].at||a.kind!=s.notes[d][k].kind||a.dir!=s.notes[d][k].dir||std::abs(a.len-s.notes[d][k].len)>1)printf("  %s/%d instead of %s/%d\n",notesText({a}).c_str(),a.dir,notesText({s.notes[d][k]}).c_str(),s.notes[d][k].dir);printf("WRONG song %d, difficulty %d: %d notes came back in another way (tempo %g)\n",i,d,off,s.tempo);return 3;}
                        if(f.notes<0)return 3;
                    }catch(const custom::Refused& r){
                        Maker m(s);                                    // where it comes from
                        for(auto& q:m.result().props)for(auto& k:q.move)if(!(std::abs(k.v.x)+std::abs(k.v.y)+std::abs(k.v.z)<9e4)){printf("  %s moves to %g %g %g at %g\n",q.model.c_str(),k.v.x,k.v.y,k.v.z,k.beat);break;}
                        for(auto& q:m.result().props)if(!(std::abs(q.at.x)+std::abs(q.at.y)+std::abs(q.at.z)<9e4))printf("  %s at %g %g %g, from beat %g\n",q.model.c_str(),q.at.x,q.at.y,q.at.z,q.on);
                        for(auto& x:s.sections)printf("  bar %d %s %s take %d\n",x.bar,sceneName(x.scene),x.from.c_str(),x.take);
                        printf("WRONG song %d, difficulty %d: %s (tempo %g, end %g, %u sections)\n",i,d,r.why.c_str(),s.tempo,s.end,unsigned(s.sections.size()));return 3;}
                }
                if(n>4&&i<12){for(auto& x:s.notes)if(x.empty())x.push_back({int(s.place(s.end/2)),0,'o'});w.file.assign(size_t(kRate)*2,0);writeWhole(fs::path(v[4])/("wild-"+std::to_string(i)+".gcsong"),packSong(s,w,true));
                    const auto f=fs::path(v[4])/"project.gcsong";                 // and the editor opens it as it was
                    writeWhole(f,packSong(s,w,false));
                    Song o;Sound z;
                    openSong(f,o,z);
                    for(size_t k=0;k<std::min(o.sections.size(),s.sections.size());++k)if(!(o.sections[k]==s.sections[k]))printf("  section %u: %s %u, %s %u\n",unsigned(k),sceneName(s.sections[k].scene),s.sections[k].seed,sceneName(o.sections[k].scene),o.sections[k].seed);
                    for(size_t k=0;k<std::min(o.moments.size(),s.moments.size());++k)if(!(o.moments[k]==s.moments[k])){const auto& a=s.moments[k];const auto& b=o.moments[k];printf("  effect %u: %d %d %d %s, %d %d %d %s\n",unsigned(k),a.at,a.len,a.kind,a.object.c_str(),b.at,b.len,b.kind,b.object.c_str());break;}
                    if(!(o.sections==s.sections&&o.moments==s.moments)){printf("WRONG song %d: the sections or effects are not the same when it is opened again\n",i);return 3;}
                    std::error_code e;fs::remove(f,e);
                }
            }
            printf("all fine. Most: %u objects, %u models, %u bytes\n",unsigned(most),unsigned(mostModels),unsigned(bytes));
        }
        else if(what==L"--clicks"&&n==5){
            const double tempo=_wtof(v[2]),first=_wtof(v[3]);
            Samples m(size_t(kRate*40)*2);
            for(double t=first;t<39;t+=60/tempo)for(int i=0;i<2000;++i){const short x=short(20000*std::exp(-i/300.)*std::sin(i*.5+1));const size_t a=size_t(t*kRate)+size_t(i);m[a*2]=m[a*2+1]=x;}
            const auto f=custom::waveFile(m);
            writeWhole(v[4],std::string(f.begin(),f.end()));
        }else if(what==L"--packed"&&n==3){
            const auto m=readMusic(v[2]);
            const auto packed=custom::tight::pack(m);
            const auto back=custom::tight::unpack(custom::bytesOf(packed),m.size());
            double a=0,b=1e-9;
            for(size_t i=0;i<m.size();++i){const double d=double(m[i])-back[i];a+=double(m[i])*m[i];b+=d*d;}
            printf("%u samples, %u bytes, %s, noise %.1f dB below\n",unsigned(m.size()/2),unsigned(packed.size()),back.size()==m.size()?"same length":"ANOTHER LENGTH",10*std::log10(a/b));
        }else{printf("see song_make.cpp\n");return 2;}
    }catch(const Trouble& t){printf("no: %s\n",t.why.c_str());return 1;}
    printf("%.2f s\n",std::chrono::duration<double>(std::chrono::steady_clock::now()-began).count());
    return 0;
}
