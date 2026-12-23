/**
 * @file
 * The order of the screens, `decomp/src/credit.cpp`, with fakes for everything around it. `test_credit.py` gives the
 * original the same fakes.
 *
 * `trace_credit <first> <count>` prints what every case did. A question is answered from its own text and the number
 * of the case, so both sides get the same answer. An action is printed.
 */
#include "../src/credit.h"
#include "../src/input.h"
#include <cstdarg>
#include <mbstring.h>
#include <string>
#include <type_traits>

static unsigned number;            ///< Number of the running case. It decides every answer.
static std::string out;            ///< Log of the running case.

/** The answer to a question: a number made from the text and the case. */
static unsigned Pick(const char* text)
{
    unsigned h = 2166136261u ^ number * 2654435761u;
    for (; *text; text++) {
        h = (h ^ (unsigned char)*text) * 16777619u;
    }
    h ^= h >> 15;
    h *= 0x85ebca6bu;
    return h ^ h >> 13;
}
/** Answers a question without logging it. The text is made as by `printf`. */
static unsigned Ask(const char* format, ...)
{
    char text[256];
    va_list list;
    va_start(list, format);
    vsnprintf(text, sizeof(text), format, list);
    va_end(list);
    return Pick(text);
}
/** Logs an action and answers it like a question. The text is made as by `printf`. */
static unsigned Do(const char* format, ...)
{
    char text[256];
    va_list list;
    va_start(list, format);
    vsnprintf(text, sizeof(text), format, list);
    va_end(list);
    out += text;
    out += '\n';
    return Pick(text);
}

// ---- one object of each kind. The game's own constructors are not needed.
/** Cleared memory for the only object of a type. The game's own constructors are not needed. */
template <class T> static T* One()
{
    alignas(16) static char memory[sizeof(T)];
    return (T*)memory;
}
unsigned long gameTime() { return 0; }
int gameFileExists(const char*) { return 0; }
void keepDisplayOn() {}
CGameData* Options() { return One<CGameData>(); }
CNesysCommTask* CurrentSession() { return One<CNesysCommTask>(); }
CSoundManager* GuideVoice() { return One<CSoundManager>(); }
CabinetLights* Voice() { return One<CabinetLights>(); }
CVibrationCtrl* Motors() { return One<CVibrationCtrl>(); }
Campaign* Offers() { return One<Campaign>(); }
EventInfo* Event() { return One<EventInfo>(); }
ScoreRule* Rule() { return One<ScoreRule>(); }
LinkSetup* LinkUp() { return One<LinkSetup>(); }
CTuneGameParamManager* Avatars() { return One<CTuneGameParamManager>(); }
CCommon2DTask* Common2D() { return One<CCommon2DTask>(); }
CInputManager* Inputs() { return One<CInputManager>(); }
NavigatorState* NavigatorOfGame() { return One<NavigatorState>(); }
/** Memory of eight players. No constructor runs. */
alignas(16) static char players[8][sizeof(CPlayerData)];
PlayerData* PlayerOf(int player) { return (PlayerData*)players[player]; }
/** Which player `this` is, inside a function of CPlayerData. */
#define PLAYER int(((char*)this - players[0]) / sizeof(CPlayerData))

