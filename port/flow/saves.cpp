/**
 * @file
 * The player's card. The original asks a server for everything on it. Here that is one file, `arcade.sav` in the
 * folder of the profile.
 *
 * The file has the mark `magic` at both ends. Between them are the card, the coins, the trophies, some more choices
 * and all lists of records, copied from the fields of the game's `CNesysCommTask`. Each list has its length and the
 * size of an entry in front. If a size is not as expected, the file cannot be read.
 *
 * The card reader is here too. There is always a card.
 */
#include "flow.hpp"
#include "../../decomp/src/flow.h"
#include "../../decomp/src/params.h"
#ifdef PC_EDITION
#include "../pc/keys.hpp"
#include "../pc/ownsongs.hpp"
#include "../pc/pack.hpp"
#endif
#include <filesystem>
#include <fstream>

namespace fs=std::filesystem;
namespace flow {
namespace {
fs::path file;                     ///< Full path of `arcade.sav`. Empty before openSaves().
constexpr char magic[8]={'G','C','A','R','C','0','0','1'}; ///< Mark at both ends of the file. The digits are its
                                                           ///< version.
/**
 * Writes a value as it is in memory.
 * @param out  The file.
 * @param v    The value.
 */
template<class T> void put(std::ofstream& out,const T& v){out.write(reinterpret_cast<const char*>(&v),sizeof v);}
/**
 * Reads a value.
 * @param in      The file.
 * @param[out] v  The value.
 * @return False when the file has ended.
 */
template<class T> bool take(std::ifstream& in,T& v){return bool(in.read(reinterpret_cast<char*>(&v),sizeof v));}
/**
 * Writes a list: number of entries, size of one, and the entries.
 * @param out   The file.
 * @param rows  The list.
 */
template<class T> void putRows(std::ofstream& out,const std::vector<T>& rows){
    put(out,unsigned(rows.size()));put(out,unsigned(sizeof(T)));
    if(!rows.empty())out.write(reinterpret_cast<const char*>(rows.data()),rows.size()*sizeof(T));
}
/**
 * Reads a list. Entries that the list has no place for are dropped, and those the file does not have stay as they are.
 * The lists are as long as the game's tables, and a newer catalog only adds to the end.
 * @param in            The file.
 * @param[in,out] rows  The list, as long as it should become.
 * @param grow          True gives the list the length it has in the file.
 * @return False when the file has ended or its entries have another size.
 */
template<class T> bool takeRows(std::ifstream& in,std::vector<T>& rows,bool grow=false){
    unsigned count=0,size=0;
    if(!take(in,count)||!take(in,size)||size!=sizeof(T)||count>1000000)return false;
    if(grow)rows.resize(count);
    for(unsigned i=0;i<count;++i){
        T row;
        if(!take(in,row))return false;
        if(i<rows.size())rows[i]=row;
    }
    return true;
}
/**
 * Writes a list of lists.
 * @param out     The file.
 * @param groups  The lists.
 */
template<class T> void putGroups(std::ofstream& out,const std::vector<T>& groups){
    put(out,unsigned(groups.size()));
    for(auto& g:groups)putRows(out,g);
}
/**
 * Reads a list of lists. Lists that there is no place for are dropped.
 * @param in              The file.
 * @param[in,out] groups  The lists.
 * @return False as for takeRows().
 */
template<class T> bool takeGroups(std::ifstream& in,std::vector<T>& groups){
    unsigned count=0;
    if(!take(in,count)||count>100000)return false;
    typename T::value_type* none=nullptr;(void)none;
    for(unsigned i=0;i<count;++i){
        T spare;
        if(!takeRows(in,i<groups.size()?groups[i]:spare))return false;
    }
    return true;
}
bool failed=false,                 ///< The last write did not work.
    told=false;                    ///< The player knows, see saveProblem(). Until a write works again.
/**
 * Writes the card into a new file and puts that in the place of the old one. So a write that breaks off does not
 * damage the card.
 * @param s  The player's records.
 * @return False when it did not work. The log says why.
 */
bool store(const CNesysCommTask& s){
    if(file.empty())return false;
    const auto part=fs::path(file).concat(L".new");
#ifdef PC_EDITION
    // The card has only what the game knows by itself. The scores of custom songs go into a file of their own, and what belongs to the folder
    // with the Switch songs into another. Custom songs first, because they stand behind the others in the lists.
    const auto own=pc::takeOwnOut(file,s.records,s.extra,s.coins);
    const auto [records,owned,extra,packed]=pc::takePackOut(file,own.records,s.owned,own.extra);
    const auto& coins=own.coins;
    const bool rest=own.good&&packed;
#else
    const auto& records=s.records;
    const auto& owned=s.owned;
    const auto& extra=s.extra;
    const auto& coins=s.coins;
    constexpr bool rest=true;
#endif
    {
        std::ofstream out(part,std::ios::binary);
        put(out,magic);put(out,s.card);put(out,coins);put(out,s.trophies);put(out,extra);
        put(out,unsigned(records.size()));
        for(auto& kind:records)putGroups(out,kind);
        putGroups(out,owned);
        putRows(out,s.regions);putRows(out,s.unlocks);putRows(out,s.eventRewards);putRows(out,s.messages);
        put(out,magic);
        out.close();
        if(!out){note("Cannot write the save file");return false;}
    }
    std::error_code e;
    fs::rename(part,file,e);
    if(e)note("Cannot replace the save file: %d",e.value());
    return !e&&rest;
}
/**
 * Writes the card and remembers whether it worked, for saveProblem().
 * @param s  The player's records.
 * @return False when it did not work.
 */
bool write(const CNesysCommTask& s){failed=!store(s);if(!failed)told=false;return !failed;}
/**
 * Reads the card.
 * @param[in,out] s  The player's records, already with lists of the right length. Partly changed when it fails.
 * @return False when there is no file or it is damaged.
 */
bool read(CNesysCommTask& s){
    std::ifstream in(file,std::ios::binary);
    char mark[8]{};
    if(!in||!take(in,mark)||memcmp(mark,magic,8))return false;
    unsigned kinds=0;
    if(!take(in,s.card)||!take(in,s.coins)||!take(in,s.trophies)||!take(in,s.extra)||!take(in,kinds)||kinds!=s.records.size())return false;
    for(auto& kind:s.records)if(!takeGroups(in,kind))return false;
    if(!takeGroups(in,s.owned))return false;
    if(!takeRows(in,s.regions,true)||!takeRows(in,s.unlocks,true)||!takeRows(in,s.eventRewards,true)||!takeRows(in,s.messages,true))return false;
    if(!take(in,mark)||memcmp(mark,magic,8))return false;
#ifdef PC_EDITION
    pc::putPackIn(file,s.records,s.owned,s.extra);
    pc::putOwnIn(file,s.records);
#endif
    return true;
}
int state=CARD_NONE,               ///< What the card reader is doing, `CARD_NONE` and so on.
    frames=0;                      ///< Frames it has waited for a card.
bool putAway=false,                ///< The player took the card back on this start screen. He gets more time then, to
                                   ///< choose a game without it.
    asked=false;                   ///< The start screen is there.
std::string newName;               ///< Name that was entered for a card without a save, as the name entry sends it.
                                   ///< Empty before.
}
void openSaves(const wchar_t* folder){
    std::error_code e;
    fs::create_directories(folder,e);
    file=fs::path(folder)/L"arcade.sav";
}
/**
 * Gives a player everything of a kind.
 * @param[in,out] kind  The list of that kind.
 */
void giveAll(std::vector<OwnedRow>& kind){for(auto& row:kind){row.entry.isOwned=1;row.entry.isNew=0;}}
/**
 * Gives a card without any avatar, skin, title, sound or navigator all of that kind.
 *
 * The menus take for granted that a player owns at least one of each, as the server sees to it. Without that they
 * would stop.
 * @param s  The player's records.
 */
void repair(CNesysCommTask& s){
    const std::pair<OwnedKind,void(CNesysCommTask::*)(std::vector<OwnedChoice>*)> lists[]={
        {OWN_AVATAR,&CNesysCommTask::ListAvatars},{OWN_SKIN,&CNesysCommTask::ListSkins},{OWN_TITLE,&CNesysCommTask::ListTitles},
        {OWN_SOUNDS,&CNesysCommTask::ListSounds},{OWN_NAVIGATOR,&CNesysCommTask::ListNavigators}};
    for(auto& [kind,list]:lists){
        std::vector<OwnedChoice> have;
        (s.*list)(&have);
        if(!have.empty()||size_t(kind)>=s.owned.size())continue;
        note("The card has nothing of kind %d, it gets what a new card has",int(kind));
        giveAll(s.owned[kind]);
    }
}
/**
 * Fills the records of a new player with the name `newName`. He owns everything, and 99 of each item.
 * @param s  The player's records.
 */
void newCard(CNesysCommTask& s){
    strncpy_s(s.card.name,newName.c_str(),_TRUNCATE);
#ifdef PC_EDITION
    pc::beginOwnCard(file);
#endif
    for(auto& kind:s.owned)giveAll(kind);
    if(s.owned.size()>OWN_GOODS)for(auto& row:s.owned[OWN_GOODS])row.entry.count=99;
#ifdef PC_EDITION
    pc::beginPackCard(file);
#endif
}
/**
 * Counts the trophies: one for each chart that was cleared. The number never gets smaller.
 *
 * Only the server knew how many trophies a player had, and gave them by rules that the game does not contain. The
 * rewards for them are the game's own (`trophy_reword.cfg`).
 * @param s  The player's records.
 */
void countTrophies(CNesysCommTask& s){
    int cleared=0;
    for(int song=0;song<=Avatars()->lastSong;++song){
        if(!Avatars()->Song(song))continue;
#ifdef PC_EDITION
        if(pc::isOwn(song))continue;
#endif
        for(int level=0;level<4;++level)cleared+=s.ClearCount(song,level)>0;
    }
    if(s.trophies.count<cleared)s.trophies.count=cleared;
}
/**
 * Whether a card has no record yet, as `00625340` asks. The game then gives coins and items for the first visit.
 * @param s  The player's records.
 * @return True if no chart was ever played.
 */
bool neverPlayed(CNesysCommTask& s){
    for(int song=0;song<=Avatars()->lastSong;++song){
        if(!Avatars()->Song(song))continue;
#ifdef PC_EDITION
        if(pc::isOwn(song))continue;
#endif
        for(int level=0;level<4;++level)if(s.PlayCount(song,level)>0)return false;
    }
    return true;
}
#ifdef PC_EDITION
bool cardPutAway(){return putAway;}
#endif
bool saveProblem(){return failed&&!told&&(told=true);}
const wchar_t* savePath(){return file.c_str();}
void cardReaderFrame(bool startScreen){
    asked=startScreen;
    if(!startScreen)putAway=false;
    if(state==CARD_WAITING&&startScreen&&++frames>=(putAway?600:90))state=CARD_READ;
}
}
using namespace flow;

