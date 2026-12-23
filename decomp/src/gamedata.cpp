/**
 * @file
 * The choices and settings of the current game: CGameData, CPlayerData and what CGameData holds. See `game.h`.
 */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game.h"
#include "requests.h"
#include "config.h"

/** Forgets the songs that were drawn in this game. Described in `selectmusic.h`. */
// EXTERN: GC471 0x005b0280
void ClearDrawn();

/** Name of a player without a card. CGameTask::Update() shows `1P` and so on instead when cabinets are linked. */
// GLOBAL: GC471 0x006f6a10
static const char* const kNoName = "NO NAME";

// FUNCTION: GC471 0x004010f0
CGameData* GameData()
{
    // EXTERN: GC471 0x007d9844 ?$S1@?1??GameData@@YAPAVCGameData@@XZ@4IA
    static CGameData
        // EXTERN: GC471 0x007d9848 ?data@?1??GameData@@YAPAVCGameData@@XZ@4V2@A
        data;
    // EXTERN: GC471 0x006a9ee0 ??__Fdata@?1??GameData@@YAPAVCGameData@@XZ@YAXXZ
    return &data;
}

// FUNCTION: GC471 0x00401170
JudgeConfig* CGameData::System()
{
    return &system;
}

// FUNCTION: GC471 0x00401190
TestConfig* CGameData::Tests()
{
    return &test;
}

// FUNCTION: GC471 0x004011b0
DisplayConfig* CGameData::Screen()
{
    return &display;
}

// FUNCTION: GC471 0x00416b10
EventInfo* CGameData::Event()
{
    return &event;
}

// FUNCTION: GC471 0x0041a200
Campaign* CGameData::Offers()
{
    return &offers;
}

// FUNCTION: GC471 0x00422c70
ExpConfig* CGameData::Exp()
{
    return &exp;
}

// FUNCTION: GC471 0x00424ed0
NavigatorTargets* CGameData::Targets()
{
    return &targets;
}

// FUNCTION: GC471 0x004011d0
PlayOptions* Options()
{
    return GameData();
}

// FUNCTION: GC471 0x004011e0
JudgeConfig* Config()
{
    return Options()->System();
}

// FUNCTION: GC471 0x00401200
ExpConfig* Exp()
{
    return Options()->Exp();
}

// FUNCTION: GC471 0x00401220
TestConfig* Test()
{
    return Options()->Tests();
}

// FUNCTION: GC471 0x00401240
DisplayConfig* Display()
{
    return Options()->Screen();
}

// FUNCTION: GC471 0x00401260
ScoreRule* Rule()
{
    return Options()->Settings();
}

// FUNCTION: GC471 0x00416b30
EventInfo* Event()
{
    return Options()->Event();
}

// FUNCTION: GC471 0x0041a220
Campaign* Offers()
{
    return Options()->Offers();
}

// FUNCTION: GC471 0x00424ef0
NavigatorTargets* Targets()
{
    return Options()->Targets();
}

// FUNCTION: GC471 0x00424fd0
CPlayerData* CGameData::Player(int index)
{
    return &playerData[index];
}

// FUNCTION: GC471 0x00424ff0
PlayerData* PlayerOf(int player)
{
    return Options()->Player(player);
}

// FUNCTION: GC471 0x00401300
CTuneGameParamManager* Avatars()
{
    // EXTERN: GC471 0x007da580 ?$S2@?1??Avatars@@YAPAVCTuneGameParamManager@@XZ@4IA
    static CTuneGameParamManager
        // EXTERN: GC471 0x007da588 ?catalog@?1??Avatars@@YAPAVCTuneGameParamManager@@XZ@4V2@A
        catalog;
    // EXTERN: GC471 0x006a9f00 ??__Fcatalog@?1??Avatars@@YAPAVCTuneGameParamManager@@XZ@YAXXZ
    return &catalog;
}

// FUNCTION: GC471 0x004013c0
int CPlayerData::AvatarId()
{
    return avatarId;
}

// FUNCTION: GC471 0x00448650
const char* CPlayerData::Name()
{
    return name;
}

// FUNCTION: GC471 0x0044e940
int CPlayerData::TitleId()
{
    return titleId;
}

// FUNCTION: GC471 0x00635210
int JudgeConfig::VersionNumber()
{
    return version * 10000 + revision * 100 + subVersion;
}