// ---- questions
bool SwitchDown(int which) { return Ask("SwitchDown %d", which) % 2; }
int Region() { return Ask("Region") % 4; }
int CompareText(const char* a, const char* b) { return _mbscmp((const unsigned char*)a, (const unsigned char*)b); }
/** Stand-in for the game's TrophyRewards(). Yes or no, made up from the arguments, the same on both sides. */
bool TrophyRewards(std::vector<TrophyReward>* list, int seen, int count, CNesysCommTask* session)
{
    return Ask("TrophyRewards %d %d %d %d", list != NULL, seen, count, session == CurrentSession()) % 2;
}
bool Campaign::HasStamps() { return Ask("HasStamps") % 2; }
bool EventInfo::NewRewards(std::vector<EventReward>* list, int before, int after, CNesysCommTask* session)
{
    return Ask("NewRewards %d %d %d %d", list != NULL, before, after, session == CurrentSession()) % 2;
}
bool CNesysCommTask::SignedIn() { return Ask("SignedIn") % 4 != 0; }
int CNesysCommTask::Vibration() { return int(Ask("Vibration") % 4) - 1; }
unsigned CNesysCommTask::TrophiesSeen() { return Ask("TrophiesSeen") % 5; }
int CNesysCommTask::TrophyCount() { return Ask("TrophyCount") % 5; }
decltype(((CNesysCommTask*)0)->WaitingRewards()) CNesysCommTask::WaitingRewards() const
{
    return decltype(WaitingRewards())(Ask("WaitingRewards") % 3);
}
decltype(((CNesysCommTask*)0)->EventPoints()) CNesysCommTask::EventPoints()
{
    return Ask("EventPoints big") % 8 == 0 ? Ask("EventPoints") : Ask("EventPoints") % 100000;
}
const char* CNesysCommTask::Name() { return "PLAYER"; }
bool CNesysCommTask::CopyCard(char* to)
{
    strcpy(to, "0123456789ABCDEF");
    return true;
}
RankingRow* CNesysCommTask::OwnEventRank()
{
    static RankingRow row;
    row.place = Ask("place") % 1000;
    return Ask("OwnEventRank") % 2 ? &row : NULL;
}
int CNesysCommTask::RequestState(int which) { return Ask("RequestState %d", which) % 5 ? 4 : 3; }
bool CNesysCommTask::IsBusy() { return Ask("IsBusy") % 5 == 0; }
const std::vector<SongChoice>* CNesysCommTask::Songs()
{
    static std::vector<SongChoice> songs;
    songs.resize(Ask("Songs") % 4);
    for (size_t i = 0; i < songs.size(); i++) {
        songs[i].id = Ask("Songs %d", (int)i) % 900;
    }
    return &songs;
}
std::vector<int>* CNesysCommTask::LockedSongs()
{
    static std::vector<int> songs;
    songs.resize(Ask("LockedSongs") % 4);
    for (size_t i = 0; i < songs.size(); i++) {
        songs[i] = Ask("LockedSongs %d", (int)i) % 900;
    }
    return &songs;
}
unsigned CNesysCommTask::ClearCount(int song, int chart) { return Ask("ClearCount %d %d", song, chart) % 3; }
unsigned CNesysCommTask::NoMissCount(int song, int chart) { return Ask("NoMissCount %d %d", song, chart) % 3; }
unsigned CNesysCommTask::FullChainCount(int song, int chart) { return Ask("FullChainCount %d %d", song, chart) % 3; }
unsigned CNesysCommTask::PerfectCount(int song, int chart) { return Ask("PerfectCount %d %d", song, chart) % 3; }
int CNesysCommTask::BestRank(int song, int chart) { return int(Ask("BestRank %d %d", song, chart) % 4) - 1; }
int CNesysCommTask::BestMedal(int song, int chart) { return int(Ask("BestMedal %d %d", song, chart) % 5) - 1; }
int CNesysCommTask::RegionMet(int region) { return Ask("RegionMet %d", region) % 9; }
int LinkSetup::AllReached(int point) { return Ask("AllReached %d", point) % 2; }
LinkRoom* LinkSetup::Room()
{
    static LinkRoom room;
    room.members = Ask("members") % 5;
    room.own = Ask("own") % 4;
    return &room;
}
LinkRules* LinkSetup::Rules()
{
    static LinkRules rules;
    rules.stages = Ask("stages") % 65536;
    return &rules;
}
LinkMember* LinkSetup::Member(int index)
{
    static LinkMember member;
    static const char* const names[] = { "NO NAME", "", "PLAYER", "no name", "NO NAME2" };
    static const int regions[] = { -1, 0, 1, 2, 46, 47, 48, 9999, 10000 };
    member.avatarId = Ask("avatar %d", index);
    member.titleId = Ask("title %d", index);
    member.unknown24 = Ask("third %d", index);
    unsigned place = Ask("region %d", index) % 27;
    member.region = place < 9 ? regions[place] : 10000 + int(place) - 9;
    strcpy(member.name, names[Ask("name %d", index) % 5]);
    return &member;
}
bool CGameData::IsEvent() { return Ask("IsEvent") % 2; }
int CGameData::StagesLeft() { return int(Ask("StagesLeft") % 4) - 1; }
int CSeqTaskBase::ChildCount() { return Ask("ChildCount") % 2; }
int CSeqTaskBase::HasChild(unsigned id) { return Ask("HasChild %u", id) % 3 == 0; }
CSeqTaskBase* CSeqTaskBase::Child(unsigned id)
{
    alignas(16) static char child[1024];
    child[offsetof(CEventRewardTask, afterGame)] = 0;
    return Ask("Child %u", id) % 3 ? (CSeqTaskBase*)child : NULL;
}

