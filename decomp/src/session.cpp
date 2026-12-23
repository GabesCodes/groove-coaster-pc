/**
 * @file
 * The player's records, unlocks and settings, and the sign shown while they are saved. See `session.h`.
 *
 * The functions stand in the order of the original program, not in that of the header. The requests to the network are
 * missing here: `port/flow/saves.cpp` and `port/flow/requests.cpp` have them.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "game.h"
#include "requests.h"
#include "timer.h"
#include "common2d.h"

/** Highest value of coins, wins and most counts. */
const unsigned kMost = 999999999;

/** A movie, with the one function that this file needs to reach its texts. */
class TextMovie : public Anim::Movie {
public:
    /**
     * Finds a text field in the movie. Part of the movie player.
     * @param path  Where it is, names with `/` between them.
     * @return The field, or NULL.
     * @callers CNesysCommTask::StartSign()
     */
    // EXTERN: GC471 0x004d7270
    TextField* Find(const char* path);
};

// Things every player owns from the start. Each list is one of ids and ends with -1.
/** Avatars of an empty player. */
// GLOBAL: GC471 0x006f297c
static const int kFirstAvatars[] = { 0, 1, 3, 5, 21, 18, 61, 158, -1 };
/** Skins of an empty player. */
// GLOBAL: GC471 0x006f29a0
static const int kFirstSkins[] = { 0, -1 };
/** Items of an empty player. Only decides what is marked for saving, see CNesysCommTask::ResetGoods(). */
// GLOBAL: GC471 0x006f29a8
static const int kFirstGoods[] = { 0, -1 };
/** Titles of an empty player. */
// GLOBAL: GC471 0x006f29b0
static const int kFirstTitles[] = { 0, -1 };
/** Tap sounds of an empty player. */
// GLOBAL: GC471 0x006f29b8
static const int kFirstSounds[] = { 0, -1 };
/** Navigators of an empty player. */
// GLOBAL: GC471 0x006f29c0
static const int kFirstNavigators[] = { 0, 1, 33, -1 };
/** Name of a player without a card. */
// GLOBAL: GC471 0x006f6a10
static const char* const kNoName = "NO NAME";

/**
 * The number of each row group on the card, by #RecordKind.
 *
 * CNesysCommTask::ResetRecords() sets the one of #REC_EVENT to 100 plus the id of the running event.
 */
// GLOBAL: GC471 0x0078288c
static int recordKinds[REC_KINDS] = { 0, 1, 30, 31, 100, 10, 20, 21 };

/** Names of the kinds of game for the server, by CGameData::controllers. */
// GLOBAL: GC471 0x007827f8
static const char* gameKinds[7] = { "SOLO_PLAY", "LOCAL_PLAY", "TWO_PLAY", "EVENT_PLAY", "EVENT_SOLO", "TUTORIAL", "DEMO" };

/** The movie of the saving sign, for Region() 0. */
// GLOBAL: GC471 0x00782924
static const char* signMovie = "data/2d_boost/net.rvb";
/** The pictures of that movie. */
// GLOBAL: GC471 0x00782928
static const char* signMatrix = "data/2d_boost/net.mtx";
/** The movie of the saving sign, for all other regions. */
// GLOBAL: GC471 0x0078292c
static const char* signMovieEnglish = "data/2d_boost/net_eng.rvb";
/** The pictures of that movie. */
// GLOBAL: GC471 0x00782930
static const char* signMatrixEnglish = "data/2d_boost/net_eng.mtx";
/** Text fields that CNesysCommTask::StartSign() empties. The only one is for a player's name. */
// GLOBAL: GC471 0x00782934
static const char* signTexts[1] = { "imc_save/imc_pname_text/txt_pname" };
/** Labels of the sign's texts: none, at work, stored, read, not stored, not read. See CNesysCommTask::ShowSign(). */
// GLOBAL: GC471 0x00782938
static const char* signLabels[6] = { NULL, "jf_cd", "jf_cd_scs", "jf_cd_red", "jf_cd_fail1", "jf_cd_fail2" };

// FUNCTION: GC471 0x00621200
int CNesysCommTask::Process::State()
{
    return state;
}

// FUNCTION: GC471 0x00621220
bool CNesysCommTask::Process::ShowsEnd()
{
    return showEnd;
}

// FUNCTION: GC471 0x00621240
bool CNesysCommTask::Process::ShowsBusy()
{
    return showBusy;
}

// FUNCTION: GC471 0x00621260
int CNesysCommTask::Process::Result()
{
    return result;
}

// FUNCTION: GC471 0x00621280
int CNesysCommTask::Process::Id()
{
    return id;
}

// FUNCTION: GC471 0x00621520
void CNesysCommTask::CoinsChanged()
{
    coinSave = SAVE_CHANGED;
}

// FUNCTION: GC471 0x00621540
TrophyRow* CNesysCommTask::Trophies()
{
    return &trophies;
}

// FUNCTION: GC471 0x00621560
CoinRow* CNesysCommTask::Coins()
{
    return &coins;
}

// FUNCTION: GC471 0x00621580
void CNesysCommTask::SetCoinsTotal(unsigned value)
{
    Coins()->total = min(kMost, value);
}

// FUNCTION: GC471 0x006215c0
void CNesysCommTask::SetCoinsEarned(unsigned value)
{
    Coins()->earned = min(kMost, value);
}

// FUNCTION: GC471 0x00621600
void CNesysCommTask::SetCoinBalance(int value)
{
    Coins()->balance = min(kMost, (unsigned)max(0, value));
}

// FUNCTION: GC471 0x00621650
int CNesysCommTask::TrophyCount()
{
    return Trophies()->count;
}

// FUNCTION: GC471 0x00621670
unsigned CNesysCommTask::CoinsTotal()
{
    return Coins()->total;
}

// FUNCTION: GC471 0x00621690
unsigned CNesysCommTask::CoinsEarned()
{
    return Coins()->earned;
}

// FUNCTION: GC471 0x006216b0
int CNesysCommTask::CoinBalance()
{
    return Coins()->balance;
}

// FUNCTION: GC471 0x006216d0
void CNesysCommTask::UnlockChanged(unsigned index)
{
    if (index < unlocks.size())
        unlocks[index].save = SAVE_CHANGED;
}

// FUNCTION: GC471 0x00621800
UnlockRow* CNesysCommTask::FindUnlock(unsigned index)
{
    UnlockRow* row = NULL;
    if (index < unlocks.size())
        row = &unlocks[index];
    return row;
}

// FUNCTION: GC471 0x006219e0
UnlockRow* CNesysCommTask::Unlock(unsigned index)
{
    UnlockRow* row = NULL;
    UnlockRow* found = FindUnlock(index);
    if (found)
        row = found;
    return row;
}

// FUNCTION: GC471 0x00621710
void CNesysCommTask::RegionChanged(unsigned index)
{
    if (index < regions.size())
        regions[index].save = SAVE_CHANGED;
}

// FUNCTION: GC471 0x00621850
RegionRow* CNesysCommTask::FindRegion(unsigned index)
{
    RegionRow* row = NULL;
    if (index < regions.size())
        row = &regions[index];
    return row;
}

// FUNCTION: GC471 0x00621a20
RegionRow* CNesysCommTask::RegionAt(unsigned index)
{
    RegionRow* row = NULL;
    RegionRow* found = FindRegion(index);
    if (found)
        row = found;
    return row;
}

// FUNCTION: GC471 0x00621750
void CNesysCommTask::EventRewardChanged(unsigned index)
{
    if (index < eventRewards.size())
        eventRewards[index].save = SAVE_CHANGED;
}

// FUNCTION: GC471 0x006218a0
EventRewardRow* CNesysCommTask::FindEventReward(unsigned index)
{
    EventRewardRow* row = NULL;
    if (index < eventRewards.size())
        row = &eventRewards[index];
    return row;
}

// FUNCTION: GC471 0x00621a60
EventRewardRow* CNesysCommTask::EventReward(unsigned index)
{
    EventRewardRow* row = NULL;
    EventRewardRow* found = FindEventReward(index);
    if (found)
        row = found;
    return row;
}

// FUNCTION: GC471 0x00621790
void CNesysCommTask::OwnedChanged(unsigned kind, unsigned id)
{
    if (kind < owned.size() && id < owned[kind].size())
        owned[kind][id].save = SAVE_CHANGED;
}

// FUNCTION: GC471 0x006218f0
OwnedRow* CNesysCommTask::FindOwned(unsigned kind, unsigned id)
{
    OwnedRow* row = NULL;
    if (kind < owned.size() && id < owned[kind].size())
        row = &owned[kind][id];
    return row;
}

// FUNCTION: GC471 0x00621960
void CNesysCommTask::SetExtraState(unsigned song, ExtraChart value)
{
    if (extraStates.size() < song)
        return;
    extraStates[song] = value;
}

// FUNCTION: GC471 0x006219a0
ExtraChart CNesysCommTask::ExtraState(unsigned song)
{
    if (extraStates.size() < song)
        return EXTRA_NONE;
    return extraStates[song];
}

// FUNCTION: GC471 0x00621aa0
OwnedRow* CNesysCommTask::Owned(unsigned kind, unsigned id)
{
    OwnedRow* row = NULL;
    OwnedRow* found = FindOwned(kind, id);
    if (found)
        row = found;
    return row;
}

// FUNCTION: GC471 0x00621ae0
int CNesysCommTask::KeysFor(unsigned song)
{
    if (keysFor.size() < song)
        return 0;
    return keysFor[song];
}

// FUNCTION: GC471 0x00621b20
void CNesysCommTask::SetRewardWaiting(unsigned index, int value)
{
    if (IsReady() == true && EventReward(index))
        EventReward(index)->waiting = value;
}

// FUNCTION: GC471 0x00621b60
void CNesysCommTask::SetNavigatorAt(int index, int id)
{
    if (IsReady() == true && Owned(OWN_NAVIGATOR, index))
        Owned(OWN_NAVIGATOR, index)->entry.id = id;
}

// FUNCTION: GC471 0x00621e40
int CNesysCommTask::NavigatorAt(int index)
{
    int id = 0;
    if (IsReady() == true)
        id = Owned(OWN_NAVIGATOR, index) ? Owned(OWN_NAVIGATOR, index)->entry.id : 0;
    return id;
}

// FUNCTION: GC471 0x00621bb0
void CNesysCommTask::SetSoundsAt(int index, int id)
{
    if (IsReady() == true && Owned(OWN_SOUNDS, index))
        Owned(OWN_SOUNDS, index)->entry.id = id;
}

// FUNCTION: GC471 0x00621ea0
int CNesysCommTask::SoundsAt(int index)
{
    int id = 0;
    if (IsReady() == true)
        id = Owned(OWN_SOUNDS, index) ? Owned(OWN_SOUNDS, index)->entry.id : 0;
    return id;
}

// FUNCTION: GC471 0x00621c00
void CNesysCommTask::SetTitleAt(int index, int id)
{
    if (IsReady() == true && Owned(OWN_TITLE, index))
        Owned(OWN_TITLE, index)->entry.id = id;
}

// FUNCTION: GC471 0x00621f00
int CNesysCommTask::TitleAt(int index)
{
    int id = 0;
    if (IsReady() == true)
        id = Owned(OWN_TITLE, index) ? Owned(OWN_TITLE, index)->entry.id : 0;
    return id;
}

// FUNCTION: GC471 0x00621c50
void CNesysCommTask::SetSkinAt(int index, int id)
{
    if (IsReady() == true && Owned(OWN_SKIN, index))
        Owned(OWN_SKIN, index)->entry.id = id;
}

// FUNCTION: GC471 0x00621f60
int CNesysCommTask::SkinAt(int index)
{
    int id = 0;
    if (IsReady() == true)
        id = Owned(OWN_SKIN, index) ? Owned(OWN_SKIN, index)->entry.id : 0;
    return id;
}

// FUNCTION: GC471 0x00621d00
void CNesysCommTask::SetGoodsAt(int index, int id)
{
    if (IsReady() == true && Owned(OWN_GOODS, index))
        Owned(OWN_GOODS, index)->entry.id = id;
}

// FUNCTION: GC471 0x00622020
int CNesysCommTask::GoodsAt(int index)
{
    int id = 0;
    if (IsReady() == true)
        id = Owned(OWN_GOODS, index) ? Owned(OWN_GOODS, index)->entry.id : 0;
    return id;
}