// FUNCTION: GC471 0x00635250
void JudgeConfig::Load()
{
    CVarContainer* file = OpenConfig("data/system.cfg");
    windowMode = file->Find("WindowMode")->Integer();
    windowWidth = file->Table("WindowSize")->Integer(0);
    windowHeight = file->Table("WindowSize")->Integer(1);
    windowResize = file->Find("WindowResize")->Integer();
    showCursor = file->Find("MouseCorsorDisp")->Integer();
    checkDevice = file->Find("CheckDeviceLost")->Integer();
    intervalMode = file->Find("IntervalMode")->Integer();
    samples = file->Find("MultiSampleType")->Integer();
    debugMode = file->Find("DebugMode")->Integer();
    showVersion = file->Find("ShowVersion")->Integer();
    inputDelay = file->Find("JudgTimeOffset")->Integer();
    musicDelay = file->Find("GameTimeOffset")->Integer();
    greatFloor = file->Find("GreatMinTime")->Integer();
    musicDrift = file->Find("SkipMargin")->Integer();
    musicDriftDebug = file->Find("SkipMarginDebug")->Integer();
    musicSyncFrames = file->Find("SkipInterval")->Integer();
    hideSettled = file->Find("MissMarkOverride")->Integer();
    spreadPlayers = file->Find("ChangePlayerPosition")->Integer();
    smoothProps = file->Find("LineAntiarias")->Integer();
    leverChatter = file->Find("LeverChatteringTime")->Integer();
    missZoneBeats = file->Find("MarkMissTime")->Number();
    freeTapDelay = file->Find("FreeTapDisableTimeAfterMark")->Integer();
    freeTapAfterMiss = file->Find("FreeTapDisableAfterMissMark")->Integer();
    scratchSafe = file->Find("ScratchEnableTime")->Integer();
    beatSafe = file->Find("BeatEnableTime")->Integer();
    holdSafeFrames = file->Find("HoldSafeFrame")->Integer();
    slideHoldSafeFrames = file->Find("SlideHoldSafeFrame")->Integer();
    tickStart = file->Find("LongshotJudgetimeOffsetRate")->Number();
    vibrationStart = file->Find("VibStartOfs")->Integer();
    vibrationEnd = file->Find("VibEndOfs")->Integer();
    themeColor[0] = file->Table("ThemeColor")->Integer(0);
    themeColor[1] = file->Table("ThemeColor")->Integer(1);
    themeColor[2] = file->Table("ThemeColor")->Integer(2);
    themeLight[0] = file->Table("ThemeLEDColor")->Integer(0);
    themeLight[1] = file->Table("ThemeLEDColor")->Integer(1);
    themeLight[2] = file->Table("ThemeLEDColor")->Integer(2);
    fadeColor[0] = file->Table("BGColor")->Integer(0);
    fadeColor[1] = file->Table("BGColor")->Integer(1);
    fadeColor[2] = file->Table("BGColor")->Integer(2);
    earlyStart[0] = file->Table("MissTimingOverride")->Integer(0);
    earlyStart[1] = file->Table("MissTimingOverride")->Integer(1);
    earlyStart[2] = file->Table("MissTimingOverride")->Integer(2);
    earlyStart[3] = file->Table("MissTimingOverride")->Integer(3);
    early[0] = file->Table("UnmuteTimingOverride")->Integer(0);
    early[1] = file->Table("UnmuteTimingOverride")->Integer(1);
    early[2] = file->Table("UnmuteTimingOverride")->Integer(2);
    early[3] = file->Table("UnmuteTimingOverride")->Integer(3);
    late[0] = file->Table("LimitTimingOverride")->Integer(0);
    late[1] = file->Table("LimitTimingOverride")->Integer(1);
    late[2] = file->Table("LimitTimingOverride")->Integer(2);
    late[3] = file->Table("LimitTimingOverride")->Integer(3);
    lateEnd[0] = file->Table("MuteTimingOverride")->Integer(0);
    lateEnd[1] = file->Table("MuteTimingOverride")->Integer(1);
    lateEnd[2] = file->Table("MuteTimingOverride")->Integer(2);
    lateEnd[3] = file->Table("MuteTimingOverride")->Integer(3);
    slideExtra = file->Find("SlideOffsetTimingOverride")->Integer();
    version = file->Find("GameVersion")->Integer();
    revision = file->Find("GameRevision")->Integer();
    subVersion = file->Find("GameSubVersion")->Integer();
    baseVersion = file->Find("BaseGameVersion")->Integer();
    baseRevision = file->Find("BaseGameRevision")->Integer();
    baseSubVersion = file->Find("BaseGameSubVersion")->Integer();
    CloseConfig(file);

    // These three can be set on the command line.
    int* setting = NULL;
    for (int i = 0; i < __argc; i++) {
        if (__argv[i][0] == '-') {
            if (strcmp(__argv[i], "-window_mode") == 0)
                setting = &windowMode;
            else if (strcmp(__argv[i], "-debug_mode") == 0)
                setting = &debugMode;
            else if (strcmp(__argv[i], "-show_version") == 0)
                setting = &showVersion;
            else
                setting = NULL;
        } else if (setting) {
            *setting = atoi(__argv[i]);
            setting = NULL;
        }
    }
}

// FUNCTION: GC471 0x00635be0
unsigned CPlayerData::ResultCount()
{
    return results.size();
}

// FUNCTION: GC471 0x00635c00
void CPlayerData::SetThird(int value)
{
    unknown18 = value;
}

// FUNCTION: GC471 0x00635c20
void CPlayerData::SetTitleId(int id)
{
    titleId = id;
}

// FUNCTION: GC471 0x00635c40
void CPlayerData::SetAvatarId(int id)
{
    avatarId = id;
}

