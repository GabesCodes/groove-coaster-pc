/**
 * @file
 * The Switch songs, see `pack.hpp`.
 */
#include "../flow/flow.hpp"
#include "../../decomp/src/session.h"
#include "faces.hpp"
#include "pack.hpp"
#include <algorithm>
#include <array>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <sstream>

namespace pc {
namespace {
namespace fs=std::filesystem;
/** A list that gets more rows. */
struct Table {
    const char* name;              ///< The original's name of the file.
    /**
     * The fields of a row: `i` 4 bytes, `b` 1 byte, `s` a text with its length in one byte. The first is the id. They
     * are described in CTuneGameParamManager::Load().
     */
    const char* row;
};
/** Index into #kTables. */
enum {TABLE_SONGS,TABLE_AVATARS,TABLE_NAVIGATORS,TABLES};
constexpr Table kTables[TABLES]={  ///< All lists with rows of the folder.
    {"data/boot/stage_param.dat","i" "sssss" "b" "s" "bbbb" "s" "bbbb" "bbbb" "iii" "bb" "s" "ssss" "ssss" "ssss" "s" "i" "bb" "s" "b"},
    {"data/boot/player.dat","i" "s" "sss" "sss" "b" "sss" "i" "bbbb" "b" "iiii" "b" "ss" "i"},
    {"data/boot/navigator.dat","i" "ss" "ssss" "ssss" "bbbb" "bbbbbbbb" "bbb" "ss"}};
constexpr const char* kVoices="data/sound/VoiceList.csv"; ///< The list of voices, a text.
constexpr int kPackLast=9999;      ///< Highest id that a row of the folder may have.
/** Reads two bytes, the higher one first. */
int count(const std::vector<char>& d){return d.size()<2?-1:(unsigned char)d[0]<<8|(unsigned char)d[1];}
/**
 * Goes through the rows of a list.
 * @param form      Table::row.
 * @param data      The file, which begins with the number of rows.
 * @param[out] ids  The ids of all rows.
 * @return Where the rows end, or 0 when the file ends before, or an id comes twice.
 */
size_t walk(const char* form,const std::vector<char>& data,std::set<int>& ids){
    size_t at=2;
    for(int n=count(data);n>0;--n){
        for(const char* f=form;*f;++f){
            const size_t left=data.size()-at;
            const size_t size=*f=='i'?4:*f=='b'?1:left?1+size_t((unsigned char)data[at]):1;
            if(size>left)return 0;
            if(f==form){
                int id=0;
                for(int i=0;i<4;++i)id=id<<8|(unsigned char)data[at+i];
                if(id<0||!ids.insert(id).second)return 0;
            }
            at+=size;
        }
    }
    return count(data)<0?0:at;
}
/** Reads a whole file. Empty when it is missing. */
std::vector<char> content(const fs::path& file){
    std::ifstream in(file,std::ios::binary);
    return {std::istreambuf_iterator<char>(in),{}};
}
/** The folder, read once. */
struct Pack {
    fs::path folder;               ///< Where it is. Empty when it is not in use.
    std::array<std::vector<char>,TABLES> rows; ///< The rows of each list, without the number in front.
    std::array<std::set<int>,TABLES> ids; ///< Their ids.
    std::string voices;            ///< The lines for #kVoices, each with its end.
    std::map<int,std::pair<float,float>> faces; ///< Places of moving faces, by navigator.
    /** Reads the folder that `GC_SWITCH_DIR` names. Something wrong in it leaves all of it out, and the log says why. */
    Pack(){
        wchar_t* raw=nullptr;size_t size=0;
        _wdupenv_s(&raw,&size,L"GC_SWITCH_DIR");
        const fs::path root=raw?raw:L"";
        std::free(raw);
        if(root.empty())return;
        if(const auto why=read(root);!why.empty()){
            flow::note("The folder with the Switch songs is left out: %s",why.c_str());
            *this=Pack(nullptr);
            return;
        }
        folder=root;
        flow::note("Switch songs: %u songs, %u avatars, %u navigators",unsigned(ids[TABLE_SONGS].size()),
                   unsigned(ids[TABLE_AVATARS].size()),unsigned(ids[TABLE_NAVIGATORS].size()));
    }
    /** An empty one. */
    explicit Pack(std::nullptr_t){}
    /** Reads the lists of a folder. Returns what is wrong, empty when all is well. */
    std::string read(const fs::path& root){
        std::istringstream about{[&]{const auto c=content(root/"pack.ini");return std::string(c.begin(),c.end());}()};
        std::string line,form;
        while(std::getline(about,line)){
            while(!line.empty()&&(line.back()=='\r'||line.back()==' '))line.pop_back();
            if(line.starts_with("format="))form=line.substr(7);
        }
        if(form.empty())return "it has no pack.ini";
        if(form!="1")return "it is of format "+form+", and this build knows format 1";
        for(int t=0;t<TABLES;++t){
            const auto file=root/fs::path(kTables[t].name).lexically_relative("data");
            auto data=content(file);
            const auto name=file.filename().string();
            if(data.empty())return name+" is missing";
            if(walk(kTables[t].row,data,ids[t])!=data.size())return name+" is damaged";
            if(!ids[t].empty()&&(*ids[t].begin()<kPackFirst||*ids[t].rbegin()>kPackLast))return name+" has ids of the game";
            rows[t].assign(data.begin()+2,data.end());
        }
        // A line without a name would end the game, see CSoundManager::ReadList().
        std::istringstream list{[&]{const auto c=content(root/"sound/VoiceList.csv");return std::string(c.begin(),c.end());}()};
        while(std::getline(list,line)){
            while(!line.empty()&&(unsigned char)line.back()<=' ')line.pop_back();
            if(line.find_first_not_of(" ,")!=line.npos&&!line.starts_with("//")&&line.size()<250)voices+=line+"\r\n";
        }
        std::ifstream places(root/"faces.txt");
        for(int id;places>>id;){
            float x=0,y=0;
            if(!(places>>x>>y))return "faces.txt is damaged";
            faces[id]={x,y};
        }
        return {};
    }
};
/** The folder. Read by the first caller, from any thread. */
const Pack& pack(){static const Pack one;return one;}
int gameLast[TABLES]{};            ///< Highest id of the game's own rows of each list, set by addPackRows().

// ---- What the card has no place for
constexpr char kMark[8]={'G','C','S','W','C','0','0','1'}; ///< Mark at both ends of `switch.sav`.
/** A record of a song of the folder. */
struct Line {
    int kind,                      ///< #REC_SONG, #REC_CHART or #REC_BEST.
        song,                      ///< Song id.
        difficulty,                ///< Difficulty, 0 for #REC_SONG.
        unused;                    ///< 0. Without it the compiler would leave a gap here.
    RecordRow row;                 ///< The record.
};
/** What the player has chosen. */
struct Chosen {
    int avatar=0,                  ///< Avatar id.
        navigator=0;               ///< Navigator id.
    SongPlace place{0,65535,0};    ///< Where the song list was left.
};
Chosen game;                       ///< The last choice among the game's own things. That is on the card.
std::vector<Line> spare;           ///< Records of songs that this folder does not have. They are kept.
/** The file beside the card. */
fs::path fileOf(const fs::path& card){return card.parent_path()/L"switch.sav";}
/** Whether a record says anything beside which song it belongs to. */
bool says(const RecordRow& r){
    const auto* b=reinterpret_cast<const char*>(&r.entry);
    return std::any_of(b+offsetof(RecordEntry,choice),b+sizeof(RecordEntry),[](char c){return c!=0;});
}
/** Writes a value as it is in memory. */
template<class T> void put(std::string& out,const T& v){out.append(reinterpret_cast<const char*>(&v),sizeof v);}
/** Reads a value. False when the file has ended. */
template<class T> bool take(const std::vector<char>& in,size_t& at,T& v){
    if(in.size()-at<sizeof v)return false;
    memcpy(&v,in.data()+at,sizeof v);at+=sizeof v;
    return true;
}
/** Reads `switch.sav`. False when it is damaged. */
bool parse(const std::vector<char>& in,Chosen& without,Chosen& with,std::vector<Line>& lines){
    char mark[8]{};
    unsigned size=0,n=0;
    size_t at=0;
    if(!take(in,at,mark)||memcmp(mark,kMark,8)||!take(in,at,size)||size!=sizeof(Line)||!take(in,at,without)||!take(in,at,with)||
       !take(in,at,n)||(in.size()-at)/sizeof(Line)<n)return false;
    lines.resize(n);
    for(auto& l:lines){
        take(in,at,l);
        if(l.kind<REC_SONG||l.kind>REC_BEST||l.song<kPackFirst||l.song>kPackLast||l.difficulty<0||l.difficulty>(l.kind==REC_SONG?0:3))return false;
    }
    return take(in,at,mark)&&!memcmp(mark,kMark,8)&&at==in.size();
}
/** Whether an id is one of the folder's. */
bool ours(int table,int id){return pack().ids[table].contains(id);}
/** Whether the folder is in use. */
bool packThere(){return !pack().folder.empty();}
}
const fs::path& packFolder(){return pack().folder;}
library::File findPacked(const fs::path& name){
    if(!packThere())return {};
    const auto first=name.begin()==name.end()?fs::path():*name.begin();
    if(_wcsicmp(first.c_str(),L"boot")==0||_wcsicmp(name.extension().c_str(),L".csv")==0)return {};
    auto path=pack().folder/name;
    std::error_code e;
    return fs::is_regular_file(path,e)?library::File{std::move(path),{}}:library::File{};
}
void addPackRows(const char* name,std::vector<char>& data){
    if(strncmp(name,"data/boot/",10)&&strcmp(name,kVoices))return;     // almost every file
    if(!packThere())return;
    if(!strcmp(name,kVoices)){
        while(!data.empty()&&(unsigned char)data.back()<=' ')data.pop_back();
        for(const char c:std::string("\r\n")+pack().voices)data.push_back(c);
        return;
    }
    for(int t=0;t<TABLES;++t)if(!strcmp(name,kTables[t].name)){
        std::set<int> known;
        const size_t end=walk(kTables[t].row,data,known);
        const int all=count(data)+int(pack().ids[t].size());
        if(!end||known.empty()||*known.rbegin()>=kPackFirst||all>32767){
            flow::note("The Switch songs do not fit to %s, which stays as it is",name);
            return;
        }
        gameLast[t]=*known.rbegin();
        data.resize(end);                                              // what follows the last row is never read
        data.insert(data.end(),pack().rows[t].begin(),pack().rows[t].end());
        data[0]=char(all>>8);data[1]=char(all);
        return;
    }
}
bool packedFace(int navigator,float* x,float* y){
    if(navigator<kPackFirst)return false;
    const auto it=pack().faces.find(navigator);
    if(it==pack().faces.end())return false;
    *x=it->second.first;*y=it->second.second;
    return true;
}
CardPart takePackOut(const fs::path& card,const CardRecords& allRecords,const std::vector<std::vector<OwnedRow>>& allOwned,
                     const CardExtra& allExtra){
    if(!packThere())return {allRecords,allOwned,allExtra,true};
    static CardRecords records;
    static std::vector<std::vector<OwnedRow>> owned;
    static CardExtra extra;
    records=allRecords;owned=allOwned;extra=allExtra;
    auto& choice=records[REC_CHOICE][0][0].entry.choice;
    auto& totals=records[REC_TOTALS][0][0].entry.totals;
    const Chosen now{choice.avatar,totals.navigator,extra.place};
    if(now.avatar<kPackFirst)game.avatar=now.avatar;
    if(now.navigator<kPackFirst)game.navigator=now.navigator;
    if(now.place.song<kPackFirst||now.place.song==65535)game.place=now.place;
    choice.avatar=game.avatar;totals.navigator=game.navigator;extra.place=game.place;
    for(int& id:extra.recent)if(id>=kPackFirst)id=0;
    std::string out;
    put(out,kMark);put(out,unsigned(sizeof(Line)));put(out,game);put(out,now);
    std::vector<Line> lines=spare;
    for(int kind=REC_SONG;kind<=REC_BEST;++kind){
        auto& songs=records[kind];
        for(size_t song=kPackFirst;song<songs.size();++song)for(size_t d=0;d<songs[song].size();++d)
            if(says(songs[song][d]))lines.push_back({kind,int(song),int(d),0,songs[song][d]});
        if(gameLast[TABLE_SONGS])songs.resize(std::min(songs.size(),size_t(gameLast[TABLE_SONGS])+1));
    }
    put(out,unsigned(lines.size()));
    for(auto& l:lines)put(out,l);
    put(out,kMark);
    for(const auto [kind,table]:{std::pair{OWN_AVATAR,TABLE_AVATARS},{OWN_NAVIGATOR,TABLE_NAVIGATORS}})
        if(gameLast[table])owned[kind].resize(std::min(owned[kind].size(),size_t(gameLast[table])+1));
    const auto file=fileOf(card),part=fs::path(file).concat(L".new");
    {
        std::ofstream f(part,std::ios::binary);
        f.write(out.data(),std::streamsize(out.size()));
        f.close();
        if(!f){flow::note("Cannot write switch.sav");return {records,owned,extra,false};}
    }
    std::error_code e;
    fs::rename(part,file,e);
    if(e)flow::note("Cannot replace switch.sav: %d",e.value());
    return {records,owned,extra,!e};
}
void putPackIn(const fs::path& card,CardRecords& records,std::vector<std::vector<OwnedRow>>& owned,CardExtra& extra){
    if(!packThere())return;
    for(const auto [kind,table]:{std::pair{OWN_AVATAR,TABLE_AVATARS},{OWN_NAVIGATOR,TABLE_NAVIGATORS}})
        for(const int id:pack().ids[table])if(size_t(id)<owned[kind].size()){owned[kind][id].entry.isOwned=1;owned[kind][id].entry.isNew=0;}
    auto& choice=records[REC_CHOICE][0][0].entry.choice;
    auto& totals=records[REC_TOTALS][0][0].entry.totals;
    game={choice.avatar,totals.navigator,extra.place};
    spare.clear();
    const auto file=fileOf(card);
    std::error_code e;
    if(!fs::exists(file,e))return;
    Chosen without,with;
    std::vector<Line> lines;
    if(!parse(content(file),without,with,lines)){
        // Keep what cannot be read. Nothing may write over it.
        fs::rename(file,fs::path(file).concat(L".unreadable"),e);
        flow::note("switch.sav cannot be read and was set aside");
        return;
    }
    for(auto& l:lines){
        auto& songs=records[l.kind];
        if(ours(TABLE_SONGS,l.song)&&size_t(l.song)<songs.size()&&size_t(l.difficulty)<songs[l.song].size())songs[l.song][l.difficulty]=l.row;
        else spare.push_back(l);
    }
    if(without.avatar==game.avatar&&ours(TABLE_AVATARS,with.avatar))choice.avatar=with.avatar;
    if(without.navigator==game.navigator&&ours(TABLE_NAVIGATORS,with.navigator))totals.navigator=with.navigator;
    if(!memcmp(&without.place,&game.place,sizeof(SongPlace))&&ours(TABLE_SONGS,with.place.song))extra.place=with.place;
}
void beginPackCard(const fs::path& card){
    if(!packThere())return;
    game={};
    spare.clear();
    std::error_code e;
    const auto file=fileOf(card);
    if(fs::exists(file,e))MoveFileExW(file.c_str(),fs::path(file).concat(L".old").c_str(),MOVEFILE_REPLACE_EXISTING);
}
}