// FUNCTION: GC471 0x00621d50
void CNesysCommTask::SetAvatarAt(int index, int id)
{
    if (IsReady() == true && Owned(OWN_AVATAR, index))
        Owned(OWN_AVATAR, index)->entry.id = id;
}

// FUNCTION: GC471 0x00622080
int CNesysCommTask::AvatarAt(int index)
{
    int id = 0;
    if (IsReady() == true)
        id = Owned(OWN_AVATAR, index) ? Owned(OWN_AVATAR, index)->entry.id : 0;
    return id;
}

// FUNCTION: GC471 0x00621ca0
void CNesysCommTask::SetGoodsCount(int id, unsigned count)
{
    if (IsReady() == true && Owned(OWN_GOODS, id))
        Owned(OWN_GOODS, id)->entry.count = min(99, count);
}

// FUNCTION: GC471 0x00621fc0
unsigned CNesysCommTask::GoodsCount(int id)
{
    unsigned count = 0;
    if (IsReady() == true)
        count = Owned(OWN_GOODS, id) ? Owned(OWN_GOODS, id)->entry.count : 0;
    return count;
}

// FUNCTION: GC471 0x00621da0
void CNesysCommTask::SetNew(int kind, int id, int value)
{
    if (IsReady() == true && Owned(kind, id))
        Owned(kind, id)->entry.isNew = value;
}

// FUNCTION: GC471 0x006220e0
bool CNesysCommTask::IsNew(int kind, int id)
{
    int value = 0;
    if (IsReady() == true)
        value = Owned(kind, id) ? Owned(kind, id)->entry.isNew : 0;
    return value == 1;
}

// FUNCTION: GC471 0x00621df0
void CNesysCommTask::SetOwned(int kind, int id, int value)
{
    if (IsReady() == true && Owned(kind, id))
        Owned(kind, id)->entry.isOwned = value;
}

// FUNCTION: GC471 0x00622150
bool CNesysCommTask::IsOwned(int kind, int id)
{
    int value = 0;
    if (IsReady() == true)
        value = Owned(kind, id) ? Owned(kind, id)->entry.isOwned : 0;
    return value == 1;
}

// FUNCTION: GC471 0x006221c0
bool CNesysCommTask::UseGoods(int id)
{
    bool used = false;
    unsigned count = GoodsCount(id);
    if (count > 0) {
        SetGoodsCount(id, count - 1);
        OwnedChanged(OWN_GOODS, id);
        used = true;
    }
    return used;
}

// FUNCTION: GC471 0x00622210
void CNesysCommTask::GiveGoods(int id, int count)
{
    if (!IsOwned(OWN_GOODS, id))
        SetNew(OWN_GOODS, id, 1);
    SetOwned(OWN_GOODS, id, 1);
    SetGoodsCount(id, GoodsCount(id) + count);
    OwnedChanged(OWN_GOODS, id);
}

// FUNCTION: GC471 0x00622280
void CNesysCommTask::GiveNavigator(int id)
{
    SetNew(OWN_NAVIGATOR, id, 1);
    SetOwned(OWN_NAVIGATOR, id, 1);
    OwnedChanged(OWN_NAVIGATOR, id);
}

// FUNCTION: GC471 0x006222c0
void CNesysCommTask::GiveTitle(int id)
{
    SetNew(OWN_TITLE, id, 1);
    SetOwned(OWN_TITLE, id, 1);
    OwnedChanged(OWN_TITLE, id);
}

// FUNCTION: GC471 0x00622300
void CNesysCommTask::GiveAvatar(int id)
{
    SetNew(OWN_AVATAR, id, 1);
    SetOwned(OWN_AVATAR, id, 1);
    OwnedChanged(OWN_AVATAR, id);
}

// FUNCTION: GC471 0x00622340
void CNesysCommTask::BuySong(int song)
{
    if (IsSongBought(song) == 0) {
        SetSongBought(song, 1);
        SetSongNew(song, 1);
    }
}

// FUNCTION: GC471 0x00622380
bool CNesysCommTask::HasNavigator(int id)
{
    int kind = OWN_NAVIGATOR;
    std::vector<OwnedRow>* rows = &owned[kind];
    for (unsigned i = 0; i < rows->size(); i++) {
        if (id == NavigatorAt(i) && IsOwned(kind, i) == true) {
            NavigatorData* info = Avatars()->Navigator(id);
            if (info && info->enabled == 1)
                return true;
        }
    }
    return false;
}

// FUNCTION: GC471 0x00622420
bool CNesysCommTask::HasTitle(int id)
{
    int kind = OWN_TITLE;
    std::vector<OwnedRow>* rows = &owned[kind];
    for (unsigned i = 0; i < rows->size(); i++) {
        if (id == TitleAt(i) && IsOwned(kind, i) == true) {
            TitleData* info = Avatars()->Title(id);
            if (info && info->enabled == 1)
                return true;
        }
    }
    return false;
}

// FUNCTION: GC471 0x006224c0
bool CNesysCommTask::HasAvatar(int id)
{
    int kind = OWN_AVATAR;
    std::vector<OwnedRow>* rows = &owned[kind];
    for (unsigned i = 0; i < rows->size(); i++) {
        if (id == AvatarAt(i) && IsOwned(kind, i) == true) {
            ItemData* info = Avatars()->Find(id);
            if (info && info->enabled == 1)
                return true;
        }
    }
    return false;
}

// FUNCTION: GC471 0x00622560
void CNesysCommTask::ResetNavigators()
{
    int kind = OWN_NAVIGATOR;
    std::vector<OwnedRow>* rows = &owned[kind];
    OwnedRow emptyId;
    ZeroMemory(&emptyId.entry, sizeof(emptyId.entry));
    emptyId.save = SAVE_NONE;
    unsigned count = Avatars()->navigatorCount;
    unsigned size = Avatars()->lastNavigator + 1;
    rows->resize(size, emptyId);
    for (unsigned i = 0; i < count; i++) {
        int idId = Avatars()->navigators[i].id;
        SetNavigatorAt(idId, idId);
        SetNew(kind, idId, 0);
        bool curGiven = false;
        for (int j = 0; kFirstNavigators[j] != -1; j++) {
            if (idId == kFirstNavigators[j]) {
                SetOwned(kind, idId, 1);
                OwnedChanged(kind, idId);
                curGiven = true;
                break;
            }
        }
        if (!curGiven)
            SetOwned(kind, idId, 0);
    }
}

// FUNCTION: GC471 0x006226d0
void CNesysCommTask::ResetSounds()
{
    int kind = OWN_SOUNDS;
    std::vector<OwnedRow>* rows = &owned[kind];
    OwnedRow emptyId;
    ZeroMemory(&emptyId.entry, sizeof(emptyId.entry));
    emptyId.save = SAVE_NONE;
    unsigned count = Avatars()->soundSetCount;
    unsigned size = Avatars()->lastSoundSet + 1;
    rows->resize(size, emptyId);
    for (unsigned i = 0; i < count; i++) {
        int idId = Avatars()->soundSets[i].id;
        SetSoundsAt(idId, idId);
        SetNew(kind, idId, 0);
        bool curGiven = false;
        for (int j = 0; kFirstSounds[j] != -1; j++) {
            if (idId == kFirstSounds[j]) {
                SetOwned(kind, idId, 1);
                OwnedChanged(kind, idId);
                curGiven = true;
                break;
            }
        }
        if (!curGiven)
            SetOwned(kind, idId, 0);
    }
}

// FUNCTION: GC471 0x00622840
void CNesysCommTask::ResetTitles()
{
    int kind = OWN_TITLE;
    std::vector<OwnedRow>* rows = &owned[kind];
    OwnedRow emptyId;
    ZeroMemory(&emptyId.entry, sizeof(emptyId.entry));
    emptyId.save = SAVE_NONE;
    unsigned count = Avatars()->titleCount;
    unsigned size = Avatars()->lastTitle + 1;
    rows->resize(size, emptyId);
    for (unsigned i = 0; i < count; i++) {
        int idId = Avatars()->titles[i].id;
        SetTitleAt(idId, idId);
        SetNew(kind, idId, 0);
        bool curGiven = false;
        for (int j = 0; kFirstTitles[j] != -1; j++) {
            if (idId == kFirstTitles[j]) {
                SetOwned(kind, idId, 1);
                OwnedChanged(kind, idId);
                curGiven = true;
                break;
            }
        }
        if (!curGiven)
            SetOwned(kind, idId, 0);
    }
}

// FUNCTION: GC471 0x006229b0
void CNesysCommTask::ResetGoods()
{
    int kind = OWN_GOODS;
    std::vector<OwnedRow>* rows = &owned[kind];
    OwnedRow emptyId;
    ZeroMemory(&emptyId.entry, sizeof(emptyId.entry));
    emptyId.save = SAVE_NONE;
    unsigned count = Avatars()->goodsCount;
    unsigned size = Avatars()->lastGoods + 1;
    rows->resize(size, emptyId);
    for (unsigned i = 0; i < count; i++) {
        int idId = Avatars()->goods[i].id;
        SetGoodsAt(idId, idId);
        SetGoodsCount(idId, 0);
        SetNew(kind, idId, 0);
        bool curGiven = false;
        for (int j = 0; kFirstGoods[j] != -1; j++) {
            if (idId == kFirstGoods[j]) {
                SetOwned(kind, idId, 1);
                OwnedChanged(kind, idId);
                curGiven = true;
                break;
            }
        }
        if (!curGiven)
            SetOwned(kind, idId, 1);
    }
}

// FUNCTION: GC471 0x00622b30
void CNesysCommTask::ResetSkins()
{
    int kind = OWN_SKIN;
    std::vector<OwnedRow>* rows = &owned[kind];
    OwnedRow emptyId;
    ZeroMemory(&emptyId.entry, sizeof(emptyId.entry));
    emptyId.save = SAVE_NONE;
    unsigned count = Avatars()->skinCount;
    unsigned size = Avatars()->lastSkin + 1;
    rows->resize(size, emptyId);
    for (unsigned i = 0; i < count; i++) {
        int idId = Avatars()->skins[i].id;
        SetSkinAt(idId, idId);
        SetNew(kind, idId, 0);
        bool curGiven = false;
        for (int j = 0; kFirstSkins[j] != -1; j++) {
            if (idId == kFirstSkins[j]) {
                SetOwned(kind, idId, 1);
                OwnedChanged(kind, idId);
                curGiven = true;
                break;
            }
        }
        if (!curGiven)
            SetOwned(kind, idId, 0);
    }
}

// FUNCTION: GC471 0x00622ca0
void CNesysCommTask::ResetAvatars()
{
    int kind = OWN_AVATAR;
    std::vector<OwnedRow>* rows = &owned[kind];
    OwnedRow emptyId;
    ZeroMemory(&emptyId.entry, sizeof(emptyId.entry));
    emptyId.save = SAVE_NONE;
    unsigned count = Avatars()->count;
    unsigned size = Avatars()->lastAvatar + 1;
    rows->resize(size, emptyId);
    for (unsigned i = 0; i < count; i++) {
        int idId = Avatars()->items[i].id;
        SetAvatarAt(idId, idId);
        SetNew(kind, idId, 0);
        bool curGiven = false;
        for (int j = 0; kFirstAvatars[j] != -1; j++) {
            if (idId == kFirstAvatars[j]) {
                SetOwned(kind, idId, 1);
                OwnedChanged(kind, idId);
                curGiven = true;
                break;
            }
        }
        if (!curGiven)
            SetOwned(kind, idId, 0);
    }
}

// FUNCTION: GC471 0x00622e10
int CNesysCommTask::IsUnlocked(int song)
{
    for (int i = 0; i < (int)unlocks.size(); i++) {
        if (unlocks.at(i).song == song)
            return unlocks.at(i).isOpen;
    }
    return 0;
}

// FUNCTION: GC471 0x00622e80
int CNesysCommTask::UnlockValue(int song)
{
    for (int i = 0; i < (int)unlocks.size(); i++) {
        if (unlocks.at(i).song == song)
            return unlocks.at(i).value;
    }
    return 0;
}

// FUNCTION: GC471 0x00622ef0
int CNesysCommTask::KeysUsed(int song)
{
    for (int i = 0; i < (int)unlocks.size(); i++) {
        if (unlocks.at(i).song == song)
            return unlocks.at(i).keys;
    }
    return 0;
}