// FUNCTION: GC471 0x00635c60
void CPlayerData::SetName(const char* newName)
{
    if (newName)
        strcpy_s(name, 9, newName);
}

// FUNCTION: GC471 0x00635c90
void CPlayerData::ClearResults()
{
    results.clear();
}

// FUNCTION: GC471 0x00635cb0
bool CPlayerData::ReplaceLast(PlayResult result)
{
    bool done = false;
    if (ResultCount() > 0) {
        results[ResultCount() - 1] = result;
        done = true;
    }
    return done;
}

// FUNCTION: GC471 0x00635d00
bool CPlayerData::GetResult(unsigned index, PlayResult* out)
{
    bool found = false;
    if (index >= 0 && index < ResultCount()) {
        *out = results[index];
        found = true;
    } else {
        memset(out, 0, sizeof(*out));
        out->stage = 1;
        out->rank = 5;
    }
    return found;
}

// FUNCTION: GC471 0x00635d80
void CPlayerData::Clear()
{
    strcpy_s(name, 9, kNoName);
    avatarId = 0;
    titleId = 0;
    unknown18 = 0;
    ClearResults();
}

// FUNCTION: GC471 0x00635dd0
bool CPlayerData::GetLast(PlayResult* out)
{
    return GetResult(ResultCount() - 1, out);
}

// FUNCTION: GC471 0x00635e00
void CPlayerData::FillFromSession()
{
    CurrentSession()->Describe(this);
}

// FUNCTION: GC471 0x00635e20
CPlayerData::~CPlayerData()
{
}

// FUNCTION: GC471 0x00635e40
void CPlayerData::AddResult(const PlayResult& result)
{
    results.push_back(result);
}

// FUNCTION: GC471 0x00635e60
CPlayerData::CPlayerData()
{
    Clear();
}

// FUNCTION: GC471 0x00636240
bool CGameData::IsEvent()
{
    return (controllers == 3 || controllers == 4) ? true : false;
}

// FUNCTION: GC471 0x00636280
int CGameData::StageNumber()
{
    return stageCount - stagesLeft + 1;
}

// FUNCTION: GC471 0x006362a0
void CGameData::SetStageCount(int count)
{
    stageCount = count;
}

// FUNCTION: GC471 0x006362e0
bool CGameData::UseStages(int count)
{
    if (stagesLeft >= count) {
        stagesLeft -= count;
        return true;
    } else {
        return false;
    }
}

// FUNCTION: GC471 0x00636320
void CGameData::AddStages(int count)
{
    stagesLeft += count;
}

// FUNCTION: GC471 0x00636370
void CGameData::FreeSettings()
{
    if (settings) {
        delete settings;
        settings = NULL;
    }
}

// FUNCTION: GC471 0x006363d0
void CGameData::Reset()
{
    stagesLeft = 0;
    stageCount = 0;
    players = 0;
    for (int i = 0; i < 4; i++)
        playerData[i].Clear();
    localPlayer = 0;
    controllers = 0;
    avatarId = 0;
    titleId = 0;
    navigatorId = 0;
    stageId = -1;
    unknownCCC = -1;
    difficulty = -1;
    unknownCD4 = -1;
    itemMode = 0;
    skinId = 0;
    soundId = 0;
    unknownCE4 = 0;
    unknownCE8 = 0;
    for (int j = 0; j < 4; j++)
        unknownCEC[j] = -1;
    unknownCFC = -1;
    clearsBefore = 0;
    noMissesBefore = 0;
    fullChainsBefore = 0;
    perfectsBefore = 0;
    ranksBefore = 0;
    medals1Before = 0;
    medals2Before = 0;
    unknownD1C = 0;
    coinsBefore = 0;
    unknownD24 = 0;
    keysEarned = 0;
    unknownD2C = 0;
    eventPointsBefore = 0;
    ClearDrawn();
}

// FUNCTION: GC471 0x006365d0
ScoreRule* CGameData::Settings()
{
    if (settings)
        return settings->Settings();
    else
        return NULL;
}

// FUNCTION: GC471 0x00636600
void CGameData::CreateSettings()
{
    if (settings == NULL) {
        CBackupData* made = new CBackupData;
        settings = made;
    }
}

// FUNCTION: GC471 0x00636660
int CGameData::LoadSettings()
{
    if (settings)
        return settings->Step();
    else
        return -1;
}

// FUNCTION: GC471 0x00636690
CGameData::~CGameData()
{
    if (settings) {
        delete settings;
        settings = NULL;
    }
}

// FUNCTION: GC471 0x00636770
CGameData::CGameData()
{
    settings = NULL;
    online = false;
    linked = false;
    unknownCAE = false;
    Reset();
}

// FUNCTION: GC471 0x00636880
void CGameData::CheckNetwork(bool force)
{
    if (force)
        Options()->online = Network()->IsOnline() == true ? 1 : 0;
    else if (Options()->online)
        Options()->online = Network()->IsOnline() == true ? 1 : 0;
    Options()->linked = LinkedMachines()->Count() > 1 ? 1 : 0;
}

