/**
 * @file
 * Marks songs as favorites, see `favorites.hpp`.
 */
#include "../flow/flow.hpp"
#include "../../decomp/src/flow.h"
#include "../../decomp/src/selectmusic.h"
#include "favorites.hpp"
#include "free_play.hpp"
#include "shortcuts.hpp"
#include "sticks.hpp"
#include <utility>

namespace pc {
namespace {
/** Frames for which the sticks have to be together, so that it does not happen by chance. */
constexpr int kHold=8;
std::string orders;                ///< What is left of `--list`.
int ready=0,                       ///< Frames in a row in which the list has taken orders.
    seen=0,                        ///< Counts calls of listShows().
    pressed=0;                     ///< Frames for which the present order has been pressed. 0 between two orders.
int shownTab=0,                    ///< The tab, from listShows().
    shownRow=0,                    ///< The focused row.
    shownRows=0;                   ///< Rows in the tab of favorites.
}
bool canMark(){return CurrentSession()->SignedIn();}
bool isFavorite(int song){return canMark()&&CurrentSession()->SongMark(song)==1;}
bool toggleFavorite(int song){
    auto* session=CurrentSession();
    auto* row=canMark()?session->SongRecord(song):nullptr;
    if(!row)return false;
    auto& mark=row->entry.tune.mark;
    mark=mark==1?0:1;
    for(auto& s:session->songs)if(s.id==song)s.isMarked=mark==1;       // the game's own list, made when the card was read
    session->RequestCardUpdate();
    flow::note("Favorite: song %d %s",song,mark?"added":"removed");
    return mark==1;
}
bool favoritesTouched(bool now){
    static bool touched=false;
    return now?touched=true:std::exchange(touched,false);
}
bool favoriteSign(){
    if(!usualSign(shortcuts::FAVORITE))return favoriteShortcut()&&canMark();
    return sign()==SIGN_TOGETHER&&signFrames()==kHold&&canMark();
}
const char* listHint(){
    return freePlay()?canMark()?"jf_pc_hint_both":"jf_pc_hint_stop":canMark()?"jf_pc_hint_favorite":"jf_pc_hint_off";
}

void listShows(int tab,int row,int rows){++seen;shownTab=tab;shownRow=row;shownRows=rows;}
void setListOrders(const char* letters){orders=letters;}
bool followListOrders(unsigned& bits){
    static int last=0;
    bits=0;
    if(orders.empty())return false;
    ready=seen!=last?ready+1:0;
    last=seen;
    if(!pressed&&ready<30)return true;                                 // moves and sounds of the last one are over
    // Left booster: up 1, down 2, left 4, right 8, button 16. Right booster: 32 times that.
    const struct {char letter;unsigned bits;int frames;} known[]={{'U',1,3},{'D',2,3},{'L',4,3},{'R',8,3},{'B',16,3},{'T',8|4<<5,15},{'.',0,30}};     // the last one only waits
    for(auto& k:known)if(k.letter==orders[0]){
        if(!pressed)flow::note("List: tab %d, row %d, %s, %d rows of favorites",shownTab,shownRow,
                               shownRow<FIRST_FOLDER&&isFavorite(shownRow)?"favorite":"no favorite",shownRows);
        // The left stick of a sign is 2 frames early, as with real hands.
        if(pressed<k.frames){bits=k.letter=='T'&&pressed<2?8:k.bits;++pressed;return true;}
        orders.erase(0,1);
        pressed=0;ready=0;
        return true;
    }
    flow::fail("Unknown order for the list");
    return true;
}
}