// FUNCTION: GC471 0x00622f60
void CNesysCommTask::SetRegionMet(int region, int count)
{
    for (int i = 0; i < (int)regions.size(); i++) {
        if (regions.at(i).entry.region == region && regions.at(i).entry.met != count) {
            regions.at(i).entry.met = count;
            RegionChanged(i);
            return;
        }
    }
}

// FUNCTION: GC471 0x00622ff0
int CNesysCommTask::RegionValue20(int region)
{
    for (int i = 0; i < (int)regions.size(); i++) {
        if (regions.at(i).entry.region == region)
            return regions.at(i).entry.value20;
    }
    return 0;
}

// FUNCTION: GC471 0x00623060
int CNesysCommTask::RegionValue1C(int region)
{
    for (int i = 0; i < (int)regions.size(); i++) {
        if (regions.at(i).entry.region == region)
            return regions.at(i).entry.value1C;
    }
    return 0;
}

// FUNCTION: GC471 0x006230d0
int CNesysCommTask::RegionMet(int region)
{
    for (int i = 0; i < (int)regions.size(); i++) {
        if (regions.at(i).entry.region == region)
            return regions.at(i).entry.met;
    }
    return 0;
}

// FUNCTION: GC471 0x00623140
void CNesysCommTask::ClearWaitingRewards()
{
    for (int i = 0; i < (int)eventRewards.size(); i++) {
        if (eventRewards.at(i).waiting) {
            SetRewardWaiting(i, 0);
            EventRewardChanged(i);
        }
    }
}

// FUNCTION: GC471 0x006231b0
std::vector<CardReward> CNesysCommTask::WaitingRewards() const
{
    std::vector<CardReward> waiting;
    for (int i = 0; i < (int)eventRewards.size(); i++) {
        if (eventRewards.at(i).waiting)
            waiting.push_back(eventRewards.at(i));
    }
    return waiting;
}

// FUNCTION: GC471 0x00623280
void CNesysCommTask::ListNavigators(std::vector<OwnedChoice>* out)
{
    int kind = OWN_NAVIGATOR;
    std::vector<OwnedRow>* rows = &owned[kind];
    out->clear();
    for (unsigned i = 0; i < rows->size(); i++) {
        if (IsOwned(kind, i) == true) {
            OwnedChoice choiceNo;
            choiceNo.id = NavigatorAt(i);
            choiceNo.isNew = IsNew(kind, i) == true ? 1 : 0;
            choiceNo.count = 0;
            NavigatorData* info = Avatars()->Navigator(choiceNo.id);
            if (info && info->enabled == 1)
                out->push_back(choiceNo);
        }
    }
}

// FUNCTION: GC471 0x00623360
void CNesysCommTask::ListSounds(std::vector<OwnedChoice>* out)
{
    int kind = OWN_SOUNDS;
    std::vector<OwnedRow>* rows = &owned[kind];
    out->clear();
    for (unsigned i = 0; i < rows->size(); i++) {
        if (IsOwned(kind, i) == true) {
            OwnedChoice choiceNo;
            choiceNo.id = SoundsAt(i);
            choiceNo.isNew = IsNew(kind, i) == true ? 1 : 0;
            choiceNo.count = 0;
            SoundSetData* info = Avatars()->SoundSet(choiceNo.id);
            if (info && info->enabled == 1)
                out->push_back(choiceNo);
        }
    }
}

// FUNCTION: GC471 0x00623440
void CNesysCommTask::ListMissingTitles(std::vector<OwnedChoice>* out)
{
    int kind = OWN_TITLE;
    std::vector<OwnedRow>* rows = &owned[kind];
    out->clear();
    for (unsigned i = 0; i < rows->size(); i++) {
        if (IsOwned(kind, i) == false) {
            OwnedChoice choiceNo;
            choiceNo.id = TitleAt(i);
            choiceNo.isNew = false;
            choiceNo.count = 0;
            TitleData* info = Avatars()->Title(choiceNo.id);
            if (info && info->enabled == 1)
                out->push_back(choiceNo);
        }
    }
}

// FUNCTION: GC471 0x00623500
void CNesysCommTask::ListTitles(std::vector<OwnedChoice>* out)
{
    int kind = OWN_TITLE;
    std::vector<OwnedRow>* rows = &owned[kind];
    out->clear();
    for (unsigned i = 0; i < rows->size(); i++) {
        if (IsOwned(kind, i) == true) {
            OwnedChoice choiceNo;
            choiceNo.id = TitleAt(i);
            choiceNo.isNew = IsNew(kind, i) == true ? 1 : 0;
            choiceNo.count = 0;
            TitleData* info = Avatars()->Title(choiceNo.id);
            if (info && info->enabled == 1)
                out->push_back(choiceNo);
        }
    }
}

// FUNCTION: GC471 0x006235e0
void CNesysCommTask::ListSkins(std::vector<OwnedChoice>* out)
{
    int kind = OWN_SKIN;
    std::vector<OwnedRow>* rows = &owned[kind];
    out->clear();
    for (unsigned i = 0; i < rows->size(); i++) {
        if (IsOwned(kind, i) == true) {
            OwnedChoice choiceNo;
            choiceNo.id = SkinAt(i);
            choiceNo.isNew = IsNew(kind, i) == true ? 1 : 0;
            choiceNo.count = 0;
            SkinData* info = Avatars()->Skin(choiceNo.id);
            if (info && info->enabled == 1)
                out->push_back(choiceNo);
        }
    }
}

// FUNCTION: GC471 0x006236c0
void CNesysCommTask::ListAvatars(std::vector<OwnedChoice>* out)
{
    int kind = OWN_AVATAR;
    std::vector<OwnedRow>* rows = &owned[kind];
    out->clear();
    for (unsigned i = 0; i < rows->size(); i++) {
        if (IsOwned(kind, i) == true) {
            OwnedChoice choiceNo;
            choiceNo.id = AvatarAt(i);
            choiceNo.isNew = IsNew(kind, i) == true ? 1 : 0;
            choiceNo.count = 0;
            ItemData* info = Avatars()->Find(choiceNo.id);
            if (info && info->enabled == 1)
                out->push_back(choiceNo);
        }
    }
}

// FUNCTION: GC471 0x006237a0
void CNesysCommTask::ResetRegions()
{
    RegionRow empty;
    ZeroMemory(&empty.entry, sizeof(empty.entry));
    empty.save = SAVE_NONE;
    regions.resize(56);
    for (unsigned i = 0; i < 56; i++) {
        regions.at(i) = empty;
        regions.at(i).entry.region = i;
    }
}

// FUNCTION: GC471 0x00623850
void CNesysCommTask::AddUnlock(int song, int keys, int value, int isOpen)
{
    UnlockRow row;
    memset(&row, 0, sizeof(row));
    row.save = SAVE_CHANGED;
    row.song = song;
    row.keys = keys;
    row.value = value;
    row.isOpen = isOpen;
    unlocks.push_back(row);
}

// FUNCTION: GC471 0x006238c0
void CNesysCommTask::SetUnlocked(int song, int isOpen)
{
    for (int i = 0; i < (int)unlocks.size(); i++) {
        if (unlocks.at(i).song == song && unlocks.at(i).isOpen != isOpen) {
            unlocks.at(i).isOpen = isOpen;
            UnlockChanged(i);
            return;
        }
    }
    AddUnlock(song, 0, 0, isOpen);
}

// FUNCTION: GC471 0x00623970
void CNesysCommTask::SetUnlockValue(int song, int value)
{
    for (int i = 0; i < (int)unlocks.size(); i++) {
        if (unlocks.at(i).song == song && unlocks.at(i).value != value) {
            unlocks.at(i).value = value;
            UnlockChanged(i);
            return;
        }
    }
    AddUnlock(song, 0, value, 0);
}

// FUNCTION: GC471 0x00623a20
void CNesysCommTask::SetKeysUsed(int song, int keys)
{
    for (int i = 0; i < (int)unlocks.size(); i++) {
        if (unlocks.at(i).song == song && unlocks.at(i).keys != keys) {
            unlocks.at(i).keys = keys;
            UnlockChanged(i);
            return;
        }
    }
    AddUnlock(song, keys, 0, 0);
}

// FUNCTION: GC471 0x00623ad0
void CNesysCommTask::ListMessages(std::vector<int>* out)
{
    int tried = 0;
    out->clear();
    for (unsigned i = 0; i < messages.size(); i++) {
        if (tried >= 10)
            break;
        int id = messages.at(i).id;
        MessageData* info = Avatars()->Message(id);
        if (info && info->enabled == 1)
            out->push_back(id);
        tried++;
    }
    if (out->size() == 0) {
        int count = 0;
        for (unsigned j = 0; j < (unsigned)Avatars()->messageCount; j++) {
            if (count >= 10)
                return;
            MessageData* info = &Avatars()->messages[j];
            if (info && info->enabled == 1 && info->isDefault) {
                int id = info->id;
                out->push_back(id);
            }
            count++;               // so only the first ten are looked at
        }
    }
}

// FUNCTION: GC471 0x00624190
void CNesysCommTask::ResetOwned()
{
    owned.clear();
    owned.resize(OWN_KINDS);
    ResetAvatars();
    ResetSkins();
    ResetGoods();
    ResetTitles();
    ResetSounds();
    ResetNavigators();
    ResetRegions();
    eventRewards.clear();
    ZeroMemory(&coins, sizeof(coins) + sizeof(coinSave));
    ZeroMemory(&trophies, sizeof(trophies));
    messages.clear();
    unlocks.clear();
}

// FUNCTION: GC471 0x00624260
void CNesysCommTask::ListGoods(std::vector<OwnedChoice>* out)
{
    int kind = OWN_GOODS;
    std::vector<OwnedRow>* rows = &owned[kind];
    out->clear();
    for (unsigned i = 0; i < rows->size(); i++) {
        int id = GoodsAt(i);
        if (id == 0) {
            OwnedChoice none;
            none.id = 0;
            none.count = 0;
            none.isNew = false;
            out->push_back(none);
            continue;
        } else if (id == 16) {     // an item for a game against others
            if (Options()->controllers != 1 && Options()->controllers != 3)
                continue;
            if (Rule()->alternate)
                continue;
        } else if (id == 20) {     // and one for a game alone
            if (Options()->controllers != 0)
                continue;
            if (Rule()->alternate)
                continue;
        } else if ((id == 14 || id == 15) && Rule()->alternate)
            continue;
        if (IsOwned(kind, i) == true) {
            OwnedChoice choice;
            choice.id = id;
            choice.isNew = IsNew(kind, i) == true ? 1 : 0;
            choice.count = GoodsCount(i);
            if (SignedIn() || (unsigned)choice.count > 0)
                out->push_back(choice);
        }
    }
}

/**
 * The time of now.
 * @param[out] out  Gets the same time. NULL for none.
 * @return Seconds since 1970, cut to 32 bits.
 * @callers CNesysCommTask::SetBestScore(), CNesysCommTask::SetBestChain(), CNesysCommTask::SetSecondScore(),
 *          CNesysCommTask::SetBestAdlibs()
 */
// FUNCTION: GC471 0x006243f0
static int Now(time_t* out)
{
    return (int)_time64(out);
}

// FUNCTION: GC471 0x00624410
CardEvent* CNesysCommTask::EventOf(int index)
{
    if (index < 0 || index >= 4)
        return NULL;
    return &cardEvents[index];
}

// FUNCTION: GC471 0x00624440
RankingInfo* CNesysCommTask::EventRankInfo()
{
    return &eventInfo;
}

// FUNCTION: GC471 0x00624460
CardData* CNesysCommTask::Card()
{
    return &card;
}

// FUNCTION: GC471 0x00624480
void CNesysCommTask::SetRowDifficulty(RecordRow* row, int difficulty)
{
    if (row)
        row->entry.difficulty = difficulty;
}

// FUNCTION: GC471 0x006244a0
void CNesysCommTask::SetRowSong(RecordRow* row, int song)
{
    if (row)
        row->entry.song = song;
}

// FUNCTION: GC471 0x006244c0
void CNesysCommTask::SetRowKind(RecordRow* row, int kind)
{
    if (row)
        row->entry.kind = kind;
}

// FUNCTION: GC471 0x00624570
void CNesysCommTask::ResetExtra()
{
    memset(&extra, 0, sizeof(extra));
    extra.place.folder = 0;
    extra.place.song = 65535;
    extra.place.difficulty = 0;
    for (unsigned i = 0; i < 17; i++)
        extra.hits[i] = 0;
    extra.plays = 0;
    extra.volume = 0;
    extra.vibration = -1;
    extra.vibrationChanges = 0;
    extra.sorting = 0;
    extra.unknown060 = 0;
    for (unsigned j = 0; j < 40; j++)
        extra.recent[j] = 0;
    ZeroMemory(&extra.stamps, sizeof(extra.stamps));
}