// FUNCTION: GC471 0x00636920
void NavigatorTargets::Clear()
{
    for (int i = 0; i < 4; i++) {
        id[i] = 255;
        begin[i] = 0;
    }
    logged = 0;
}

// FUNCTION: GC471 0x00636970
bool Campaign::HasStamps()
{
    return stamps;
}

// FUNCTION: GC471 0x00636990
bool Campaign::HasCollaboration()
{
    return collaboration;
}

// FUNCTION: GC471 0x006369b0
bool Campaign::HasEventBonus()
{
    return eventRate > 1.0f;
}

// FUNCTION: GC471 0x006369e0
bool Campaign::HasLinkBonus()
{
    return linkRate > 1.0f;
}

// FUNCTION: GC471 0x00636a10
bool Campaign::HasSoloBonus()
{
    return soloRate > 1.0f;
}

// FUNCTION: GC471 0x00636a40
bool EventInfo::IsActive()
{
    return active;
}

// FUNCTION: GC471 0x00636a50
void EventInfo::Clear()
{
    active = false;
    banner[0] = 0;
    background[0] = 0;
    id = 0;
    title[0] = 0;
    comment[0] = 0;
    ZeroMemory(begin, sizeof(begin));
    ZeroMemory(beginTime, sizeof(beginTime));
    ZeroMemory(end, sizeof(end));
    ZeroMemory(endTime, sizeof(endTime));
    ZeroMemory(dailyOpen, sizeof(dailyOpen));
    ZeroMemory(dailyClose, sizeof(dailyClose));
    unknown290[0] = 0;
    kind = 0;
    tries = 0;
    songCount = 0;
    memset(songs, 0, sizeof(songs));
    rewardCount = 0;
    memset(rewards, 0, sizeof(rewards));
}

// FUNCTION: GC471 0x00636b70
float EventInfo::Progress(int points)
{
    if (IsActive()) {
        int next = 0;
        for (; next < rewardCount; next++) {
            if (rewards[next].points > points)
                break;
        }
        if (next >= rewardCount)
            return -1.0f;
        float from = 0.0f;
        if (next > 0)
            from = (float)rewards[next - 1].points;
        return ((float)points - from) / ((float)rewards[next].points - from);
    }
    return -1.0f;
}

// FUNCTION: GC471 0x00636c30
bool EventInfo::HasSong(int song)
{
    if (IsActive()) {
        for (int i = 0; i < songCount; i++) {
            if (song == songs[i])
                return true;
        }
    }
    return false;
}

// FUNCTION: GC471 0x00636c90
bool EventInfo::IsOpen()
{
    if (IsActive()) {
        int openId = dailyOpen[0] * 60 * 60 + dailyOpen[1] * 60 + dailyOpen[2];
        int close = dailyClose[0] * 60 * 60 + dailyClose[1] * 60 + dailyClose[2];
        if (close < openId)
            close += 86400;
        if (openId == close)
            return true;
        SYSTEMTIME time;
        GetLocalTime(&time);
        int now = time.wHour * 60 * 60 + time.wMinute * 60 + time.wSecond;
        if (openId < now && now < close)
            return true;
        now += 86400;
        if (openId < now && now < close)
            return true;
    }
    return false;
}

// FUNCTION: GC471 0x00636ef0
void Campaign::Clear()
{
    soloRate = 1.0f;
    linkRate = 1.0f;
    eventRate = 1.0f;
    collaboration = 0;
    gameId = 0;
    version = 0;
    ZeroMemory(presentKind, sizeof(presentKind));
    ZeroMemory(presentId, sizeof(presentId));
    soloKeys = 1;
    linkKeys = 2;
    eventKeys = 2;
    for (int i = 0; i < 3; i++) {
        keyOption[i] = 0;
        std::vector<int>().swap(keySongs[i]);
    }
    stamps = true;
    defaultStamps = false;
    ZeroMemory(stampKind, sizeof(stampKind));
    ZeroMemory(stampId, sizeof(stampId));
    ZeroMemory(stampCount, sizeof(stampCount));
    // The usual stamp card.
    stampKind[0] = 2;
    stampId[0] = 0;
    stampCount[0] = 100;
    stampKind[1] = 1;
    stampId[1] = 1;
    stampCount[1] = 2;
    stampKind[2] = 2;
    stampId[2] = 0;
    stampCount[2] = 100;
    stampKind[3] = 1;
    stampId[3] = 20;
    stampCount[3] = 2;
    stampKind[4] = 1;
    stampId[4] = 21;
    stampCount[4] = 1;
    stampKind[5] = 2;
    stampId[5] = 0;
    stampCount[5] = 100;
    stampKind[6] = 1;
    stampId[6] = 11;
    stampCount[6] = 2;
    stampKind[7] = 1;
    stampId[7] = 9;
    stampCount[7] = 2;
    stampKind[8] = 2;
    stampId[8] = 0;
    stampCount[8] = 100;
    stampKind[9] = 1;
    stampId[9] = 18;
    stampCount[9] = 1;
}

