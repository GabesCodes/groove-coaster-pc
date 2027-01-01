/**
 * @file
 * Cards that earn their songs, see `keys.hpp`.
 */
#include "../flow/flow.hpp"
#include "../../decomp/src/flow.h"
#include "../../decomp/src/selectmusic.h"
#include "../../decomp/src/soundtasks.h"
#include "favorites.hpp"
#include "finder.hpp"
#include "keys.hpp"
#include "missions.hpp"
#include "pages.hpp"
#include "records.hpp"
#include "store.hpp"
#include "theme.hpp"
#include <algorithm>
#include <sstream>
#include <utility>

namespace pc {
namespace {
constexpr int kSongsForKey=3;      ///< Finished songs that give a key: a game of the arcade.
constexpr int kShown=10;           ///< Songs on the page.
int wanted=-1;                     ///< A song that was opened and is to be played now, or -1.

/** Keys that the card has. */
int keys(){return std::max(0,setting("card.keys",0));}
/** Whether a key has opened this song. */
bool wasOpened(int song){
    std::istringstream in(settingText("card.open",""));
    for(int n;in>>n;)if(n==song)return true;
    return false;
}
/** Opens a song for a key. False when that is not possible. */
bool openSong(int song){
    auto* card=CurrentSession();
    if(!earnsSongs()||!keys()||!songLocked(song))return false;
    const auto open=settingText("card.open","");
    set("card.open",open+(open.empty()?"":" ")+std::to_string(song));  // first, so that a crash in between costs no key
    set("card.keys",keys()-1);
    card->ListSongs();                                                 // the song list that is open keeps its own rows
    card->RequestCardUpdate();
    flow::note("Keys: song %d is open, %d keys are left",song,keys());
    return true;
}

/** The songs that wait for a key. */
class LockedSongs:public Page {
    std::vector<int> songs;        ///< Their ids, by title.
    int at=0;                      ///< The chosen one.
    /** Asks the card again. */
    void read(){
        songs=*CurrentSession()->LockedSongs();
        const auto order=[](int id){return plainText(gameText(Avatars()->Song(id)->sortKey));};
        std::sort(songs.begin(),songs.end(),[&](int a,int b){return std::pair(order(a),a)<std::pair(order(b),b);});
        at=std::clamp(at,0,std::max(0,int(songs.size())-1));
    }
    /** Asks whether a key shall be used. The same page then offers the song. */
    void ask(int song){
        openPage(std::make_unique<Menu>(L"Unlock a song",[this,song]{
            const auto title=gameText(Avatars()->Song(song)->title);
            if(!songLocked(song))return std::vector<Row>{
                {L"Play it now",L"",title,[song]{wanted=song;closePanel();},{}},
                {L"Back",L"",L"It is unlocked, and in the song list after your next song.",[]{closePage();},{}}};
            return std::vector<Row>{
                {L"Unlock the song",keysText(),title,[this,song]{if(openSong(song))read();},{}},
                {L"Back",L"",L"You keep your key.",[]{closePage();},{}}};
        }));
    }
public:
    /** Reads the card. */
    LockedSongs(){
        read();
        auto* card=CurrentSession();
        flow::note("Keys: %d keys, %d songs are locked, levels up to %d, %d Extra charts are open",keys(),int(songs.size()),card->LevelLimit(),
                   int(std::count(card->extraStates.begin(),card->extraStates.end(),EXTRA_OPEN)));
    }
    bool update(const Moves& m)override{
        if(m.back){beep("SE_CANCEL");closePage();return true;}
        const int last=int(songs.size())-1;
        if(last<0)return false;
        if(m.up||m.down){at=m.up?(at?at-1:last):(at<last?at+1:0);beep("SE_MOVE");return true;}
        if(m.left||m.right){at=std::clamp(at+(m.left?-kShown:kShown),0,last);beep("SE_MOVE");return true;}
        if(!m.button)return false;
        if(!keys()){beep("SE_CANCEL");return false;}
        beep("SE_KETTEI");
        ask(songs[size_t(at)]);
        return true;
    }
    void draw(Sheet& s)override{
        theme::page(s,L"Locked songs");
        const int many=int(songs.size()),more=kSongsForKey-std::clamp(setting("card.finished",0),0,kSongsForKey-1);
        s.write(keysText(),80,176,34,PAINT_YELLOW,SIDE_LEFT,true);
        s.write(std::to_wstring(many)+(many==1?L" song is locked":L" songs are locked"),640,182,24,PAINT_WHITE,SIDE_RIGHT);
        s.write(!many?L"You have opened every song.":L"Finish "+std::to_wstring(more)+(more==1?L" more song":L" more songs")+L" for the next key.",80,232,21,PAINT_SOFT,SIDE_LEFT);
        const int top=std::clamp(at-kShown/2,0,std::max(0,many-kShown));
        for(int i=0;i<kShown&&top+i<many;++i){
            const int id=songs[size_t(top+i)];
            const auto* song=Avatars()->Song(id);
            const float y=282.f+float(i)*86;
            const bool on=at==top+i;
            theme::strip(s,y,80,on);
            s.write(gameText(song->title),80,y+8,26,on?PAINT_WHITE:PAINT_SOFT,SIDE_LEFT,on,400);
            s.write(gameText(song->artist),80,y+46,18,PAINT_SOFT,SIDE_LEFT,false,400);
            float x=640;
            for(int d=3;d>=0;--d)if(chartThere(id,d)){
                s.write(std::to_wstring(std::clamp(song->level[d],1,15)),x,y+24,26,theme::difficulty(d),SIDE_RIGHT,true);
                x-=42;
            }
        }
        s.write(!many?L"Back: Esc or Start":keys()?L"Button: unlock the song with a key.   Left and right: ten further.":
            L"You need a key first.   Left and right: ten further.",360,1180,19,PAINT_SOFT,SIDE_MIDDLE);
    }
};
}
bool earnsSongs(){return canMark()&&setting("card.earn",0)!=0;}
bool songLocked(int song){
    const auto* s=Avatars()->Song(song);
    return s&&s->price<0&&earnsSongs()&&!wasOpened(song);
}
bool chartOpen(int song,int d){
    if(!chartThere(song,d)||(d==3&&!CurrentSession()->HasExtra(unsigned(song))))return false;
    if(!earnsSongs())return true;
    return !songLocked(song)&&Avatars()->Song(song)->level[d]<=CurrentSession()->LevelLimit()&&(d<3||CurrentSession()->ExtraState(unsigned(song))==EXTRA_OPEN);
}
void keyResult(){
    if(!earnsSongs()||CurrentSession()->LockedSongs()->empty())return;
    const int finished=std::max(0,setting("card.finished",0))+1;
    set("card.finished",finished%kSongsForKey);
    if(finished>=kSongsForKey){
        set("card.keys",keys()+1);
        tellPlayer(L"You won a key",L"Menu (Esc), Locked songs: "+keysText());
    }
    flow::note("Keys: %d songs for the next one, %d keys",setting("card.finished",0),keys());
}
bool hasLockedSongs(){return earnsSongs()&&canFind();}
void openLockedSongs(){if(hasLockedSongs())openPage(std::make_unique<LockedSongs>());}
std::wstring keysText(){const int n=keys();return n?std::to_wstring(n)+(n==1?L" key":L" keys"):L"No keys";}
bool openedSongBegins(){return wanted>=0;}
bool nextOpenedSong(){
    const int song=std::exchange(wanted,-1);
    if(song<0)return false;
    // What the song list does with a song that was chosen, as nextCourseSong() does it.
    auto* o=Options();
    o->stageId=song;
    o->unknownCD4=0;
    o->unknownCE4=0;
    o->keysEarned+=CurrentSession()->KeysFor(unsigned(song));
    AddDrawn(song);
    StageBgmTask()->Request(song,false,false,true);
    flow::note("Keys: song %d is played at once",song);
    return true;
}
}