// FUNCTION: GC471 0x00624680
void CNesysCommTask::CardChanged()
{
    cardSave = SAVE_CHANGED;
}

// FUNCTION: GC471 0x006246a0
void CNesysCommTask::Clear(bool withCard)
{
    if (withCard == true) {
        ZeroMemory(card.card, sizeof(card.card));
        hasCardData = false;
    }
    sprintf_s(card.name, 33, "%s", kNoName);
    card.unknown034 = 0;
    card.unknown43C = 0;
    card.unknown440 = 0;
    card.version = 0;
    cardSave = SAVE_NONE;
}

// FUNCTION: GC471 0x00624740
int CNesysCommTask::KindOf(int group)
{
    return recordKinds[group];
}

// FUNCTION: GC471 0x00624760
RankingRow* CNesysCommTask::OwnEventRank()
{
    RankingRow* row = NULL;
    if (ownEventRank.size() > 0)
        row = &ownEventRank[0];
    return row;
}

// FUNCTION: GC471 0x006247a0
RankingRow* CNesysCommTask::OwnRank2()
{
    RankingRow* row = NULL;
    if (ownRank2.size() > 0)
        row = &ownRank2[0];
    return row;
}

// FUNCTION: GC471 0x006247e0
RankingRow* CNesysCommTask::OwnRank1()
{
    RankingRow* row = NULL;
    if (ownRank1.size() > 0)
        row = &ownRank1[0];
    return row;
}

// FUNCTION: GC471 0x00624820
void CNesysCommTask::SetSavedVersion(unsigned version)
{
    if (Card()->version != version) {
        Card()->version = version;
        CardChanged();
    }
}

// FUNCTION: GC471 0x00624860
unsigned CNesysCommTask::SavedVersion()
{
    if (IsReady() == true && SignedIn() == true) {
        CardData* data = Card();
        if (data)
            return data->version;
    }
    return 0;
}

// FUNCTION: GC471 0x006248b0
void CNesysCommTask::CopyName(char* out)
{
    if (IsReady() == true && out && SignedIn() == true) {
        CardData* data = Card();
        if (data) {
            ZeroMemory(out, 9);
            memcpy_s(out, 8, data->name, 8);
        }
    }
}

// FUNCTION: GC471 0x00624920
const char* CNesysCommTask::Name()
{
    if (IsReady() == true && SignedIn() == true) {
        CardData* data = Card();
        if (data)
            return data->name;
    }
    return "NO NAME";
}

// FUNCTION: GC471 0x00625200
void CNesysCommTask::RecordChanged(unsigned kind, unsigned song, unsigned difficulty)
{
    if (kind < records.size() && song < records[kind].size() && difficulty < records[kind][song].size())
        records[kind][song][difficulty].save = SAVE_CHANGED;
}

// FUNCTION: GC471 0x006252a0
RecordRow* CNesysCommTask::Record(unsigned kind, unsigned song, unsigned difficulty)
{
    RecordRow* row = NULL;
    if (kind < records.size() && song < records[kind].size() && difficulty < records[kind][song].size())
        row = &records[kind][song][difficulty];
    return row;
}

// FUNCTION: GC471 0x00625580
bool CNesysCommTask::CopyCard(char* out)
{
    if (out) {
        int size = 17;
        memset(out, 0, size);
        if (IsReady() == true && SignedIn() == true)
            memcpy_s(out, size, card.card, size);
    }
    return signedIn;
}

// FUNCTION: GC471 0x006255f0
void CNesysCommTask::BestChanged(int song, int difficulty)
{
    RecordChanged(REC_BEST, song, difficulty);
}

// FUNCTION: GC471 0x006256f0
RecordRow* CNesysCommTask::BestRecord(int song, int difficulty)
{
    return Record(REC_BEST, song, difficulty);
}

// FUNCTION: GC471 0x00625610
void CNesysCommTask::ChartChanged(int song, int difficulty)
{
    RecordChanged(REC_CHART, song, difficulty);
}

// FUNCTION: GC471 0x00625710
RecordRow* CNesysCommTask::ChartRecord(int song, int difficulty)
{
    return Record(REC_CHART, song, difficulty);
}

// FUNCTION: GC471 0x00625630
void CNesysCommTask::SongChanged(int song)
{
    RecordChanged(REC_SONG, song, 0);
}

// FUNCTION: GC471 0x00625730
RecordRow* CNesysCommTask::SongRecord(int song)
{
    return Record(REC_SONG, song, 0);
}

// FUNCTION: GC471 0x00625650
void CNesysCommTask::EventChanged()
{
    RecordChanged(REC_EVENT, 0, 0);
}

// FUNCTION: GC471 0x00625750
RecordRow* CNesysCommTask::EventRecord()
{
    return Record(REC_EVENT, 0, 0);
}

// FUNCTION: GC471 0x00625670
void CNesysCommTask::GoodsChanged()
{
    RecordChanged(REC_GOODS, 0, 0);
}

// FUNCTION: GC471 0x00625770
RecordRow* CNesysCommTask::GoodsRecord()
{
    return Record(REC_GOODS, 0, 0);
}

// FUNCTION: GC471 0x00625690
void CNesysCommTask::StreakChanged()
{
    RecordChanged(REC_STREAK, 0, 0);
}

// FUNCTION: GC471 0x00625790
RecordRow* CNesysCommTask::StreakRecord()
{
    return Record(REC_STREAK, 0, 0);
}

// FUNCTION: GC471 0x006256b0
void CNesysCommTask::TotalsChanged()
{
    RecordChanged(REC_TOTALS, 0, 0);
}

// FUNCTION: GC471 0x006257b0
RecordRow* CNesysCommTask::TotalsRecord()
{
    return Record(REC_TOTALS, 0, 0);
}

// FUNCTION: GC471 0x006256d0
void CNesysCommTask::ChoiceChanged()
{
    RecordChanged(REC_CHOICE, 0, 0);
}

// FUNCTION: GC471 0x006257d0
RecordRow* CNesysCommTask::ChoiceRecord()
{
    return Record(REC_CHOICE, 0, 0);
}

// FUNCTION: GC471 0x006257f0
void CNesysCommTask::SetBestAdlibs(int song, int difficulty, unsigned value)
{
    if (IsReady() == true && BestRecord(song, difficulty))
        BestRecord(song, difficulty)->entry.best.adlibs = min(kMost, value);
    if (IsReady() == true && BestRecord(song, difficulty))
        BestRecord(song, difficulty)->entry.best.adlibTime = Now(NULL);
    BestChanged(song, difficulty);
}

// FUNCTION: GC471 0x006258b0
void CNesysCommTask::SetSecondScore(int song, int difficulty, unsigned value)
{
    if (IsReady() == true && BestRecord(song, difficulty))
        BestRecord(song, difficulty)->entry.best.secondScore = min(1000000, value);
    if (IsReady() == true && BestRecord(song, difficulty))
        BestRecord(song, difficulty)->entry.best.secondTime = Now(NULL);
    BestChanged(song, difficulty);
}

// FUNCTION: GC471 0x00625970
void CNesysCommTask::SetBestChain(int song, int difficulty, unsigned value)
{
    if (IsReady() == true && BestRecord(song, difficulty))
        BestRecord(song, difficulty)->entry.best.chain = min(kMost, value);
    if (IsReady() == true && BestRecord(song, difficulty))
        BestRecord(song, difficulty)->entry.best.chainTime = Now(NULL);
    BestChanged(song, difficulty);
}

// FUNCTION: GC471 0x00625a30
void CNesysCommTask::SetBestScore(int song, int difficulty, unsigned value)
{
    if (IsReady() == true && BestRecord(song, difficulty))
        BestRecord(song, difficulty)->entry.best.score = min(1000000, value);
    if (IsReady() == true && BestRecord(song, difficulty))
        BestRecord(song, difficulty)->entry.best.scoreTime = Now(NULL);
    BestChanged(song, difficulty);
}

// FUNCTION: GC471 0x00625af0
void CNesysCommTask::SetBestMedal(int song, int difficulty, int value)
{
    if (IsReady() == true && ChartRecord(song, difficulty))
        ChartRecord(song, difficulty)->entry.chart.medal = value;
    ChartChanged(song, difficulty);
}

// FUNCTION: GC471 0x00625b50
void CNesysCommTask::SetPerfectCount(int song, int difficulty, unsigned value)
{
    if (IsReady() == true && ChartRecord(song, difficulty))
        ChartRecord(song, difficulty)->entry.chart.perfects = min(kMost, value);
    ChartChanged(song, difficulty);
}

// FUNCTION: GC471 0x00625bd0
void CNesysCommTask::SetFullChainCount(int song, int difficulty, unsigned value)
{
    if (IsReady() == true && ChartRecord(song, difficulty))
        ChartRecord(song, difficulty)->entry.chart.fullChains = min(kMost, value);
    ChartChanged(song, difficulty);
}

// FUNCTION: GC471 0x00625c50
void CNesysCommTask::SetNoMissCount(int song, int difficulty, unsigned value)
{
    if (IsReady() == true && ChartRecord(song, difficulty))
        ChartRecord(song, difficulty)->entry.chart.noMisses = min(kMost, value);
    ChartChanged(song, difficulty);
}

// FUNCTION: GC471 0x00625cd0
void CNesysCommTask::SetClearCount(int song, int difficulty, unsigned value)
{
    if (IsReady() == true && ChartRecord(song, difficulty))
        ChartRecord(song, difficulty)->entry.chart.clears = min(kMost, value);
    ChartChanged(song, difficulty);
}

// FUNCTION: GC471 0x00625d50
void CNesysCommTask::SetPlayCount(int song, int difficulty, unsigned value)
{
    if (IsReady() == true && ChartRecord(song, difficulty))
        ChartRecord(song, difficulty)->entry.chart.plays = min(kMost, value);
    ChartChanged(song, difficulty);
}

// FUNCTION: GC471 0x00625dd0
void CNesysCommTask::SetBestRank(int song, int difficulty, int value)
{
    if (IsReady() == true && ChartRecord(song, difficulty))
        ChartRecord(song, difficulty)->entry.chart.rank = value;
    ChartChanged(song, difficulty);
}

// FUNCTION: GC471 0x00625e30
void CNesysCommTask::SetSongNew(int song, int value)
{
    if (IsReady() == true && SongRecord(song))
        SongRecord(song)->entry.tune.isNew = value;
    SongChanged(song);
}

// FUNCTION: GC471 0x00625e80
void CNesysCommTask::SetSongBought(int song, int value)
{
    if (IsReady() == true && SongRecord(song))
        SongRecord(song)->entry.tune.bought = value;
    SongChanged(song);
}

// FUNCTION: GC471 0x00625ed0
void CNesysCommTask::SetSongSkin(int song, int value)
{
    if (IsReady() == true && SongRecord(song))
        SongRecord(song)->entry.tune.skin = value;
    SongChanged(song);
}

// FUNCTION: GC471 0x00625f20
void CNesysCommTask::SetEventPoints(int value)
{
    if (IsReady() == true && EventRecord())
        EventRecord()->entry.event.points = value;
    EventChanged();
}

// FUNCTION: GC471 0x00625f60
void CNesysCommTask::SetEventPlays(int value)
{
    if (IsReady() == true && EventRecord())
        EventRecord()->entry.event.plays = value;
    EventChanged();
}

// FUNCTION: GC471 0x00625fa0
void CNesysCommTask::SetItemClears13(int value)
{
    if (IsReady() == true && GoodsRecord())
        GoodsRecord()->entry.goods.clears13 = value;
    GoodsChanged();
}

// FUNCTION: GC471 0x00626ca0
int CNesysCommTask::ItemClears13()
{
    int value = 0;
    if (IsReady() == true)
        value = GoodsRecord() ? GoodsRecord()->entry.goods.clears13 : 0;
    return value;
}

// FUNCTION: GC471 0x00625fe0
void CNesysCommTask::SetItemClears12(int value)
{
    if (IsReady() == true && GoodsRecord())
        GoodsRecord()->entry.goods.clears12 = value;
    GoodsChanged();
}

// FUNCTION: GC471 0x00626cf0
int CNesysCommTask::ItemClears12()
{
    int value = 0;
    if (IsReady() == true)
        value = GoodsRecord() ? GoodsRecord()->entry.goods.clears12 : 0;
    return value;
}