// FUNCTION: GC471 0x00637220
bool EventInfo::NewRewards(std::vector<EventReward>* out, int before, int after, Session* session)
{
    bool any = false;
    if (session == NULL)
        return false;
    if (out)
        out->clear();
    for (int i = 0; i < rewardCount; i++) {
        if (rewards[i].points <= after) {
            bool due = false;
            if (before < rewards[i].points)
                due = true;
            else {
                // Reached before, but missing.
                if (rewards[i].title != 0 && !session->HasTitle(rewards[i].title))
                    due = true;
                if (rewards[i].avatar != 0 && !session->HasAvatar(rewards[i].avatar))
                    due = true;
                if (rewards[i].navigator != 0 && !session->HasNavigator(rewards[i].navigator))
                    due = true;
                if (rewards[i].song != 0) {
                    bool has = false;
                    for (int j = 0; j < (int)session->Songs()->size(); j++) {
                        if (session->Songs()->at(j).id == rewards[i].song) {
                            has = true;
                            break;
                        }
                    }
                    if (!has)
                        due = true;
                }
            }
            if (due) {
                any = true;
                if (out)
                    out->push_back(rewards[i]);
            }
        }
    }
    return any;
}

// FUNCTION: GC471 0x00638880
void CBackupData::Clear()
{
    state = 0;
    memset(&settings, 0, sizeof(settings));
}

/**
 * Closes the driver of the battery memory. Our program has none, so there it does nothing (`port/flow/cabinet.cpp`).
 */
// EXTERN: GC471 0x00576c80
void CloseBattery();

// FUNCTION: GC471 0x00638990
void CBackupData::Close()
{
    CloseBattery();
}

// FUNCTION: GC471 0x006389a0
CBackupData::~CBackupData()
{
    Close();
}

// FUNCTION: GC471 0x006388b0
CBackupData::CBackupData()
{
    Clear();
}

// FUNCTION: GC471 0x00669000
bool TrophyRewards(std::vector<TrophyReward>* out, int before, int now, Session* session)
{
    int trophyNo;
    int trophies;
    bool theAny = false;
    char group[64];
    TrophyReward reward;
    bool dueNo;
    ConfigGroups* theFile;
    if (session == NULL)
        return false;
    if (out)
        out->clear();
    theFile = static_cast<ConfigGroups*>(Configs()->Load("data/trophy_reword.cfg"));
    if (theFile == NULL)
        return false;
    trophyNo = 0;
    while (true) {
        sprintf_s(group, 64, "trophy_reward_%d", trophyNo);
        if (!theFile->Has(group, false))
            break;
        trophies = theFile->FindIn(group, "trophy_num")->Integer();
        if (trophies <= now) {
            dueNo = false;
            reward.trophies = trophies;
            reward.next = 0;
            reward.kind = theFile->FindIn(group, "reward_type")->Integer();
            reward.id = theFile->FindIn(group, "reward_id")->Integer();
            reward.count = theFile->FindIn(group, "reward_num")->Integer();
            if (before < trophies) {
                dueNo = true;
                theAny = true;
                sprintf_s(group, 64, "trophy_reward_%d", trophyNo + 1);
                if (theFile->Has(group, false))
                    reward.next = theFile->FindIn(group, "trophy_num")->Integer();
            } else if (reward.kind == 0) {         // reached before, but missing
                if (!session->HasAvatar(reward.id)) {
                    dueNo = true;
                    theAny = true;
                }
            } else if (reward.kind == 1) {
                if (!session->HasTitle(reward.id)) {
                    dueNo = true;
                    theAny = true;
                }
            }
            if (dueNo && out)
                out->push_back(reward);
        }
        trophyNo++;
    }
    return theAny;
}