CardReader* Cards(){static CardReader one;return &one;}
int CardReader::State(){return state;}
bool CardReader::CanStart(int){return asked&&(state==CARD_NONE||state==CARD_OVER);}
#ifdef PC_EDITION
// The card is there at once. With the cabinet's wait, a press that came a little early began a game without it. Only a
// player who has just said no to the card gets the time to go on as a guest.
bool CardReader::Start(){state=putAway?CARD_WAITING:CARD_READ;frames=0;return true;}
#else
bool CardReader::Start(){state=CARD_WAITING;frames=0;return true;}
#endif
void CardReader::Stop(){if(state==CARD_READ)putAway=true;state=CARD_NONE;frames=0;}
bool CardReader::Number(char* out){memcpy(out,"0000000000000001",16);return true;}

// 006284D0. The answers of the server come at once, so no request is ever left waiting.
bool CNesysCommTask::RequestCardSelect(const char* number){
    if(!IsReady()||!number)return false;
    Forget(true);
    if(fs::exists(file)){
        if(!read(*this)){
            // Keep what cannot be read. Nothing may write over it.
            std::error_code e;
            const auto kept=fs::path(file).concat(L".unreadable");
            fs::rename(file,kept,e);
            note("The save file cannot be read and was set aside");
            Forget(true);
            if(e){failed=true;return false;}
        }
    }
    if(!fs::exists(file)){                                             // a new player
        memset(&card,0,sizeof card);
        if(newName.empty()){                                           // has to enter a name first, see RequestCardInsert
            memcpy(card.card,number,16);
            signedIn=hasCardData=cardLocked=firstVisit=false;
            cardNew=true;
            return true;
        }
        newCard(*this);
    }
    memcpy(card.card,number,16);
    card.card[16]=0;
    card.version=unsigned(Config()->VersionNumber());
    signedIn=true;hasCardData=true;unknown060=true;                    // known, and allowed here
    cardNew=cardLocked=false;
    firstVisit=neverPlayed(*this);
    if(firstVisit)note("The first visit of this card");
    repair(*this);
    countTrophies(*this);
    write(*this);                                                      // the card works without it, see saveProblem
    return true;
}
// 006283A0 and 00628180. The name entry sends the name of a new card: it is stored at once.
bool CNesysCommTask::RequestCardInsert(const char* name,int,int,int){
    if(!IsReady()||!name||!*name)return false;
    newName=name;
    Forget(true);
    memset(&card,0,sizeof card);
    newCard(*this);
    write(*this);
    return true;
}
bool CNesysCommTask::RequestCardReissue(const char* name,int a,int b,int c){return RequestCardInsert(name,a,b,c);}
bool CNesysCommTask::RequestCardDetail(){return SignedIn();}           // all of it is there already
bool CNesysCommTask::RequestCardUpdate(){return SignedIn()&&write(*this);}
bool CNesysCommTask::RequestCardLock(){return true;}
bool CNesysCommTask::RequestCardUnlock(){return true;}
bool CNesysCommTask::RequestFinish(){return SignedIn()&&write(*this);}