// FUNCTION: GC471 0x00626020
void CNesysCommTask::SetItemClears10(int value)
{
    if (IsReady() == true && GoodsRecord())
        GoodsRecord()->entry.goods.clears10 = value;
    GoodsChanged();
}

// FUNCTION: GC471 0x00626d40
int CNesysCommTask::ItemClears10()
{
    int value = 0;
    if (IsReady() == true)
        value = GoodsRecord() ? GoodsRecord()->entry.goods.clears10 : 0;
    return value;
}

// FUNCTION: GC471 0x00626060
void CNesysCommTask::SetItemClears9(int value)
{
    if (IsReady() == true && GoodsRecord())
        GoodsRecord()->entry.goods.clears9 = value;
    GoodsChanged();
}

// FUNCTION: GC471 0x00626d90
int CNesysCommTask::ItemClears9()
{
    int value = 0;
    if (IsReady() == true)
        value = GoodsRecord() ? GoodsRecord()->entry.goods.clears9 : 0;
    return value;
}

// FUNCTION: GC471 0x006260a0
void CNesysCommTask::SetItemClears8(int value)
{
    if (IsReady() == true && GoodsRecord())
        GoodsRecord()->entry.goods.clears8 = value;
    GoodsChanged();
}

// FUNCTION: GC471 0x00626de0
int CNesysCommTask::ItemClears8()
{
    int value = 0;
    if (IsReady() == true)
        value = GoodsRecord() ? GoodsRecord()->entry.goods.clears8 : 0;
    return value;
}

// FUNCTION: GC471 0x006260e0
void CNesysCommTask::SetItemClears7(int value)
{
    if (IsReady() == true && GoodsRecord())
        GoodsRecord()->entry.goods.clears7 = value;
    GoodsChanged();
}

// FUNCTION: GC471 0x00626e30
int CNesysCommTask::ItemClears7()
{
    int value = 0;
    if (IsReady() == true)
        value = GoodsRecord() ? GoodsRecord()->entry.goods.clears7 : 0;
    return value;
}

// FUNCTION: GC471 0x00626120
void CNesysCommTask::SetItemClears6(int value)
{
    if (IsReady() == true && GoodsRecord())
        GoodsRecord()->entry.goods.clears6 = value;
    GoodsChanged();
}

// FUNCTION: GC471 0x00626e80
int CNesysCommTask::ItemClears6()
{
    int value = 0;
    if (IsReady() == true)
        value = GoodsRecord() ? GoodsRecord()->entry.goods.clears6 : 0;
    return value;
}

// FUNCTION: GC471 0x00626160
void CNesysCommTask::SetItemClears5(int value)
{
    if (IsReady() == true && GoodsRecord())
        GoodsRecord()->entry.goods.clears5 = value;
    GoodsChanged();
}

// FUNCTION: GC471 0x00626ed0
int CNesysCommTask::ItemClears5()
{
    int value = 0;
    if (IsReady() == true)
        value = GoodsRecord() ? GoodsRecord()->entry.goods.clears5 : 0;
    return value;
}

// FUNCTION: GC471 0x006261a0
void CNesysCommTask::SetItemClears4(int value)
{
    if (IsReady() == true && GoodsRecord())
        GoodsRecord()->entry.goods.clears4 = value;
    GoodsChanged();
}

// FUNCTION: GC471 0x00626f20
int CNesysCommTask::ItemClears4()
{
    int value = 0;
    if (IsReady() == true)
        value = GoodsRecord() ? GoodsRecord()->entry.goods.clears4 : 0;
    return value;
}

// FUNCTION: GC471 0x006261e0
void CNesysCommTask::SetItemClears(unsigned value)
{
    if (IsReady() == true && GoodsRecord())
        GoodsRecord()->entry.goods.clears = value;
    GoodsChanged();
}

// FUNCTION: GC471 0x00626230
void CNesysCommTask::SetRegions(unsigned __int64 bits)
{
    if (IsReady() == true && StreakRecord())
        StreakRecord()->entry.streak.regions = bits;
    StreakChanged();
}

// FUNCTION: GC471 0x00626280
void CNesysCommTask::SetNoMissRun(int value)
{
    if (IsReady() == true && StreakRecord())
        StreakRecord()->entry.streak.noMissRun = value;
    StreakChanged();
}

// FUNCTION: GC471 0x006262c0
void CNesysCommTask::SetLastNavigator(int value)
{
    if (IsReady() == true && TotalsRecord())
        TotalsRecord()->entry.totals.navigator = value;
    TotalsChanged();
}

// FUNCTION: GC471 0x00626300
void CNesysCommTask::SetTrophiesSeen(unsigned value)
{
    if (IsReady() == true && TotalsRecord())
        TotalsRecord()->entry.totals.trophiesSeen = min(kMost, value);
    TotalsChanged();
}

// FUNCTION: GC471 0x00626360
void CNesysCommTask::SetOnlineWins(unsigned value)
{
    if (IsReady() == true && TotalsRecord())
        TotalsRecord()->entry.totals.onlineWins = min(kMost, value);
    TotalsChanged();
}

// FUNCTION: GC471 0x006263c0
void CNesysCommTask::SetOnlineWinsNow(unsigned value)
{
    if (IsReady() == true && TotalsRecord())
        TotalsRecord()->entry.totals.onlineWinsNow = min(kMost, value);
    TotalsChanged();
}

// FUNCTION: GC471 0x00626420
void CNesysCommTask::SetLocalWins(unsigned value)
{
    if (IsReady() == true && TotalsRecord())
        TotalsRecord()->entry.totals.localWins = min(kMost, value);
    TotalsChanged();
}

// FUNCTION: GC471 0x00626480
void CNesysCommTask::SetLocalWinsNow(unsigned value)
{
    if (IsReady() == true && TotalsRecord())
        TotalsRecord()->entry.totals.localWinsNow = min(kMost, value);
    TotalsChanged();
}

// FUNCTION: GC471 0x006264e0
void CNesysCommTask::SetSoundId(int id)
{
    if (IsReady() == true && ChoiceRecord())
        ChoiceRecord()->entry.choice.sound = id;
    ChoiceChanged();
}

// FUNCTION: GC471 0x00626520
void CNesysCommTask::SetTitleId(int id)
{
    if (IsReady() == true && ChoiceRecord())
        ChoiceRecord()->entry.choice.title = id;
    ChoiceChanged();
}

// FUNCTION: GC471 0x00626560
void CNesysCommTask::SetAvatarId(int id)
{
    if (IsReady() == true && ChoiceRecord())
        ChoiceRecord()->entry.choice.avatar = id;
    ChoiceChanged();
}

// FUNCTION: GC471 0x006265a0
unsigned CNesysCommTask::BestAdlibs(int song, int difficulty)
{
    unsigned value = 0;
    if (IsReady() == true)
        value = BestRecord(song, difficulty) ? BestRecord(song, difficulty)->entry.best.adlibs : 0;
    return value;
}

// FUNCTION: GC471 0x00626610
unsigned CNesysCommTask::SecondScore(int song, int difficulty)
{
    unsigned value = 0;
    if (IsReady() == true)
        value = BestRecord(song, difficulty) ? BestRecord(song, difficulty)->entry.best.secondScore : 0;
    return value;
}

// FUNCTION: GC471 0x00626680
unsigned CNesysCommTask::BestChain(int song, int difficulty)
{
    unsigned value = 0;
    if (IsReady() == true)
        value = BestRecord(song, difficulty) ? BestRecord(song, difficulty)->entry.best.chain : 0;
    return value;
}

// FUNCTION: GC471 0x006266f0
unsigned CNesysCommTask::BestScore(int song, int difficulty)
{
    unsigned value = 0;
    if (IsReady() == true)
        value = BestRecord(song, difficulty) ? BestRecord(song, difficulty)->entry.best.score : 0;
    return value;
}

// FUNCTION: GC471 0x00626760
int CNesysCommTask::BestMedal(int song, int difficulty)
{
    int value = 0;
    if (IsReady() == true)
        value = ChartRecord(song, difficulty) ? ChartRecord(song, difficulty)->entry.chart.medal : 0;
    return value;
}

// FUNCTION: GC471 0x006267d0
unsigned CNesysCommTask::PerfectCount(int song, int difficulty)
{
    unsigned value = 0;
    if (IsReady() == true)
        value = ChartRecord(song, difficulty) ? ChartRecord(song, difficulty)->entry.chart.perfects : 0;
    return value;
}

// FUNCTION: GC471 0x00626840
unsigned CNesysCommTask::FullChainCount(int song, int difficulty)
{
    unsigned value = 0;
    if (IsReady() == true)
        value = ChartRecord(song, difficulty) ? ChartRecord(song, difficulty)->entry.chart.fullChains : 0;
    return value;
}

// FUNCTION: GC471 0x006268b0
unsigned CNesysCommTask::NoMissCount(int song, int difficulty)
{
    unsigned value = 0;
    if (IsReady() == true)
        value = ChartRecord(song, difficulty) ? ChartRecord(song, difficulty)->entry.chart.noMisses : 0;
    return value;
}

// FUNCTION: GC471 0x00626920
unsigned CNesysCommTask::ClearCount(int song, int difficulty)
{
    unsigned value = 0;
    if (IsReady() == true)
        value = ChartRecord(song, difficulty) ? ChartRecord(song, difficulty)->entry.chart.clears : 0;
    return value;
}

// FUNCTION: GC471 0x00626990
unsigned CNesysCommTask::PlayCount(int song, int difficulty)
{
    unsigned value = 0;
    if (IsReady() == true)
        value = ChartRecord(song, difficulty) ? ChartRecord(song, difficulty)->entry.chart.plays : 0;
    return value;
}

// FUNCTION: GC471 0x00626a00
int CNesysCommTask::BestRank(int song, int difficulty)
{
    if (PlayCount(song, difficulty) == 0)
        return 6;
    int value = 6;
    if (IsReady() == true)
        value = ChartRecord(song, difficulty) ? ChartRecord(song, difficulty)->entry.chart.rank : 6;
    return value;
}

// FUNCTION: GC471 0x00626a80
int CNesysCommTask::SongMark(int song)
{
    int value = 0;
    if (IsReady() == true)
        value = SongRecord(song) ? SongRecord(song)->entry.tune.mark : 0;
    return value;
}

// FUNCTION: GC471 0x00626ae0
int CNesysCommTask::IsSongNew(int song)
{
    int value = 0;
    if (IsReady() == true)
        value = SongRecord(song) ? SongRecord(song)->entry.tune.isNew : 0;
    return value;
}

// FUNCTION: GC471 0x00626b40
int CNesysCommTask::IsSongBought(int song)
{
    int value = 0;
    if (IsReady() == true)
        value = SongRecord(song) ? SongRecord(song)->entry.tune.bought : 0;
    return value;
}

// FUNCTION: GC471 0x00626ba0
int CNesysCommTask::SongSkin(int song)
{
    int value = 0;
    if (IsReady() == true)
        value = SongRecord(song) ? SongRecord(song)->entry.tune.skin : 0;
    return value;
}

// FUNCTION: GC471 0x00626c00
unsigned CNesysCommTask::EventPoints()
{
    int value = 0;
    if (IsReady() == true)
        value = EventRecord() ? EventRecord()->entry.event.points : 0;
    return value;
}

// FUNCTION: GC471 0x00626c50
int CNesysCommTask::EventPlays()
{
    int value = 0;
    if (IsReady() == true)
        value = EventRecord() ? EventRecord()->entry.event.plays : 0;
    return value;
}

// FUNCTION: GC471 0x00626f70
int CNesysCommTask::ItemClears()
{
    int value = 0;
    if (IsReady() == true)
        value = GoodsRecord() ? (int)GoodsRecord()->entry.goods.clears : 0;
    return value;
}

// FUNCTION: GC471 0x00626fc0
unsigned __int64 CNesysCommTask::Regions()
{
    unsigned __int64 value = 0;
    if (IsReady() == true)
        value = StreakRecord() ? StreakRecord()->entry.streak.regions : 0;
    return value;
}

// FUNCTION: GC471 0x00627030
int CNesysCommTask::NoMissRun()
{
    int value = 0;
    if (IsReady() == true)
        value = StreakRecord() ? StreakRecord()->entry.streak.noMissRun : 0;
    return value;
}