// FUNCTION: GC471 0x00668470
void DisplayConfig::Load()
{
    CVarContainer* file = OpenConfig("data/score.cfg");
    value[0] = file->Find("BattleWeight_GREAT")->Number();
    value[1] = file->Find("BattleWeight_COOL")->Number();
    value[2] = file->Find("BattleWeight_GOOD")->Number();
    value[3] = file->Find("BattleWeight_MISS")->Number();
    value[4] = file->Find("BattleAdjust_1_4")->Number();
    value[5] = file->Find("BattleAdjust_2_4")->Number();
    value[6] = file->Find("BattleAdjust_3_4")->Number();
    value[7] = file->Find("BattleAdjust_4_4")->Number();
    value[8] = file->Find("BattleAdjust_1_3")->Number();
    value[9] = file->Find("BattleAdjust_2_3")->Number();
    value[10] = file->Find("BattleAdjust_3_3")->Number();
    value[11] = file->Find("BattleAdjust_1_2")->Number();
    value[12] = file->Find("BattleAdjust_2_2")->Number();
    value[13] = file->Find("BattleBoostLimit1")->Number();
    value[14] = file->Find("BattleBoostLimit2")->Number();
    value[15] = file->Find("BattleBoostLimit3")->Number();
    value[16] = file->Find("BattleBoostAdjust__1")->Number();
    value[17] = file->Find("BattleBoostAdjust1_2")->Number();
    value[18] = file->Find("BattleBoostAdjust2_3")->Number();
    value[19] = file->Find("BattleBoostAdjust3__")->Number();
    *(float*)unknown50 = file->Find("BattleDiffLimit")->Number();
    playerColor[0][0] = file->Find("BattleAvatar1R")->Number();
    playerColor[0][1] = file->Find("BattleAvatar1G")->Number();
    playerColor[0][2] = file->Find("BattleAvatar1B")->Number();
    playerColor[1][0] = file->Find("BattleAvatar2R")->Number();
    playerColor[1][1] = file->Find("BattleAvatar2G")->Number();
    playerColor[1][2] = file->Find("BattleAvatar2B")->Number();
    playerColor[2][0] = file->Find("BattleAvatar3R")->Number();
    playerColor[2][1] = file->Find("BattleAvatar3G")->Number();
    playerColor[2][2] = file->Find("BattleAvatar3B")->Number();
    playerColor[3][0] = file->Find("BattleAvatar4R")->Number();
    playerColor[3][1] = file->Find("BattleAvatar4G")->Number();
    playerColor[3][2] = file->Find("BattleAvatar4B")->Number();
    hitColor[0][0] = file->Find("BattleAvatarMiss1R")->Number();
    hitColor[0][1] = file->Find("BattleAvatarMiss1G")->Number();
    hitColor[0][2] = file->Find("BattleAvatarMiss1B")->Number();
    hitColor[1][0] = file->Find("BattleAvatarMiss2R")->Number();
    hitColor[1][1] = file->Find("BattleAvatarMiss2G")->Number();
    hitColor[1][2] = file->Find("BattleAvatarMiss2B")->Number();
    hitColor[2][0] = file->Find("BattleAvatarMiss3R")->Number();
    hitColor[2][1] = file->Find("BattleAvatarMiss3G")->Number();
    hitColor[2][2] = file->Find("BattleAvatarMiss3B")->Number();
    hitColor[3][0] = file->Find("BattleAvatarMiss4R")->Number();
    hitColor[3][1] = file->Find("BattleAvatarMiss4G")->Number();
    hitColor[3][2] = file->Find("BattleAvatarMiss4B")->Number();
    otherAlpha = file->Find("BattleAvatarAlpha")->Number();
    otherSize = file->Find("BattleAvatarScale")->Number();
    grayHits = file->Find("BattleAvatarWhite")->Integer();
    hitEffect = file->Find("BattleBatsuDisp")->Integer();
    hitFrames = file->Find("BattleSpinFrames")->Integer();
    hitTurns = file->Find("BattleSpinTimes")->Integer();
    nameSize = file->Find("BattleNameScale")->Number();
    signSize = file->Find("BattleUpDownScale")->Number();
    otherTargetSize = file->Find("BattleBackLightScale")->Number();
    otherFeedbackSize = file->Find("BattleRankLightScale")->Number();
    CloseConfig(file);
}

// FUNCTION: GC471 0x00668ae0
void TestConfig::Load()
{
    CVarContainer* file = OpenConfig("data/debug.cfg");
    showMemory = file->Find("DebugMemory")->Integer();
    unknown04 = file->Find("DebugLogFile")->Integer();
    unknown08 = file->Find("DebugProfiler")->Integer();
    unknown0C = file->Find("DebugDrawScore")->Integer();
    showJudge = file->Find("DebugDrawMarkTime")->Integer();
    *(int*)&unknown14[0] = file->Find("DebugDrawLed")->Integer();
    *(int*)&unknown14[4] = file->Find("DebugJudg")->Integer();
    hideHud = file->Find("NotRenderHud")->Integer();
    hideBurst = file->Find("NotRenderFeverEffect")->Integer();
    noMissZone = file->Find("DeleteMarkMissTime")->Integer();
    missOnWrongFlick = file->Find("SetMissFlickDiffDirection")->Integer();
    agingMode = file->Find("AgingMode")->Integer();
    cheatCoins = file->Find("GMCheat")->Integer();
    showAdlibs = file->Find("AdlibVisible")->Integer();
    unknown78[0] = file->Find("DebugVar")->Integer();
    unknown78[1] = file->Find("AnalogStickInputThreshold")->Integer();
    strcpy(&unknown14[8], file->Find("DebugCardID")->Text());
    CloseConfig(file);
}

