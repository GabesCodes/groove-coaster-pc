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
#include "ownsongs.hpp"
#include "pages.hpp"
#include "records.hpp"
#include "store.hpp"
#include <algorithm>
#include <sstream>
#include <utility>

namespace pc {
namespace {
constexpr int kSongsForKey=3;      ///< Finished songs that give a key: a game of the arcade.
int wanted=-1;                     ///< A song that was opened and is to be played now, or -1.

/** Keys that the card has. */
int keys(){return std::max(0,setting("card.keys",0));}
/** Whether a key has opened this song. */
bool wasOpened(int song){
    std::istringstream in(settingText("card.open",""));
    for(int n;in>>n;)if(n==song)return true;
    return false;
}
}
bool earnsSongs(){return canMark()&&setting("card.earn",0)!=0;}
bool songLocked(int song){
    const auto* s=Avatars()->Song(song);
    return s&&s->price<0&&earnsSongs()&&!wasOpened(song);
}
void earnWithoutOwn(CNesysCommTask& s){
    if(!hasOwnSongs())return;
    int limit=10;                                                      // as in ListSongs()
    for(int song=0;song<=Avatars()->lastSong;++song){
        const auto* info=Avatars()->Song(song);
        if(!info)continue;
        if(isOwn(song)){if(s.HasExtra(unsigned(song)))s.SetExtraState(unsigned(song),EXTRA_OPEN);continue;}
        if(!s.IsMusicOpen(song)&&!s.IsMusicEarly(song))continue;
        const auto best=[&](int d){const auto* row=s.ChartRecord(song,d);return row&&s.PlayCount(song,d)&&!row->entry.chart.rank;};
        int done=0;
        for(int d=0;d<3;++d)if(best(d)){++done;limit=std::max(limit,info->level[d]+1);}
        if(done==3&&*info->chart[3]&&s.HasExtra(unsigned(song))&&best(3))limit=std::max(limit,info->level[3]+1);
    }
    s.levelLimit=std::min(limit,15);
}
bool unlockSong(int song){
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
bool chartOpen(int song,int d){
    if(isOwn(song))return chartThere(song,d);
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
void openLockedSongs(){
    if(!hasLockedSongs())return;
    auto* card=CurrentSession();
    flow::note("Keys: %d keys, %d songs are locked, levels up to %d, %d Extra charts are open",keys(),int(card->LockedSongs()->size()),card->LevelLimit(),
               int(std::count(card->extraStates.begin(),card->extraStates.end(),EXTRA_OPEN)));
    openLockedFinder();
}
bool hasKey(){return keys()>0;}
std::wstring keysNews(){
    if(CurrentSession()->LockedSongs()->empty())return keysText();
    const int more=kSongsForKey-std::clamp(setting("card.finished",0),0,kSongsForKey-1);
    return keysText()+L".  Finish "+std::to_wstring(more)+(more==1?L" more song":L" more songs")+L" for the next one.";
}
void playOpened(int song){wanted=song;closePanel();}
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