// FUNCTION: GC471 0x00627080
int CNesysCommTask::LastNavigator()
{
    int value = 0;
    if (IsReady() == true)
        value = TotalsRecord() ? TotalsRecord()->entry.totals.navigator : 0;
    return value;
}

// FUNCTION: GC471 0x006270d0
unsigned CNesysCommTask::TrophiesSeen()
{
    unsigned value = 0;
    if (IsReady() == true)
        value = TotalsRecord() ? TotalsRecord()->entry.totals.trophiesSeen : 0;
    return value;
}

// FUNCTION: GC471 0x00627120
unsigned CNesysCommTask::OnlineWins()
{
    unsigned value = 0;
    if (IsReady() == true)
        value = TotalsRecord() ? TotalsRecord()->entry.totals.onlineWins : 0;
    return value;
}

// FUNCTION: GC471 0x00627170
unsigned CNesysCommTask::OnlineWinsNow()
{
    unsigned value = 0;
    if (IsReady() == true)
        value = TotalsRecord() ? TotalsRecord()->entry.totals.onlineWinsNow : 0;
    return value;
}

// FUNCTION: GC471 0x006271c0
unsigned CNesysCommTask::LocalWins()
{
    unsigned value = 0;
    if (IsReady() == true)
        value = TotalsRecord() ? TotalsRecord()->entry.totals.localWins : 0;
    return value;
}

// FUNCTION: GC471 0x00627210
unsigned CNesysCommTask::LocalWinsNow()
{
    unsigned value = 0;
    if (IsReady() == true)
        value = TotalsRecord() ? TotalsRecord()->entry.totals.localWinsNow : 0;
    return value;
}

// FUNCTION: GC471 0x00627260
int CNesysCommTask::SoundId()
{
    int value = 0;
    if (IsReady() == true)
        value = ChoiceRecord() ? ChoiceRecord()->entry.choice.sound : 0;
    return value;
}

// FUNCTION: GC471 0x006272b0
int CNesysCommTask::TitleId()
{
    int value = 0;
    if (IsReady() == true)
        value = ChoiceRecord() ? ChoiceRecord()->entry.choice.title : 0;
    return value;
}

// FUNCTION: GC471 0x00627300
int CNesysCommTask::Kind()
{
    int value = 0;
    if (IsReady() == true)
        value = ChoiceRecord() ? ChoiceRecord()->entry.choice.look : 0;
    return value;
}

// FUNCTION: GC471 0x00627350
int CNesysCommTask::GuideKind()
{
    int value = 0;
    if (IsReady() == true)
        value = ChoiceRecord() ? ChoiceRecord()->entry.choice.guide : 0;
    return value;
}

// FUNCTION: GC471 0x006273a0
int CNesysCommTask::AvatarId()
{
    int value = 0;
    if (IsReady() == true)
        value = ChoiceRecord() ? ChoiceRecord()->entry.choice.avatar : 0;
    return value;
}

// FUNCTION: GC471 0x006273f0
void CNesysCommTask::DropDisabledTitle()
{
    if (Avatars()->Title(TitleId())->enabled == 0)
        SetTitleId(0);
}

// FUNCTION: GC471 0x00627420
void CNesysCommTask::DropDisabledAvatar()
{
    if (Avatars()->Find(AvatarId())->enabled == 0)
        SetAvatarId(0);
}

// FUNCTION: GC471 0x00627aa0
void CNesysCommTask::ResetRecords()
{
    RecordRow emptyId;
    memset(&emptyId.entry, 0, sizeof(emptyId.entry));
    emptyId.save = SAVE_NONE;
    records.clear();
    records.resize(REC_KINDS);
    for (unsigned i = 0; i < 5; i++) {
        records[i].resize(1);
        records[i][0].resize(1, emptyId);
        RecordRow* row = Record(i, 0, 0);
        if (i != REC_EVENT) {
            SetRowKind(row, recordKinds[i]);
            SetRowSong(row, 0);
            SetRowDifficulty(row, 0);
            RecordChanged(i, 0, 0);
        } else {
            if (Event()->IsActive())
                recordKinds[i] = Event()->id + 100;
            else
                recordKinds[i] = 100;
            SetRowKind(row, recordKinds[i]);
            SetRowSong(row, 0);
            SetRowDifficulty(row, 0);
        }
    }
    SetAvatarId(0);
    std::vector<RecordRow> rowsNo;
    unsigned count = Avatars()->songCount;
    unsigned size = Avatars()->lastSong + 1;
    rowsNo.resize(1, emptyId);
    records[REC_SONG].resize(size, rowsNo);
    for (unsigned curJ = 0; curJ < count; curJ++) {
        SongData* info = &Avatars()->songs[curJ];
        int song = info->id;
        RecordRow* myRow = Record(REC_SONG, song, 0);
        SetRowKind(myRow, recordKinds[REC_SONG]);
        SetRowSong(myRow, song);
        SetRowDifficulty(myRow, 0);
    }
    rowsNo.resize(4, emptyId);
    for (unsigned k = REC_CHART; k <= REC_BEST; k++) {
        records[k].resize(size, rowsNo);
        for (unsigned lId = 0; lId < count; lId++) {
            SongData* info = &Avatars()->songs[lId];
            int song = info->id;
            for (unsigned difficultyValue = 0; difficultyValue < 4; difficultyValue++) {
                RecordRow* row = Record(k, song, difficultyValue);
                SetRowKind(row, recordKinds[k]);
                SetRowSong(row, song);
                SetRowDifficulty(row, difficultyValue);
            }
        }
    }
}

// FUNCTION: GC471 0x006285f0
void CNesysCommTask::Forget(bool withCard)
{
    Clear(withCard);
    ResetRecords();
    ResetOwned();
    ResetExtra();
    memset(cardEvents, 0, sizeof(cardEvents));
    played.clear();
    memset(&log, 0, sizeof(log));
    log.kind = -1;
    ownRank1.clear();
    ownRank2.clear();
    ownEventRank.clear();
    signedIn = false;
    cardNew = false;
    cardLocked = false;
    unknown060 = false;
    firstVisit = false;
}

// FUNCTION: GC471 0x006287b0
void CNesysCommTask::SetSignTime(bool show, float seconds)
{
    if (show == true)
        signTime = seconds;
}

// FUNCTION: GC471 0x00628890
bool CNesysCommTask::IsBusy()
{
    return signLabel ? true : false;
}

// FUNCTION: GC471 0x006288b0
void CNesysCommTask::StopSign(bool saved, bool fresh)
{
    if (sign.Valid()) {
        if (fresh == true)
            sign.Get()->Goto("jf_ini");
        else if (saved == true)
            sign.Get()->Goto("jf_save_end");
        signLabel = NULL;
    }
}

// FUNCTION: GC471 0x00628920
void CNesysCommTask::ShowSign(bool show, int label)
{
    if (sign.Valid() && show == true && label < 6) {
        signLabel = signLabels[label];
        if (signLabel)
            sign.Get()->Goto(signLabel);
    }
}

// FUNCTION: GC471 0x00628980
void CNesysCommTask::StartSign(bool show, bool unused)
{
    if (sign.Valid() && show == true) {
        sign.Get()->Goto("jf_save_start");
        if (unused) {
        }
        for (unsigned i = 0; i < 1; i++) {
            TextField* text = ((TextMovie*)sign.Get())->Find(signTexts[i]);
            if (text)
                text->SetText("");
        }
    }
}

// FUNCTION: GC471 0x00628a10
void CNesysCommTask::OnFrameLabel(Anim::Instance* clip, Anim::Frame* frame)
{
    if (IsReady() == true) {
        if (!CompareText("tg_save_start", frame->name)) {
            if (signLabel == NULL) {
                if (current)
                    ShowSign(current->ShowsBusy(), 1);
            } else
                sign.Get()->Goto(signLabel);
        } else
            CompareText("tg_save_end", frame->name);
    }
}

// FUNCTION: GC471 0x00628ab0
void CNesysCommTask::Term()
{
    if (Region() == 0)
        Movies()->cache.Get()->Drop(signMovie);
    else
        Movies()->cache.Get()->Drop(signMovieEnglish);
    Movies()->RemoveHandler(this);
}

// FUNCTION: GC471 0x00628b30
void CNesysCommTask::ShowSignResult(int result, bool show)
{
    int label;
    if (result == 0)
        label = 2;
    else
        label = 3;
    ShowSign(show, label);
}

// FUNCTION: GC471 0x00628b70
void CNesysCommTask::StepRequests()
{
    if (IsReady() == true) {
        std::vector<Process*>::iterator it = requests.begin();
        if (it != requests.end()) {
            if (current != *it) {
                current = *it;
                StartSign(current->ShowsBusy(), current->ShowsEnd());
            }
            if (!current->Step(this)) {
                ShowSign(current->ShowsBusy(), 1);
                if (current->State() == 3) {
                    int label = 5;
                    switch (current->Result()) {
                    case 0:
                        label = 4;
                        break;
                    case 1:
                        label = 5;
                        break;
                    }
                    ShowSign(current->ShowsBusy(), label);
                    SetSignTime(current->ShowsBusy(), 5.0f);
                } else {
                    ShowSignResult(current->Result(), current->ShowsBusy());
                    SetSignTime(current->ShowsBusy(), 2.0f);
                }
                if (current) {
                    delete current;
                    current = NULL;
                }
                requests.erase(it);
            }
        }
        if (signTime > 0.0f) {
            signTime = max(0.0f, signTime - AppTimer()->Seconds());
            if (signTime <= 0.0f)
                StopSign(true, false);
        }
    }
}

// FUNCTION: GC471 0x00628de0
int CNesysCommTask::RequestState(int id)
{
    int state = 4;
    if (IsReady() == true) {
        std::vector<Process*>::iterator it;
        for (it = requests.begin(); it != requests.end(); it++) {
            if ((*it)->Id() == id) {
                return (*it)->State();
            }
        }
    }
    return state;
}

// FUNCTION: GC471 0x00628e90
void CNesysCommTask::Draw()
{
    if (IsReady() == true && signState == 2 && sign.Valid())
        Movies()->Draw(sign, 1700.0f, 0);
}

// FUNCTION: GC471 0x00628f00
void CNesysCommTask::Update()
{
    switch (signState) {
    case 1:
        if (Movies()->cache.Get()->Loaded() == true) {
            if (Region() == 0)
                sign = Movies()->cache.Get()->Make(signMovie);
            else
                sign = Movies()->cache.Get()->Make(signMovieEnglish);
            signState = 2;
        }
        break;
    case 2:
        StepRequests();
        break;
    case 3:
        if (Movies()->cache.Get()->Loaded() == true)
            signState = 0;
        break;
    }
}

// FUNCTION: GC471 0x00629070
void CNesysCommTask::Init()
{
    signState = 0;
    sign.Clear(0);
    if (Movies()->AddHandler(this) == 1) {
        if (Region() == 0) {
            if (Movies()->cache.Get()->Request(signMovie, signMatrix) == 1 && Movies()->cache.Get()->StartLoading() == 1)
                signState = 1;
        } else {
            if (Movies()->cache.Get()->Request(signMovieEnglish, signMatrixEnglish) == 1 && Movies()->cache.Get()->StartLoading() == 1)
                signState = 1;
        }
    }
}

// FUNCTION: GC471 0x00629180
CNesysCommTask::~CNesysCommTask()
{

}

// FUNCTION: GC471 0x00629330
CNesysCommTask::CNesysCommTask()
    : ready(false), signState(0), signTime(0.0f), sign(0), signLabel(NULL), signedIn(false), cardNew(false), cardLocked(false),
      hasCardData(false), unknown060(false), musicLoaded(false), musicTime(0), rankingsLoaded(false), rankingTime(0)
{
    requests.clear();
    current = NULL;
    memset(&card, 0, sizeof(card));
}

// FUNCTION: GC471 0x006295e0
bool CNesysCommTask::IsOnline()
{
    return Options()->online;
}

// FUNCTION: GC471 0x00629600
bool CNesysCommTask::Reset()
{
    ready = false;
    StopSign(false, true);
    std::vector<Process*>::iterator it;
    while (it = requests.begin(), it != requests.end()) {
        if (*it) {
            delete *it;
            *it = NULL;
        }
        requests.erase(it);
    }
    Forget(true);
    ClearRankings();
    ClearUnlockRewards();
    ResetMusic();
    ready = true;
    return ready;
}