// FUNCTION: GC471 0x006698e0
void ExpConfig::Load()
{
    CVarContainer* file = OpenConfig("data/expconfig.cfg");
    logStages = file->Find("OutputStageInputData")->Integer() != 0 ? true : false;
    noNetwork = file->Find("ForceDisabledNesys")->Integer() != 0 ? true : false;
    noCardSave = file->Find("DoNotSaveCardData")->Integer() != 0 ? true : false;
    noCardTable = file->Find("DoNotSaveCardTable")->Integer() != 0 ? true : false;
    noDetailPlayer = file->Find("DoNotSaveCardDetailTable_Player")->Integer() != 0 ? true : false;
    noDetailRequirements = file->Find("DoNotSaveCardDetailTable_Requirements")->Integer() != 0 ? true : false;
    noDetailEvent = file->Find("DoNotSaveCardDetailTable_Event")->Integer() != 0 ? true : false;
    noDetailMusic = file->Find("DoNotSaveCardDetailTable_Music")->Integer() != 0 ? true : false;
    noDetailCharts = file->Find("DoNotSaveCardDetailTable_MusicDifficulty")->Integer() != 0 ? true : false;
    noCardExtra = file->Find("DoNotSaveCardBDataTable")->Integer() != 0 ? true : false;
    noAvatars = file->Find("DoNotSaveAvatarTable")->Integer() != 0 ? true : false;
    noItems = file->Find("DoNotSaveItemTable")->Integer() != 0 ? true : false;
    noSkins = file->Find("DoNotSaveSkinTable")->Integer() != 0 ? true : false;
    noTitles = file->Find("DoNotSaveTitleTable")->Integer() != 0 ? true : false;
    noSounds = file->Find("DoNotSaveSoundEffectTable")->Integer() != 0 ? true : false;
    noNavigators = file->Find("DoNotSaveNavigatorTable")->Integer() != 0 ? true : false;
    noEventRewards = file->Find("DoNotSaveEventRewardTable")->Integer() != 0 ? true : false;
    noCoins = file->Find("DoNotSaveGrooveCoinTable")->Integer() != 0 ? true : false;
    noRegions = file->Find("DoNotSaveCondTable")->Integer() != 0 ? true : false;
    noUnlockKeys = file->Find("DoNotSaveUnlockKeyNumTable")->Integer() != 0 ? true : false;
    noTelop = file->Find("DoNotDisplayTelop")->Integer() != 0 ? true : false;
    noSignature = file->Find("DoNotDisplaySignature")->Integer() != 0 ? true : false;
    noNews = file->Find("DoNotDisplayNews")->Integer() != 0 ? true : false;
    noTitle = file->Find("DoNotDisplayTitle")->Integer() != 0 ? true : false;
    noHitChart = file->Find("DoNotDisplayHitChart")->Integer() != 0 ? true : false;
    noDemo = file->Find("DoNotDisplayDemo")->Integer() != 0 ? true : false;
    noRanking = file->Find("DoNotDisplayRanking")->Integer() != 0 ? true : false;
    // Something has to be left of the attract mode.
    if ((noSignature && noNews && noTitle && noHitChart && noDemo && noRanking) == true)
        noTitle = false;
    noFolderJacket = file->Find("DoNotDisplayFolderJacket")->Integer() != 0 ? true : false;
    noRecommendFolder = file->Find("DoNotDisplayRecommendFolder")->Integer() != 0 ? true : false;
    noRecommendIcon = file->Find("DoNotDisplayRecommendIcon")->Integer() != 0 ? true : false;
    noSpecialGame = file->Find("DoNotSelectSpecialGame")->Integer() != 0 ? true : false;
    noTutorial = file->Find("DoNotSelectTutorial")->Integer() != 0 ? true : false;
    forceCustomize = file->Find("ForceEnabledCustomize")->Integer() != 0 ? true : false;
    forceDifficulty = file->Find("ForceEnabledDifficulty")->Integer() != 0 ? true : false;
    skipRewards = file->Find("ForceSkipReward")->Integer() != 0 ? true : false;
    demoSongCount = file->Find("DemoPlayStageListNum")->Integer();
    if (demoSongCount > 0) {
        demoSongs.resize(demoSongCount);
        for (int i = 0; i < demoSongCount; i++)
            demoSongs.at(i) = file->Table("DemoPlayStageList")->Integer(i);
    }
    if (demoSongCount <= 0) {
        demoSongCount = 1;
        demoSongs.resize(demoSongCount);
        demoSongs.at(0) = 1;
    }
    difficultyThreshold = file->Find("DifficultyNumValidThreshold")->Integer();
    avatarCount = file->Find("AvatarListNum")->Integer();
    if (avatarCount > 0) {
        avatarList.resize(avatarCount);
        for (int i = 0; i < avatarCount; i++)
            avatarList.at(i) = file->Table("AvatarList")->Integer(i);
    } else if (avatarCount == 0) {
        avatarCount = 1;
        avatarList.resize(avatarCount);
        avatarList.at(0) = 0;
    }
    titleCount = file->Find("TitleListNum")->Integer();
    if (titleCount > 0) {
        titleList.resize(titleCount);
        for (int i = 0; i < titleCount; i++)
            titleList.at(i) = file->Table("TitleList")->Integer(i);
    } else if (titleCount == 0) {
        titleCount = 1;
        titleList.resize(titleCount);
        titleList.at(0) = 0;
    }
    navigatorCount = file->Find("NavigatorListNum")->Integer();
    if (navigatorCount > 0) {
        navigatorList.resize(navigatorCount);
        for (int i = 0; i < navigatorCount; i++)
            navigatorList.at(i) = file->Table("NavigatorList")->Integer(i);
    } else if (navigatorCount == 0) {
        navigatorCount = 1;
        navigatorList.resize(navigatorCount);
        navigatorList.at(0) = 0;
    }
    itemCount = file->Find("ItemListNum")->Integer();
    if (itemCount > 0) {
        itemList.resize(itemCount);
        for (int i = 0; i < itemCount; i++)
            itemList.at(i) = file->Table("ItemList")->Integer(i);
    } else if (itemCount == 0) {
        itemCount = 1;
        itemList.resize(itemCount);
        itemList.at(0) = 0;
    }
    skinCount = file->Find("SkinListNum")->Integer();
    if (skinCount > 0) {
        skinList.resize(skinCount);
        for (int i = 0; i < skinCount; i++)
            skinList.at(i) = file->Table("SkinList")->Integer(i);
    } else if (skinCount == 0) {
        skinCount = 1;
        skinList.resize(skinCount);
        skinList.at(0) = 0;
    }
    soundCount = file->Find("SeListNum")->Integer();
    if (soundCount > 0) {
        soundList.resize(soundCount);
        for (int i = 0; i < soundCount; i++)
            soundList.at(i) = file->Table("SeList")->Integer(i);
    } else if (soundCount == 0) {
        soundCount = 1;
        soundList.resize(soundCount);
        soundList.at(0) = 0;
    }
    forceExtraNew = file->Find("ForceExtraNewControl")->Integer();
    extraCount = file->Find("ForceExtraListNum")->Integer();
    if (extraCount > 0) {
        extraList.resize(extraCount);
        for (int i = 0; i < extraCount; i++)
            extraList.at(i) = file->Table("ForceExtraList")->Integer(i);
    }
    newCount = file->Find("ForceNewListNum")->Integer();
    if (newCount > 0) {
        newList.resize(newCount);
        for (int i = 0; i < newCount; i++)
            newList.at(i) = file->Table("ForceNewList")->Integer(i);
    }
    contestCount1 = file->Find("TenkaichiStageListNum1")->Integer();
    if (contestCount1 > 0) {
        contestSongs1.resize(contestCount1);
        for (int i = 0; i < contestCount1; i++)
            contestSongs1.at(i) = file->Table("TenkaichiStageList1")->Integer(i);
    } else if (contestCount1 < 0)
        contestCount1 = 0;
    contestCount2 = file->Find("TenkaichiStageListNum2")->Integer();
    if (contestCount2 > 0) {
        contestSongs2.resize(contestCount2);
        for (int i = 0; i < contestCount2; i++)
            contestSongs2.at(i) = file->Table("TenkaichiStageList2")->Integer(i);
    } else if (contestCount2 < 0)
        contestCount2 = 0;
    contestCount3 = file->Find("TenkaichiStageListNum3")->Integer();
    if (contestCount3 > 0) {
        contestSongs3.resize(contestCount3);
        for (int i = 0; i < contestCount3; i++)
            contestSongs3.at(i) = file->Table("TenkaichiStageList3")->Integer(i);
    } else if (contestCount3 < 0)
        contestCount3 = 0;
    bonusCount = file->Find("NewEntryBonusNum_stg")->Integer();
    if (bonusCount > 0) {
        bonusSongs.resize(bonusCount);
        for (int i = 0; i < bonusCount; i++)
            bonusSongs.at(i) = file->Table("NewEntryBonusList_stg")->Integer(i);
    }
    bonusCoins = file->Find("NewEntryBonusGC")->Integer();
    CloseConfig(file);
}