// ---- actions
int CVibrationCtrl::Setup(int strength)
{
    static const int steps[] = { MOTORS_READY, MOTORS_FAILED, 0, 5 };
    return steps[Do("Motors %d", strength) % 4];
}
bool CSoundManager::LoadListedMusic(unsigned which, bool unknown) { return Do("LoadListedMusic %u %d", which, unknown) % 2; }
void CSoundManager::MusicRequested() { Do("MusicRequested"); }
bool CSoundManager::MusicLoading() { return Do("MusicLoading") % 2; }
void CSoundManager::DropMusic() { Do("DropMusic"); }
void CabinetLights::Idle(unsigned frames) { Do("Idle %u", frames); }
void NavigatorState::Begin() { Do("Navigator begin"); }
void NavigatorState::Reset() { Do("Navigator reset"); }
#ifdef OLD_LINK                    // before the points were known to be one 64-bit number
void LinkSetup::Enter(const char* name, int avatar, int title, int event, const char* card, int a, int b, int c, int place,
                      int low, int high)
{
    __int64 points = (__int64)high << 32 | (unsigned)low;
#else
void LinkSetup::Enter(const char* name, int avatar, int title, int event, const char* card, int a, int b, int c, int place,
                      __int64 points)
{
#endif
    Do("Link enter %s %d %d %d %s %d %d %d %d %lld", name, avatar, title, event, card ? card : "-", a, b, c, place, points);
}
int LinkSetup::OpenLocal() { return Do("Link local"); }
int LinkSetup::OpenOnline() { return Do("Link online"); }
void LinkSetup::Leave() { Do("Link leave"); }
int LinkSetup::Reach(int point) { return Do("Link reach %d", point); }
void CCommon2DTask::ShowVersusWait() { Do("ShowVersusWait"); }
void CCommon2DTask::HideVersusWait() { Do("HideVersusWait"); }
void CInputManager::GuardOn() { Do("GuardOn"); }
void CInputManager::GuardOff() { Do("GuardOff"); }
bool CNesysCommTask::ChooseGame(int kind) { return Do("ChooseGame %d", kind) % 2; }
void CNesysCommTask::SetRegionMet(int region, int count) { Do("SetRegionMet %d %d", region, count); }
void CPlayerData::FillFromSession() { Do("Player %d fill", PLAYER); }
void CPlayerData::SetName(const char* name) { Do("Player %d name '%s'", PLAYER, name); }
void CPlayerData::SetAvatarId(int id) { Do("Player %d avatar %d", PLAYER, id); }
void CPlayerData::SetTitleId(int id) { Do("Player %d title %d", PLAYER, id); }
void CPlayerData::SetThird(int value) { Do("Player %d third %d", PLAYER, value); }
void CGameData::AddStages(int count) { Do("AddStages %d", count); }
void CGameData::SetStageCount(int count) { Do("SetStageCount %d", count); }
bool CGameData::UseStages(int count) { return Do("UseStages %d", count) % 2; }
void CGameData::Reset() { Do("Reset"); }

TaskPlace::TaskPlace(int priority, unsigned id, const char* name) : priority(priority), id(id), name(name) {}
gw::GWTask* TaskPlace::Start(gw::GWTask* task)
{
    return Do("Start %d %u %s", priority, id, name) % 4 ? task : NULL;
}
void CSeqTaskBase::Join(CSeqTaskBase*) { Do("Join"); }
void CSeqTaskBase::Update() { Do("Update"); }
void CSeqTaskBase::Close() { Do("Close"); }

/** Defines a screen's constructor that only logs its name. The linker takes these where nothing else is there. */
#define SCREEN(name)                                                                                                  \
    extern "C" void* __fastcall New##name(void* self) { Do("new " #name); return self; }                              \
    __pragma(comment(linker, "/alternatename:??0" #name "@@QAE@XZ=@New" #name "@4"))
/** The sixteen screens. */
SCREEN(CStampTask) SCREEN(CEventRewardTask) SCREEN(CTrophyRewardTask) SCREEN(CCustomTask) SCREEN(CSelectGameTask)
SCREEN(CMatchingTask) SCREEN(CEventRegulationTask) SCREEN(CSelectMusicTask) SCREEN(CDifficultyTask) SCREEN(CGameMainTask)
SCREEN(CResultLocalTask) SCREEN(CResultEventSoloTask) SCREEN(CResultTask) SCREEN(CRewardTask) SCREEN(CUnlockRewardTask)
SCREEN(CGameOverTask)

// What a task inherits and this test never reaches.
extern "C" void* __fastcall NothingBase(void* self) { return self; }
#pragma comment(linker, "/alternatename:??0CSeqTaskBase@@QAE@XZ=@NothingBase@4")
#pragma comment(linker, "/alternatename:??1CSeqTaskBase@@UAE@XZ=@NothingBase@4")
const char* gw::GWObject::Unknown() { return ""; }
const char* CSeqTaskBase::ConfigPath() { return ""; }
int CSeqTaskBase::NoChildren() { return 1; }
void CSeqTaskBase::Init() {}
void CSeqTaskBase::Draw() {}
void CSeqTaskBase::Term() {}
void CSeqTaskBase::Kill() {}
void CSeqTaskBase::OnFrameLabel(Anim::Instance*, Anim::Frame*) {}

// Overloads and private names are easier for the linker than for the compiler.
/** Takes the place of CSoundManager::SeekMusic() and logs it. */
extern "C" void __fastcall SeekMusicFake(void*, void*, int a) { Do("SeekMusic %d", a); }
/** Takes the place of CSoundManager::StartMusic() and logs it. */
extern "C" void __fastcall StartMusicFake(void*, void*, int a, unsigned b) { Do("StartMusic %d %u", a, b & 0xFF); }
/** Takes the place of CSoundManager::Stop() and logs it. */
extern "C" void __fastcall StopFake(void*, void*, int a, int b) { Do("Stop %d %d", a, b); }
#pragma comment(linker, "/alternatename:?SeekMusic@CSoundManager@@QAEXH@Z=@SeekMusicFake@12")
#pragma comment(linker, "/alternatename:?StartMusic@CSoundManager@@QAEXI_N@Z=@StartMusicFake@16")
#pragma comment(linker, "/alternatename:?Stop@CSoundManager@@QAEXHI@Z=@StopFake@16")

/**
 * Runs CGameTask::Update() once for each case and prints its actions, the next step and what it wrote into the game's
 * data. Every second case chooses the kind of game, the step with the most to do.
 */
int main(int count, char** arguments)
{
    int first = count > 1 ? atoi(arguments[1]) : 0, last = first + (count > 2 ? atoi(arguments[2]) : 1000);
    alignas(16) static char memory[sizeof(CGameTask)];
    CGameTask* task = (CGameTask*)memory;
    static SongData songs[4];
    for (number = first; (int)number < last; number++) {
        out.clear();
        new (task) CGameTask;
        // Every second case is the one with the most to do.
        task->credit = number % 2 ? CREDIT_CHOOSE_GAME : int(number / 2 % 27);
        task->step = number % 2 ? STEP_WAIT : Ask("step") % 9 == 0 ? 2 : Ask("step") % 2 ? STEP_BEGIN : STEP_WAIT;
        CGameData* game = Options();
        game->controllers = Ask("controllers") % 7;
        game->avatarId = Ask("avatarId");
        game->titleId = Ask("titleId");
        game->stageId = game->difficulty = 77;
        game->players = game->localPlayer = 7;
        game->keysEarned = Ask("keysEarned") % 100;
        game->unknownD2C = 9;
        game->eventPointsBefore = Ask("eventPointsBefore") % 1000;
        game->clearsBefore = game->noMissesBefore = game->fullChainsBefore = game->perfectsBefore = 5;
        game->ranksBefore = game->medals1Before = game->medals2Before = 5;
        Offers()->soloKeys = Ask("soloKeys") % 50;
        Offers()->linkKeys = Ask("linkKeys") % 50;
        Offers()->eventKeys = Ask("eventKeys") % 50;
        Rule()->vibration = Ask("rule vibration") % 9;
        Rule()->stages = Ask("rule stages") % 9;
        Rule()->alternate = Ask("alternate") % 3 == 0;
        Event()->id = Ask("event");
        Avatars()->songs = songs;
        Avatars()->songCount = Ask("songCount") % 5;
        for (int i = 0; i < 4; i++) {
            songs[i].id = 100 + i;
            songs[i].kind = 4 + Ask("kind %d", i) % 5;
        }
        task->Update();
        printf("case %u\n%s", number, out.c_str());
        printf("= %d %d, %d %d %d %d, %d %d %d, %d %d %d %d %d %d %d\n", task->credit, task->step, game->stageId,
               game->difficulty, game->players, game->localPlayer, game->keysEarned, game->unknownD2C, game->eventPointsBefore,
               game->clearsBefore, game->noMissesBefore, game->fullChainsBefore, game->perfectsBefore, game->ranksBefore,
               game->medals1Before, game->medals2Before);
    }
    return 0;
}