// FUNCTION: GC471 0x006568e0
UnlockRewardRow* CNesysCommTask::UnlockReward(int index)
{
    UnlockRewardRow* row = NULL;
    if (index < (int)unlockRewards.size())
        row = &unlockRewards[index];
    return row;
}

// FUNCTION: GC471 0x00656930
void CNesysCommTask::ClearUnlockRewards()
{
    unlockRewards.clear();
    rewardTime = 0;
    rewardsLoaded = false;
}

// FUNCTION: GC471 0x00656ab0
RankingInfo* CNesysCommTask::RankingInfo5()
{
    RankingInfo* found = NULL;
    if (IsReady() == true && HasRankings() == true)
        found = &info5;
    return found;
}

// FUNCTION: GC471 0x00656b00
RankingInfo* CNesysCommTask::RankingInfo3()
{
    RankingInfo* found = NULL;
    if (IsReady() == true && HasRankings() == true)
        found = &info3;
    return found;
}

// FUNCTION: GC471 0x00656b50
RankingInfo* CNesysCommTask::RankingInfo2()
{
    RankingInfo* found = NULL;
    if (IsReady() == true && HasRankings() == true)
        found = &info2;
    return found;
}

// FUNCTION: GC471 0x00656ba0
RankingInfo* CNesysCommTask::RankingInfo1()
{
    RankingInfo* found = NULL;
    if (IsReady() == true && HasRankings() == true)
        found = &info1;
    return found;
}

// FUNCTION: GC471 0x00656bf0
std::vector<RankingRow>* CNesysCommTask::Ranking5()
{
    std::vector<RankingRow>* found = NULL;
    if (IsReady() == true && HasRankings() == true)
        found = &ranking5;
    return found;
}

// FUNCTION: GC471 0x00656c40
std::vector<RegionRankingRow>* CNesysCommTask::Ranking4()
{
    std::vector<RegionRankingRow>* found = NULL;
    if (IsReady() == true && HasRankings() == true)
        found = &ranking4;
    return found;
}

// FUNCTION: GC471 0x00656c90
std::vector<RankingRow>* CNesysCommTask::Ranking3()
{
    std::vector<RankingRow>* found = NULL;
    if (IsReady() == true && HasRankings() == true)
        found = &ranking3;
    return found;
}

// FUNCTION: GC471 0x00656ce0
std::vector<RankingRow>* CNesysCommTask::Ranking2()
{
    std::vector<RankingRow>* found = NULL;
    if (IsReady() == true && HasRankings() == true)
        found = &ranking2;
    return found;
}

// FUNCTION: GC471 0x00656d30
std::vector<RankingRow>* CNesysCommTask::Ranking1()
{
    std::vector<RankingRow>* found = NULL;
    if (IsReady() == true && HasRankings() == true)
        found = &ranking1;
    return found;
}

// FUNCTION: GC471 0x00656d80
void CNesysCommTask::ClearRankings()
{
    ranking1.clear();
    ranking2.clear();
    ranking3.clear();
    ranking4.clear();
    ranking5.clear();
    rankingTime = 0;
    rankingsLoaded = false;
}

// FUNCTION: GC471 0x00656f40
bool CNesysCommTask::IsMusicEarly(unsigned song)
{
    bool early = false;
    if (IsReady() == true && song < music.size())
        early = music[song].isEarly;
    return early;
}

// FUNCTION: GC471 0x00656fa0
MusicRow* CNesysCommTask::Music(unsigned song)
{
    MusicRow* row = NULL;
    if (song < music.size())
        row = &music[song];
    return row;
}

// FUNCTION: GC471 0x00656ff0
bool CNesysCommTask::IsMusicPushed(unsigned song)
{
    bool pushed = false;
    if (IsReady() == true) {
        MusicRow* row = Music(song);
        if (row)
            pushed = row->entry.isPushed ? true : false;
    }
    return pushed;
}

// FUNCTION: GC471 0x00657040
bool CNesysCommTask::IsMusicOpen(unsigned song)
{
    bool open = false;
    if (IsReady() == true) {
        MusicRow* row = Music(song);
        if (row)
            open = row->entry.isOpen ? true : false;
    }
    return open;
}

// FUNCTION: GC471 0x00657090
void CNesysCommTask::ResetMusic()
{
    MusicRow emptyId;
    memset(&emptyId.entry, 0, sizeof(emptyId.entry));
    emptyId.entry.isNew = 0;
    emptyId.entry.isOpen = 0;
    emptyId.entry.isPushed = 0;
    emptyId.hasExtra = false;
    emptyId.isEarly = false;
    emptyId.isListed = 0;
    int count = Avatars()->songCount;
    int size = Avatars()->lastSong + 1;
    music.clear();
    music.resize(size, emptyId);
    for (int i = 0; i < size; i++) {
        SongData* info = Avatars()->Song(i);
        if (info) {
            if (Region() == 0 || (Region() != 0 && info->overseas == 1)) {
                if (info->offline == 1)
                    music[i].entry.isOpen = 1;
            }
        }
    }
    songs.clear();
    lockedSongs.clear();
    extraStates.clear();
    extraStates.resize(size, EXTRA_NONE);
    keysFor.clear();
    keysFor.resize(size, 0);
    musicTime = 0;
    musicLoaded = false;
}

// FUNCTION: GC471 0x006573e0
bool CNesysCommTask::HasExtra(unsigned song)
{
    bool has = false;
    if (IsReady() == true && song < music.size() && IsOnline() == true)
        has = music[song].hasExtra;
    return has;
}

// FUNCTION: GC471 0x00657450
bool CNesysCommTask::IsMusicNew(unsigned song, int unused)
{
    bool isNew = false;
    if (IsReady() == true) {
        MusicRow* row = Music(song);
        if (row && IsOnline() == true)
            isNew = row->entry.isNew ? true : false;
    }
    return isNew;
}

/**
 * Unlock keys that the campaigns give for playing a song. If more than one names the song, the highest number counts.
 * @param song  Song id.
 * @return Number of keys, 0 for none. Always 0 in our program, because Campaign::Load() finds nothing.
 * @callers CNesysCommTask::ListSongs()
 */
// FUNCTION: GC471 0x006574b0
static int KeyCost(int song)
{
    int keys = 0;
    for (int i = 0; i < 3; i++) {
        if (Offers()->keyOption[i] == 0)
            continue;
        for (int j = 0; j < (int)Offers()->keySongs[i].size(); j++) {
            if (Offers()->keySongs[i].at(j) == song)
                keys = max(keys, Offers()->keyOption[i]);
        }
    }
    return keys;
}

#ifdef PORT_FILES                  // the port offers every song
void OpenSongs(CNesysCommTask* session);
void OpenExtras(CNesysCommTask* session);
#endif

// FUNCTION: GC471 0x00657580
void CNesysCommTask::ListSongs()
{
    int countNo = Avatars()->songCount;
    int sizeNo = Avatars()->lastSong + 1;
    bool online = IsOnline();
    bool curKnown = SignedIn();
    SongChoice choice;
    bool all;
    songs.clear();
    lockedSongs.clear();
    extraStates.clear();
    extraStates.resize(sizeNo, EXTRA_NONE);
    keysFor.clear();
    keysFor.resize(sizeNo, 0);
#ifdef PORT_FILES
    OpenSongs(this);
#endif
    levelLimit = 10;
    for (int song = 0; song < sizeNo; song++) {
        SongData* info = Avatars()->Song(song);
        if (info) {
            choice.id = song;
            choice.isNew = false;
            choice.isPushed = false;
            choice.isMarked = false;
            keysFor[song] = KeyCost(song);
            if (Region() == 0 || (Region() != 0 && info->overseas == 1)) {
                if (online == true) {
                    if (IsMusicOpen(song) == true || IsMusicEarly(song) == true) {
                        if (IsMusicNew(song, 1) && PlayCount(song, 0) <= 0 && PlayCount(song, 1) <= 0 && PlayCount(song, 2) <= 0
                            && PlayCount(song, 3) <= 0)
                            SetSongNew(song, 1);
                        if (IsSongBought(song) == 1) {
                            choice.isNew = IsMusicNew(song, 0);
                            choice.isPushed = IsMusicPushed(song);
                            choice.isMarked = SongMark(song) == 1 ? 1 : 0;
                            songs.push_back(choice);
                        } else if (info->price == 0) {
                            choice.isNew = IsMusicNew(song, 0);
                            choice.isPushed = IsMusicPushed(song);
                            choice.isMarked = SongMark(song) == 1 ? 1 : 0;
                            songs.push_back(choice);
                        } else if (info->price > 0) {
                        } else {
                            if (curKnown == true)
                                lockedSongs.push_back(+song);
                        }
                    }
                    if (Rule()->alternate == 0) {
                        // Every chart cleared with the best rank opens the next one.
                        all = true;
                        for (int i = 0; i < 3; i++) {
                            RecordRow* row = NULL;
                            row = ChartRecord(song, i);
                            if (row == NULL || PlayCount(song, i) == 0) {
                                all = false;
                                continue;
                            }
                            if (row->entry.chart.rank != 0) {
                                all = false;
                                continue;
                            }
                            levelLimit = min(max(info->level[i] + 1, levelLimit), 15);
                        }
                        if (info->chart[3][0] != 0 && HasExtra(song)) {
                            if (all) {
                                RecordRow* row = ChartRecord(song, 3);
                                if (row && PlayCount(song, 3) != 0) {
                                    if (row->entry.chart.rank == 0)
                                        levelLimit = min(max(info->level[3] + 1, levelLimit), 15);
                                }
                                extraStates[song] = EXTRA_OPEN;
                            } else
                                extraStates[song] = EXTRA_LOCKED;
                        }
                    } else {
                        levelLimit = 15;
                        if (info->chart[3][0] != 0 && HasExtra(song))
                            extraStates[song] = EXTRA_OPEN;
                    }
                } else if (info->offline == 1) {
                    choice.isNew = IsMusicNew(song, 0);
                    songs.push_back(choice);
                    if (info->chart[3][0] != 0 && HasExtra(song))
                        extraStates[song] = EXTRA_OPEN;
                }
            }
        }
    }
#ifdef PORT_FILES
    OpenExtras(this);
#endif
}

// FUNCTION: GC471 0x00657b40
void CNesysCommTask::AddRecent(int song)
{
    if (IsReady() == true) {
        int list[40] = { 0 };
        unsigned from = 0;
        list[0] = song;
        for (unsigned i = 1; i < 40; i++) {
            if (i >= 40)
                break;
            if (extra.recent[from] == song)
                from++;
            list[i] = extra.recent[from];
            from++;
        }
        for (unsigned j = 0; j < 40; j++)
            extra.recent[j] = list[j];
    }
}

// FUNCTION: GC471 0x00657c70
unsigned CNesysCommTask::HitCount(int kind)
{
    unsigned count = 0;
    if (IsReady() == true && (unsigned)kind < 17)
        count = extra.hits[kind];
    return count;
}

// FUNCTION: GC471 0x00657cb0
void CNesysCommTask::CountHit(int kind)
{
    if (IsReady() == true && (unsigned)kind < 17)
        extra.hits[kind] = min(99999999, extra.hits[kind] + 1);
}

// FUNCTION: GC471 0x00657d20
bool CNesysCommTask::ChangeCoins(int amount, bool spend)
{
    bool done = false;
    if (IsReady() == true) {
        if (!spend) {
            SetCoinBalance(CoinBalance() + amount);
            SetCoinsEarned(CoinsEarned() + amount);
            SetCoinsTotal(CoinsTotal() + amount);
            CoinsChanged();
            done = true;
        } else {
            SetCoinBalance(CoinBalance() - amount);
            CoinsChanged();
            done = true;
        }
    }
    return done;
}

// FUNCTION: GC471 0x00657dc0
bool CNesysCommTask::LogGame(const char* title, int a, int b, int c, CPlayerData* player)
{
    bool done = false;
    if (IsReady() == true) {
        strcpy(log.title, title);
        unsigned scoreNoId = 0;
        int curSum = 0;
        int last = 0;
        PlayResult result;
        for (int j = 0; j < (int)player->ResultCount(); j++) {
            player->GetResult(j, &result);
            if (j == 0) {
                log.song[0] = result.stage;
                log.difficulty[0] = result.difficulty;
                log.item[0] = result.item;
            } else if (j == 1) {
                log.song[1] = result.stage;
                log.difficulty[1] = result.difficulty;
                log.item[1] = result.item;
            } else if (j == 2) {
                log.song[2] = result.stage;
                log.difficulty[2] = result.difficulty;
                log.item[2] = result.item;
            }
            scoreNoId += result.base + result.chainBonus + result.clearBonus;
            curSum += result.unknown6C;
            last = result.unknown74;
        }
        log.kind = a;
        log.value18 = c;
        log.value1C = 0;
        log.value20 = b;
        log.score = scoreNoId;
        log.unknown28 = curSum;
        log.unknown2C = last;
        done = true;
    }
    return done;
}