// FUNCTION: GC471 0x00407ff0
ExpConfig::ExpConfig()
{
}

// FUNCTION: GC471 0x004081f0
ExpConfig::~ExpConfig()
{
}

// FUNCTION: GC471 0x00408110
EventInfo::EventInfo()
{
    Clear();
}

// FUNCTION: GC471 0x00408130
Campaign::Campaign()
{
    Clear();
}

// FUNCTION: GC471 0x004082b0
Campaign::~Campaign()
{
}

// FUNCTION: GC471 0x004081a0
NavigatorTargets::NavigatorTargets()
{
    Clear();
}

// FUNCTION: GC471 0x004380c0
bool NavigatorTargets::Logged()
{
    return logged;
}

// FUNCTION: GC471 0x00404750
CVarManager* Configs()
{
    // EXTERN: GC471 0x007da6c0 ?$S3@?1??Configs@@YAPAVCVarManager@@XZ@4IA
    static CVarManager
        // EXTERN: GC471 0x007da698 ?files@?1??Configs@@YAPAVCVarManager@@XZ@4V2@A
        files;
    // EXTERN: GC471 0x006a9f50 ??__Ffiles@?1??Configs@@YAPAVCVarManager@@XZ@YAXXZ
    return &files;
}

// Written by the compiler for the virtual destructors.
// FUNCTION: GC471 0x00407070 ??_GCBackupData@@UAEPAXI@Z
// FUNCTION: GC471 0x004081c0 ??_GCGameData@@UAEPAXI@Z
// FUNCTION: GC471 0x00408320 ??_GCPlayerData@@UAEPAXI@Z