/**
 * Whether the files of a chart are there: its notes, and its music in one of the two forms.
 *
 * The original's server opens songs one by one. Here every song is open whose files are there. Without the 4.74 data
 * some songs of the catalog have none.
 * @param s      The song.
 * @param level  Difficulty, 0 to 3.
 * @return True also when the song has no chart of that difficulty.
 */
static bool chartFiles(const SongData& s,int level){
    using namespace std::string_literals;
    if(!s.chart[level]||!*s.chart[level])return true;
    const auto here=[](const std::string& n){return hasFile(n.c_str());};
    const std::string sound="data/stage/sound/"s+s.folder;
    return here("data/stage/"s+s.chart[level]+s.text9C+".dat")&&
        ((here(sound+s.music[level]+"_BGM.wav")&&here(sound+s.shots[level]+"_SHOT.wav"))||here("data/sound/"s+s.folder+".wav"));
}
/**
 * Which charts of a song can be played. Looks for the files only once.
 * @param id  Song id. There must be such a song.
 * @return 0 none, 1 all but Extra, 2 all of them.
 */
static int playable(int id){
    static std::vector<signed char> known(size_t(Avatars()->lastSong)+1,-1);
    auto& k=known.at(size_t(id));
    if(k<0){
        const auto& s=*Avatars()->Song(id);
        k=!chartFiles(s,0)||!chartFiles(s,1)||!chartFiles(s,2)?0:chartFiles(s,3)?2:1;
        if(k<2)note("Song %d %s is left out: files are missing",id,k?"Extra":"");
    }
    return k;
}
int flow::playableCharts(int song){return Avatars()->Song(song)?playable(song):0;}
void flow::checkSongs(){
    int count=0;
    for(int i=0;i<=Avatars()->lastSong;++i){
        const auto* s=Avatars()->Song(i);                              // the entries for a random song have no chart
        if(s&&playable(i)&&s->chart[0]&&*s->chart[0])++count;
    }
    note("%d songs can be played",count);
    if(!count)fail("No song has all its files in the game data folder.");
}
/**
 * Opens all songs that have their files, and closes the others. The game calls it in the place where the original
 * evaluates the server's list.
 * @param session  The player's records.
 */
void OpenSongs(CNesysCommTask* session){
    for(unsigned i=0;i<session->music.size();++i){
        if(!Avatars()->Song(int(i)))continue;
        const int files=playable(int(i));
        session->music[i].entry.isOpen=files>0;
        session->music[i].hasExtra=files>1;
        if(!files)continue;
#ifdef PC_EDITION
        if(auto* row=session->SongRecord(int(i)))row->entry.tune.bought=!pc::songLocked(int(i));
#else
        if(auto* row=session->SongRecord(int(i)))row->entry.tune.bought=1;
#endif
    }
}
/**
 * Opens the Extra charts that are still locked, and all levels up to 15.
 * @param session  The player's records.
 */
void OpenExtras(CNesysCommTask* session){
#ifdef PC_EDITION
    if(pc::earnsSongs()){pc::earnWithoutOwn(*session);return;}         // the original's own rules, see ListSongs()
#endif
    for(auto& state:session->extraStates)if(state==EXTRA_LOCKED)state=EXTRA_OPEN;
    session->levelLimit=15;
}