// FUNCTION: GC471 0x00658000
int CNesysCommTask::Badge(int song, int difficulty)
{
    int badge = 0;
    if (!IsReady() || ChartRecord(song, difficulty) == NULL || PlayCount(song, difficulty) == 0)
        return badge;
    if (ChartRecord(song, difficulty)->entry.chart.medal == 0) {
        switch (ChartRecord(song, difficulty)->entry.chart.rank) {
        case 0:
            badge = 6;
            break;
        case 1:
            badge = 5;
            break;
        case 2:
            badge = 4;
            break;
        case 3:
            badge = 3;
            break;
        case 4:
            badge = 2;
            break;
        case 5:
            badge = 1;
            break;
        case 6:
            badge = 0;
            break;
        default:
            badge = 0;
            break;
        }
    } else {
        switch (ChartRecord(song, difficulty)->entry.chart.medal) {
        case 0:
            badge = 0;
            break;
        case 1:
            badge = 7;
            break;
        case 2:
            badge = 8;
            break;
        default:
            badge = 0;
            break;
        }
    }
    return badge;
}

// FUNCTION: GC471 0x00658150
bool CNesysCommTask::Describe(CPlayerData* player)
{
    bool done = false;
    if (IsReady() == true && SignedIn() == true) {
        char text[256];
        ConvertText(Name(), -1, text, 256);
        player->SetName(text);
        player->SetAvatarId(AvatarId());
        player->SetTitleId(TitleId());
        done = true;
    }
    return done;
}

// FUNCTION: GC471 0x006582e0
bool CNesysCommTask::StartGame()
{
    bool done = false;
    if (IsReady() == true) {
        if (extra.plays < 0xFFFFFFFF)
            extra.plays++;
        ProcessGameStart* curMade = new ProcessGameStart(this, false);
        ProcessGameStart* request = curMade;
        if (request) {
            if (request->Send(this)) {
                requests.push_back(request);
                done = true;
            } else if (request) {
                delete request;
                request = NULL;
            }
        }
    }
    return done;
}

// FUNCTION: GC471 0x006583d0
bool CNesysCommTask::AddOnlineGame(int points, int wins, int beaten)
{
    bool done = false;
    if (IsReady() == true) {
        if (Options()->IsEvent()) {
            SetEventPlays(EventPlays() + 1);
            SetEventPoints(EventPoints() + points);
            SetOnlineWinsNow(OnlineWinsNow() + wins);
            SetOnlineWins(OnlineWins() + beaten);
        }
        done = true;
    }
    return done;
}

// FUNCTION: GC471 0x00658460
bool CNesysCommTask::AddLocalWins(unsigned beaten)
{
    bool done = false;
    if (IsReady() == true) {
        if (Options()->controllers == 1 && beaten > 0) {
            SetLocalWinsNow(LocalWinsNow() + beaten);
            SetLocalWins(LocalWins() + beaten);
        }
        done = true;
    }
    return done;
}

// FUNCTION: GC471 0x006584d0
bool CNesysCommTask::SaveChoices(int avatar, int title, int navigator, const SongPlace* place, int sorting)
{
    bool done = false;
    if (IsReady() == true) {
        SetSavedVersion(Config()->VersionNumber());
        SetAvatarId(avatar);
        SetTitleId(title);
        SetLastNavigator(navigator);
        SetTrophiesSeen(TrophyCount());
        if (!Options()->IsEvent()) {
            extra.place = *place;
            extra.sorting = sorting;
        }
        ProcessGameEnd* request = new ProcessGameEnd(this, SignedIn() == true && Rule()->alternate == 0);
        if (request) {
            if (request->Send(this)) {
                requests.push_back(request);
                done = true;
            } else if (request) {
                delete request;
                request = NULL;
            }
        }
    }
    return done;
}

// FUNCTION: GC471 0x00658680
bool CNesysCommTask::AddResult(PlayResult* result)
{
    bool done = false;
    if (IsReady() == true) {
        int song = result->stage;
        int difficulty = result->difficulty;
        unsigned scoreId = result->base + result->chainBonus + result->clearBonus;
        unsigned coinsWon = result->reward + result->bonusCoins;
        StagePlayed theStage;
        theStage.song = song;
        theStage.difficulty = difficulty;
        played.push_back(theStage);
        SetSongSkin(song, result->skin);
        if (result->rank < BestRank(song, difficulty))
            SetBestRank(song, difficulty, result->rank);
        SetPlayCount(song, difficulty, PlayCount(song, difficulty) + 1);
        if (result->clear)
            SetClearCount(song, difficulty, ClearCount(song, difficulty) + 1);
        if (result->noMiss)
            SetNoMissCount(song, difficulty, NoMissCount(song, difficulty) + 1);
        if (result->fullChain)
            SetFullChainCount(song, difficulty, FullChainCount(song, difficulty) + 1);
        if (result->perfect)
            SetPerfectCount(song, difficulty, PerfectCount(song, difficulty) + 1);
        if (result->medal > BestMedal(song, difficulty))
            SetBestMedal(song, difficulty, result->medal);
        if (scoreId > BestScore(song, difficulty))
            SetBestScore(song, difficulty, scoreId);
        if (result->maxChain > BestChain(song, difficulty))
            SetBestChain(song, difficulty, result->maxChain);
        if (scoreId > SecondScore(song, difficulty))
            SetSecondScore(song, difficulty, scoreId);
        if (result->adlibs > BestAdlibs(song, difficulty))
            SetBestAdlibs(song, difficulty, result->adlibs);
        if (IsSongNew(song) == 1)
            SetSongNew(song, 0);
        if (IsNew(OWN_AVATAR, Options()->avatarId) == true) {
            SetNew(OWN_AVATAR, Options()->avatarId, 0);
            OwnedChanged(OWN_AVATAR, Options()->avatarId);
        }
        if (IsNew(OWN_SKIN, result->skin) == true) {
            SetNew(OWN_SKIN, result->skin, 0);
            OwnedChanged(OWN_SKIN, result->skin);
        }
        if (IsNew(OWN_GOODS, result->item) == true) {
            SetNew(OWN_GOODS, result->item, 0);
            OwnedChanged(OWN_GOODS, result->item);
        }
        if (IsNew(OWN_TITLE, Options()->titleId) == true) {
            SetNew(OWN_TITLE, Options()->titleId, 0);
            OwnedChanged(OWN_TITLE, Options()->titleId);
        }
        if (IsNew(OWN_SOUNDS, Options()->soundId) == true) {
            SetNew(OWN_SOUNDS, Options()->soundId, 0);
            OwnedChanged(OWN_SOUNDS, Options()->soundId);
        }
        if (IsNew(OWN_NAVIGATOR, Options()->navigatorId) == true) {
            SetNew(OWN_NAVIGATOR, Options()->navigatorId, 0);
            OwnedChanged(OWN_NAVIGATOR, Options()->navigatorId);
        }
        if (result->item != 0 && result->clear) {
            SetItemClears(ItemClears() + 1);
            if (result->item == 4)
                SetItemClears4(ItemClears4() + 1);
            else if (result->item == 5)
                SetItemClears5(ItemClears5() + 1);
            else if (result->item == 6)
                SetItemClears6(ItemClears6() + 1);
            else if (result->item == 7)
                SetItemClears7(ItemClears7() + 1);
            else if (result->item == 8)
                SetItemClears8(ItemClears8() + 1);
            else if (result->item == 9)
                SetItemClears9(ItemClears9() + 1);
            else if (result->item == 10)
                SetItemClears10(ItemClears10() + 1);
            else if (result->item == 12)
                SetItemClears12(ItemClears12() + 1);
            else if (result->item == 13)
                SetItemClears13(ItemClears13() + 1);
        }
        SetNoMissRun(result->noMissRun);
        int theRegion = Network()->Region();
        if (theRegion > 0 && theRegion < 10000) {
            unsigned __int64 bit = 1;
            bit <<= theRegion;
            SetRegions(Regions() | bit);
        }
        if (coinsWon > 0)
            ChangeCoins(coinsWon, false);
        SetSoundId(result->sound);
        AddRecent(song);
        RequestCardUpdate();
        done = true;
    }
    return done;
}

// FUNCTION: GC471 0x00658cc0
bool CNesysCommTask::ChooseGame(int kind)
{
    bool done = false;
    if (IsReady() == true && kind < 7) {
        if (kind == 5 || kind == 6)
            done = true;
        else {
            ListSongs();
            char textNow[128];
            ProcessGameKind* curMade = new ProcessGameKind(this, false);
            ProcessGameKind* request = curMade;
            if (request) {
                sprintf_s(textNow, 128, "%s,%s", gameKinds[kind], IsFirstVisit() && Rule()->alternate == 0 ? "free" : "normal");
                if (request->Send(this, textNow)) {
                    requests.push_back(request);
                    done = true;
                } else if (request) {
                    delete request;
                    request = NULL;
                }
            }
        }
    }
    return done;
}

// FUNCTION: GC471 0x00414da0
bool CNesysCommTask::IsReady()
{
    return ready;
}

// FUNCTION: GC471 0x00416b50
bool CNesysCommTask::SignedIn()
{
    return signedIn;
}

// FUNCTION: GC471 0x00416b70
bool CNesysCommTask::IsCardNew()
{
    return cardNew;
}

// FUNCTION: GC471 0x00416b90
bool CNesysCommTask::IsCardLocked()
{
    return cardLocked;
}

// FUNCTION: GC471 0x00416bb0
bool CNesysCommTask::HasCardData()
{
    return hasCardData;
}

// FUNCTION: GC471 0x0041a0e0
bool CNesysCommTask::IsFirstVisit()
{
    return firstVisit;
}

// FUNCTION: GC471 0x004070a0
const std::vector<SongChoice>* CNesysCommTask::Songs()
{
    return &songs;
}

// FUNCTION: GC471 0x0042a300
std::vector<int>* CNesysCommTask::LockedSongs()
{
    return &lockedSongs;
}

// FUNCTION: GC471 0x0042a4e0
int CNesysCommTask::LevelLimit()
{
    return levelLimit;
}

// FUNCTION: GC471 0x0042a500
void CNesysCommTask::SetLevelLimit(int level)
{
    levelLimit = level;
}

// FUNCTION: GC471 0x00421630
bool CNesysCommTask::HasRankings()
{
    return rankingsLoaded;
}

// FUNCTION: GC471 0x0042b170
unsigned CNesysCommTask::GamesStarted()
{
    return extra.plays;
}

// FUNCTION: GC471 0x0040a020
unsigned CNesysCommTask::Volume()
{
    return extra.volume;
}

// FUNCTION: GC471 0x0040a040
void CNesysCommTask::SetVolume(unsigned percent)
{
    extra.volume = percent;
}

// FUNCTION: GC471 0x0042a320
int CNesysCommTask::Vibration()
{
    return extra.vibration;
}

// FUNCTION: GC471 0x00442000
void CNesysCommTask::SetVibration(int strength)
{
    extra.vibration = strength;
}

// FUNCTION: GC471 0x00442020
int CNesysCommTask::VibrationChanges()
{
    return extra.vibrationChanges;
}

// FUNCTION: GC471 0x00442040
void CNesysCommTask::SetVibrationChanges(int count)
{
    extra.vibrationChanges = count;
}

// FUNCTION: GC471 0x00447660
SongPlace* CNesysCommTask::LastPlace()
{
    return &extra.place;
}

// FUNCTION: GC471 0x00447680
int CNesysCommTask::LastSorting()
{
    return extra.sorting;
}

// FUNCTION: GC471 0x00449510
Stamps CNesysCommTask::LastStamps()
{
    return extra.stamps;
}

// FUNCTION: GC471 0x00449550
void CNesysCommTask::SetStamps(Stamps newStamps)
{
    extra.stamps = newStamps;
}

// Written by the compiler for the virtual destructors.
// FUNCTION: GC471 0x00416a80 ??_ECNesysCommTask@@WCI@AEPAXI@Z
// FUNCTION: GC471 0x00414dc0 ??_GCNesysCommTask@@UAEPAXI@Z
