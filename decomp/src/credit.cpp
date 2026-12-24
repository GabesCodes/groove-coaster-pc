/**
 * @file
 * The state machine of one credit, see credit.h.
 */
#include <windows.h>
#include <stdio.h>
#include <vector>
#include "credit.h"
#include "input.h"

/** Numbers that no header names. */
enum {
    REQUEST_CHOOSE_GAME = 9,       ///< Id of the request that CNesysCommTask::ChooseGame() sends.
    GAME_NETWORK = 2               ///< Kind of game that nothing ever chooses. It would earn no unlock keys.
};

/** Name of a player without a card. In a linked game "1P", "2P" and so on is shown instead. */
// GLOBAL: GC471 0x006f6a10
static const char* const kNoName = "NO NAME";

// Starting a child compiles to one function for every class.
// EXTERN: GC471 0x0042a400 ??$Start@VCCustomTask@@@TaskPlace@@QAEPAVCCustomTask@@PAV1@@Z
template CCustomTask* TaskPlace::Start(CCustomTask* task);
// EXTERN: GC471 0x0042a400 ??$Start@VCDifficultyTask@@@TaskPlace@@QAEPAVCDifficultyTask@@PAV1@@Z
template CDifficultyTask* TaskPlace::Start(CDifficultyTask* task);
// EXTERN: GC471 0x0042a400 ??$Start@VCEventRegulationTask@@@TaskPlace@@QAEPAVCEventRegulationTask@@PAV1@@Z
template CEventRegulationTask* TaskPlace::Start(CEventRegulationTask* task);
// EXTERN: GC471 0x0042a400 ??$Start@VCEventRewardTask@@@TaskPlace@@QAEPAVCEventRewardTask@@PAV1@@Z
template CEventRewardTask* TaskPlace::Start(CEventRewardTask* task);
// EXTERN: GC471 0x0042a400 ??$Start@VCGameMainTask@@@TaskPlace@@QAEPAVCGameMainTask@@PAV1@@Z
template CGameMainTask* TaskPlace::Start(CGameMainTask* task);
// EXTERN: GC471 0x0042a400 ??$Start@VCGameOverTask@@@TaskPlace@@QAEPAVCGameOverTask@@PAV1@@Z
template CGameOverTask* TaskPlace::Start(CGameOverTask* task);
// EXTERN: GC471 0x0042a400 ??$Start@VCMatchingTask@@@TaskPlace@@QAEPAVCMatchingTask@@PAV1@@Z
template CMatchingTask* TaskPlace::Start(CMatchingTask* task);
// EXTERN: GC471 0x0042a400 ??$Start@VCResultEventSoloTask@@@TaskPlace@@QAEPAVCResultEventSoloTask@@PAV1@@Z
template CResultEventSoloTask* TaskPlace::Start(CResultEventSoloTask* task);
// EXTERN: GC471 0x0042a400 ??$Start@VCResultLocalTask@@@TaskPlace@@QAEPAVCResultLocalTask@@PAV1@@Z
template CResultLocalTask* TaskPlace::Start(CResultLocalTask* task);
// EXTERN: GC471 0x0042a400 ??$Start@VCResultTask@@@TaskPlace@@QAEPAVCResultTask@@PAV1@@Z
template CResultTask* TaskPlace::Start(CResultTask* task);
// EXTERN: GC471 0x0042a400 ??$Start@VCRewardTask@@@TaskPlace@@QAEPAVCRewardTask@@PAV1@@Z
template CRewardTask* TaskPlace::Start(CRewardTask* task);
// EXTERN: GC471 0x0042a400 ??$Start@VCSelectGameTask@@@TaskPlace@@QAEPAVCSelectGameTask@@PAV1@@Z
template CSelectGameTask* TaskPlace::Start(CSelectGameTask* task);
// EXTERN: GC471 0x0042a400 ??$Start@VCSelectMusicTask@@@TaskPlace@@QAEPAVCSelectMusicTask@@PAV1@@Z
template CSelectMusicTask* TaskPlace::Start(CSelectMusicTask* task);
// EXTERN: GC471 0x0042a400 ??$Start@VCStampTask@@@TaskPlace@@QAEPAVCStampTask@@PAV1@@Z
template CStampTask* TaskPlace::Start(CStampTask* task);
// EXTERN: GC471 0x0042a400 ??$Start@VCTrophyRewardTask@@@TaskPlace@@QAEPAVCTrophyRewardTask@@PAV1@@Z
template CTrophyRewardTask* TaskPlace::Start(CTrophyRewardTask* task);
// EXTERN: GC471 0x0042a400 ??$Start@VCUnlockRewardTask@@@TaskPlace@@QAEPAVCUnlockRewardTask@@PAV1@@Z
template CUnlockRewardTask* TaskPlace::Start(CUnlockRewardTask* task);

// FUNCTION: GC471 0x00650d60
int CGameTask::NoChildren()
{
    return CSeqTaskBase::NoChildren();
}

// FUNCTION: GC471 0x00650d80
void CGameTask::Close()
{
    credit = 0;
    step = STEP_BEGIN;
    CSeqTaskBase::Close();
}

// FUNCTION: GC471 0x00650db0
void CGameTask::Draw()
{
    CSeqTaskBase::Draw();
}

// FUNCTION: GC471 0x00650dd0
CGameTask::~CGameTask()
{
}

// FUNCTION: GC471 0x00650e00
void CGameTask::Init()
{
    CSeqTaskBase::Init();
    credit = CREDIT_START;
    step = STEP_BEGIN;
}

// FUNCTION: GC471 0x00650e30
CGameTask::CGameTask()
{
}

// FUNCTION: GC471 0x00650e70
void CGameTask::Term()
{
    Options()->Reset();
    CSeqTaskBase::Term();
}

/**
 * Counts the charts of a song, 0 to 4, for which a counter of the card is above 0.
 * @param field  Field of CGameData that is raised.
 * @param test   Function of CNesysCommTask that takes song and difficulty, such as `ClearCount`.
 * @param song   Song id.
 */
#define COUNT_CHARTS(field, test, song)                                                                               \
    if (session->test(song, 0) > 0) Options()->field++;                                                               \
    if (session->test(song, 1) > 0) Options()->field++;                                                               \
    if (session->test(song, 2) > 0) Options()->field++;                                                               \
    if (session->test(song, 3) > 0) Options()->field++
/**
 * Counts the charts of a song, 0 to 4, on which the player has reached a medal.
 * @param field  Field of CGameData that is raised.
 * @param medal  Lowest medal that counts.
 * @param song   Song id.
 */
#define COUNT_MEDALS(field, medal, song)                                                                              \
    if (session->BestMedal(song, 0) >= medal) Options()->field++;                                                     \
    if (session->BestMedal(song, 1) >= medal) Options()->field++;                                                     \
    if (session->BestMedal(song, 2) >= medal) Options()->field++;                                                     \
    if (session->BestMedal(song, 3) >= medal) Options()->field++

// FUNCTION: GC471 0x00650e90
void CGameTask::Update()
{
    switch (credit) {
    case CREDIT_START: {
        Session* session = CurrentSession();
        if (SwitchDown(SWITCH_MOTORS)) {
            int strength = Rule()->vibration;
            if (session->SignedIn() && session->Vibration() != -1) {
                strength = session->Vibration();
            }
            int motors = Motors()->Setup(strength);
            if (motors == MOTORS_READY || motors == MOTORS_FAILED) {
            } else {
                break;
            }
        }
        // The card's rewards come first. The machine's "alternate" setting skips them, and so does a guest.
        if (session->SignedIn() && Rule()->alternate == 0) {
            if (session->SignedIn() && Offers()->HasStamps()) {
                credit = CREDIT_MUSIC_STAMP;
            } else if (session->WaitingRewards().size() > 0) {
                credit = CREDIT_MUSIC_EVENT_REWARD;
            } else if (TrophyRewards(NULL, session->TrophiesSeen(), session->TrophyCount(), session)) {
                credit = CREDIT_MUSIC_TROPHY_REWARD;
            } else {
                credit = CREDIT_MUSIC_CUSTOM;
            }
        } else {
            credit = CREDIT_MUSIC_CUSTOM;
        }
        step = STEP_BEGIN;
        break;
    }
    case CREDIT_MUSIC_STAMP:
    case CREDIT_MUSIC_EVENT_REWARD:
    case CREDIT_MUSIC_TROPHY_REWARD:
    case CREDIT_MUSIC_CUSTOM:
    case CREDIT_MUSIC_SELECT_GAME:
        switch (step) {
        case STEP_BEGIN:
            if (!GuideVoice()->LoadListedMusic(0, false)) {
            } else {
                GuideVoice()->MusicRequested();
                step = STEP_WAIT;
            }
            break;
        case STEP_WAIT:
            if (!GuideVoice()->MusicLoading()) {
                GuideVoice()->SeekMusic(0);
                GuideVoice()->StartMusic(0, true);
                Voice()->Idle(180);
                credit++;
                step = STEP_BEGIN;
            }
            break;
        }
        break;
    case CREDIT_STAMP:
        switch (step) {
        case STEP_BEGIN: {
            CStampTask* task = TaskPlace(600, ID_STAMP, "CStampTask").Start(new CStampTask);
            if (task != NULL) {
                task->Join(this);
            }
            step = STEP_WAIT;
            break;
        }
        case STEP_WAIT:
            if (!HasChild(ID_STAMP)) {
                Session* session = CurrentSession();
                if (session->WaitingRewards().size() > 0) {
                    credit = CREDIT_EVENT_REWARD;
                } else if (TrophyRewards(NULL, session->TrophiesSeen(), session->TrophyCount(), session)) {
                    credit = CREDIT_TROPHY_REWARD;
                } else {
                    credit = CREDIT_CUSTOM;
                }
                step = STEP_BEGIN;
            }
            break;
        }
        break;
    case CREDIT_EVENT_REWARD:
        switch (step) {
        case STEP_BEGIN: {
            CEventRewardTask* task = TaskPlace(600, ID_EVENT_REWARD, "CEventRewardTask").Start(new CEventRewardTask);
            if (task != NULL) {
                task->Join(this);
            }
            step = STEP_WAIT;
            break;
        }
        case STEP_WAIT:
            if (!HasChild(ID_EVENT_REWARD)) {
                Session* session = CurrentSession();
                if (TrophyRewards(NULL, session->TrophiesSeen(), session->TrophyCount(), session)) {
                    credit = CREDIT_TROPHY_REWARD;
                } else {
                    credit = CREDIT_CUSTOM;
                }
                step = STEP_BEGIN;
            }
            break;
        }
        break;
    case CREDIT_TROPHY_REWARD:
        switch (step) {
        case STEP_BEGIN: {
            CTrophyRewardTask* task = TaskPlace(600, ID_TROPHY_REWARD, "CTrophyRewardTask").Start(new CTrophyRewardTask);
            if (task != NULL) {
                task->Join(this);
            }
            step = STEP_WAIT;
            break;
        }
        case STEP_WAIT:
            if (!HasChild(ID_TROPHY_REWARD)) {
                credit = CREDIT_CUSTOM;
                step = STEP_BEGIN;
            }
            break;
        }
        break;
    case CREDIT_CUSTOM:
        switch (step) {
        case STEP_BEGIN: {
            CCustomTask* task = TaskPlace(600, ID_CUSTOM, "CCustomTask").Start(new CCustomTask);
            if (task != NULL) {
                task->Join(this);
            }
            step = STEP_WAIT;
            break;
        }
        case STEP_WAIT:
            if (!HasChild(ID_CUSTOM)) {
                credit = CREDIT_SELECT_GAME;
                step = STEP_BEGIN;
            }
            break;
        }
        break;
    case CREDIT_SELECT_GAME:
        switch (step) {
        case STEP_BEGIN: {
            NavigatorOfGame()->Begin();
            CSelectGameTask* task = TaskPlace(600, ID_SELECT_GAME, "CSelectGameTask").Start(new CSelectGameTask);
            if (task != NULL) {
                task->Join(this);
            }
            step = STEP_WAIT;
            break;
        }
        case STEP_WAIT:
            if (!HasChild(ID_SELECT_GAME)) {
                if (Options()->controllers == GAME_LINKED) {
                    credit = CREDIT_MATCHING;
                    step = STEP_BEGIN;
                } else if (Options()->controllers == GAME_EVENT || Options()->controllers == GAME_EVENT_SOLO) {
                    credit = CREDIT_REGULATION;
                    step = STEP_BEGIN;
                } else {
                    credit = CREDIT_CHOOSE_GAME;
                    step = STEP_BEGIN;
                }
            }
            break;
        }
        break;
    case CREDIT_MATCHING:
        switch (step) {
        case STEP_BEGIN: {
            Session* session = CurrentSession();
            if (Options()->controllers == GAME_LINKED) {
                LinkUp()->Enter(session->Name(), Options()->avatarId, Options()->titleId, 0, NULL, 0, 0, 0, 0, 0);
                LinkUp()->OpenLocal();
            } else {
                char cardId[64];
                session->CopyCard(cardId);
                Options()->unknownD2C = 0;
                int place = 0;
                RankingRow* own = session->OwnEventRank();
                if (own != NULL) {
                    place = own->place;
                }
                __int64 eventPoints = session->EventPoints();
                LinkUp()->Enter(session->Name(), Options()->avatarId, Options()->titleId, Event()->id, cardId, 0,
                                Options()->unknownD2C, 0, place, eventPoints);
                LinkUp()->OpenOnline();
            }
            {
                CMatchingTask* task = TaskPlace(600, ID_MATCHING, "CMatchingTask").Start(new CMatchingTask);
                if (task != NULL) {
                    task->Join(this);
                }
            }
            step = STEP_WAIT;
            break;
        }
        case STEP_WAIT:
            if (!HasChild(ID_MATCHING)) {
                credit = CREDIT_CHOOSE_GAME;
                step = STEP_BEGIN;
            }
            break;
        }
        break;
    case CREDIT_REGULATION:
        switch (step) {
        case STEP_BEGIN: {
            CEventRegulationTask* task = TaskPlace(600, ID_EVENT_REGULATION, "CEventRegulationTask").Start(new CEventRegulationTask);
            if (task != NULL) {
                task->Join(this);
            }
            step = STEP_WAIT;
            break;
        }
        case STEP_WAIT:
            if (!HasChild(ID_EVENT_REGULATION)) {
                if (Options()->controllers == GAME_EVENT) {
                    credit = CREDIT_MATCHING;
                } else if (Options()->controllers == GAME_EVENT_SOLO) {
                    credit = CREDIT_CHOOSE_GAME;
                } else {
                    credit = CREDIT_MATCHING;
                }
                step = STEP_BEGIN;
            }
            break;
        }
        break;
    case CREDIT_CHOOSE_GAME:
        switch (step) {
        case STEP_BEGIN: {
            Session* session = CurrentSession();
            session->ChooseGame(Options()->controllers);
            step = STEP_WAIT;
            break;
        }
        case STEP_WAIT: {
            Session* session = CurrentSession();
            if (session->RequestState(REQUEST_CHOOSE_GAME) == 4 && !session->IsBusy()) {
                // What the player had reached before this game, for the messages of the result screen.
                Options()->clearsBefore = 0;
                Options()->noMissesBefore = 0;
                Options()->fullChainsBefore = 0;
                Options()->perfectsBefore = 0;
                Options()->ranksBefore = 0;
                Options()->medals1Before = 0;
                Options()->medals2Before = 0;
                {
                    std::vector<int> songs;
                    const std::vector<SongChoice> open = *session->Songs();
                    const std::vector<int> closedSongs = *session->LockedSongs();
                    for (unsigned i = 0; i < open.size(); i++) {
                        songs.push_back(open.at(i).id);
                    }
                    for (unsigned i = 0; i < closedSongs.size(); i++) {
                        songs.push_back(closedSongs.at(i));
                    }
                    for (unsigned i = 0; i < songs.size(); i++) {
                        int song = songs.at(i);
                        COUNT_CHARTS(clearsBefore, ClearCount, song);
                        COUNT_CHARTS(noMissesBefore, NoMissCount, song);
                        COUNT_CHARTS(fullChainsBefore, FullChainCount, song);
                        COUNT_CHARTS(perfectsBefore, PerfectCount, song);
                        if (session->BestRank(song, 0) == 0) Options()->ranksBefore++;
                        if (session->BestRank(song, 1) == 0) Options()->ranksBefore++;
                        if (session->BestRank(song, 2) == 0) Options()->ranksBefore++;
                        if (session->BestRank(song, 3) == 0) Options()->ranksBefore++;
                        COUNT_MEDALS(medals1Before, 1, song);
                        COUNT_MEDALS(medals2Before, 2, song);
                    }
                }
                Options()->eventPointsBefore = session->EventPoints();
                if (Options()->controllers == GAME_LINKED || Options()->controllers == GAME_EVENT) {
                    Options()->players = LinkUp()->Room()->members;
                    Options()->localPlayer = LinkUp()->Room()->own;
                    for (int i = 0; i < Options()->players; i++) {
                        char name[128];
                        sprintf(name, "%s", LinkUp()->Member(i)->name);
                        if (CompareText(name, kNoName) == 0) {
                            sprintf(name, "%dP", i + 1);
                        }
                        PlayerOf(i)->FillFromSession();
                        PlayerOf(i)->SetName(name);
                        PlayerOf(i)->SetAvatarId(LinkUp()->Member(i)->avatarId);
                        PlayerOf(i)->SetTitleId(LinkUp()->Member(i)->titleId);
                        PlayerOf(i)->SetThird(LinkUp()->Member(i)->unknown24);
                        if (Options()->controllers == GAME_EVENT && i != Options()->localPlayer) {
                            int region = LinkUp()->Member(i)->region;
                            if (region >= 1 && region <= 47) {
                                session->SetRegionMet(region - 1, session->RegionMet(region - 1) + 1);
                            } else {
                                region -= 10000;
                                if (region == 1) {
                                    session->SetRegionMet(47, session->RegionMet(47) + 1);
                                } else if (region == 9) {
                                    session->SetRegionMet(48, session->RegionMet(48) + 1);
                                } else if (region == 5) {
                                    session->SetRegionMet(49, session->RegionMet(49) + 1);
                                } else if (region == 3) {
                                    session->SetRegionMet(50, session->RegionMet(50) + 1);
                                } else if (region == 10) {
                                    session->SetRegionMet(51, session->RegionMet(51) + 1);
                                } else if (region == 11) {
                                    session->SetRegionMet(52, session->RegionMet(52) + 1);
                                } else if (region == 12) {
                                    session->SetRegionMet(53, session->RegionMet(53) + 1);
                                } else if (region == 13) {
                                    session->SetRegionMet(54, session->RegionMet(54) + 1);
                                } else if (region == 15) {
                                    session->SetRegionMet(55, session->RegionMet(55) + 1);
                                }
                            }
                        }
                    }
                    if (Options()->controllers == GAME_EVENT) {
                        Options()->AddStages(3);
                        Options()->SetStageCount(3);
                    } else {
                        Options()->AddStages(LinkUp()->Rules()->stages);
                        Options()->SetStageCount(LinkUp()->Rules()->stages);
                    }
                    credit = CREDIT_SELECT_MUSIC;
                    step = STEP_BEGIN;
                } else {
                    Options()->players = 1;
                    Options()->localPlayer = 0;
                    PlayerOf(Options()->localPlayer)->FillFromSession();
                    PlayerOf(Options()->localPlayer)->SetAvatarId(Options()->avatarId);
                    PlayerOf(Options()->localPlayer)->SetTitleId(Options()->titleId);
                    if (Options()->controllers == GAME_TUTORIAL) {
                        // The tutorial is a song of its own kind for each region. It uses no stage.
                        int song = -1;
                        for (int i = 0; i < Avatars()->songCount; i++) {
                            if ((Region() == 0 && Avatars()->songs[i].kind == 5) ||
                                (Region() == 1 && Avatars()->songs[i].kind == 6) ||
                                (Region() == 2 && Avatars()->songs[i].kind == 7)) {
                                song = Avatars()->songs[i].id;
                                break;
                            }
                        }
                        Options()->stageId = song;
                        Options()->difficulty = 0;
                        credit = CREDIT_SONG;
                        step = STEP_BEGIN;
                    } else if (Options()->controllers == GAME_EVENT_SOLO) {
                        Options()->AddStages(3);
                        Options()->SetStageCount(3);
                        credit = CREDIT_SELECT_MUSIC;
                        step = STEP_BEGIN;
#ifdef PC_EDITION
                    } else if (pc::freePlay()) {
                        pc::beginFreePlay();
                        credit = CREDIT_SELECT_MUSIC;
                        step = STEP_BEGIN;
#endif
                    } else {
                        Options()->AddStages(Rule()->stages);
                        Options()->SetStageCount(Rule()->stages);
                        credit = CREDIT_SELECT_MUSIC;
                        step = STEP_BEGIN;
                    }
                }
                switch (Options()->controllers) {
                case GAME_SOLO:
                    Options()->keysEarned += Offers()->soloKeys;
                    break;
                case GAME_LINKED:
                    Options()->keysEarned += Offers()->linkKeys;
                    break;
                case GAME_EVENT:
                case GAME_EVENT_SOLO:
                    Options()->keysEarned += Offers()->eventKeys;
                    break;
                case GAME_NETWORK:
                    break;
                }
                GuideVoice()->Stop(SOUND_MUSIC, 200);
                GuideVoice()->DropMusic();
            }
            break;
        }
        }
        break;
    case CREDIT_JOIN:
        switch (step) {
        case STEP_BEGIN:
            if (Options()->controllers == GAME_LINKED || Options()->controllers == GAME_EVENT) {
                LinkUp()->Reach(1);
                Common2D()->ShowVersusWait();
            }
            step = STEP_WAIT;
            break;
        case STEP_WAIT:
            if (Options()->controllers == GAME_LINKED || Options()->controllers == GAME_EVENT) {
                if (LinkUp()->AllReached(1) == 0) {
                    break;
                }
                Common2D()->HideVersusWait();
            }
            credit = CREDIT_SELECT_MUSIC;
            step = STEP_BEGIN;
            break;
        }
        break;
    case CREDIT_SELECT_MUSIC:
        switch (step) {
        case STEP_BEGIN: {
#ifdef PC_EDITION
            if (pc::nextCourseSong()) {    // no song list between the songs of a course
                credit = CREDIT_DIFFICULTY;
                break;
            }
#endif
            CSelectMusicTask* task = TaskPlace(600, ID_SELECT_MUSIC, "CSelectMusicTask").Start(new CSelectMusicTask);
            if (task != NULL) {
                task->Join(this);
            }
            step = STEP_WAIT;
            break;
        }
        case STEP_WAIT:
            if (!HasChild(ID_SELECT_MUSIC)) {
#ifdef PC_EDITION
                if (pc::freePlayStopped()) {
                    // The reward screen has the music of the result screen. It takes at least one song for granted.
                    pc::endFreePlay();
                    if (CurrentSession()->SignedIn() && PlayerOf(Options()->localPlayer)->ResultCount() > 0) {
                        credit = CREDIT_MUSIC_RESULT;
                    } else {
                        credit = CREDIT_GAME_OVER;
                    }
                    step = STEP_BEGIN;
                    break;
                }
                pc::nextCourseSong();      // the first song of a course, if one was chosen
#endif
                credit = CREDIT_DIFFICULTY;
                step = STEP_BEGIN;
            }
            break;
        }
        break;
    case CREDIT_DIFFICULTY:
        switch (step) {
        case STEP_BEGIN: {
            CDifficultyTask* task = TaskPlace(600, ID_DIFFICULTY, "CDifficultyTask").Start(new CDifficultyTask);
            if (task != NULL) {
                task->Join(this);
            }
            step = STEP_WAIT;
            break;
        }
        case STEP_WAIT:
            if (!HasChild(ID_DIFFICULTY)) {
                credit = CREDIT_SONG;
#ifdef PC_EDITION
                if (pc::courseStopped()) {
                    credit = CREDIT_JOIN;
                }
#endif
                step = STEP_BEGIN;
            }
            break;
        }
        break;
    case CREDIT_SONG:
        switch (step) {
        case STEP_BEGIN: {
            CGameMainTask* task = TaskPlace(600, ID_GAME_MAIN, "CGameMainTask").Start(new CGameMainTask);
            if (task != NULL) {
                task->Join(this);
            }
            step = STEP_WAIT;
            Inputs()->GuardOff();
            break;
        }
        case STEP_WAIT:
            CGameMainTask* playing = (CGameMainTask*)Child(ID_GAME_MAIN);
            if (playing != NULL) {
                if (playing->UnknownA8()) {    // nothing is left in here
                }
            }
            if (!HasChild(ID_GAME_MAIN)) {
                if (Options()->controllers == GAME_TUTORIAL) {
                    // Back to the choice of game. The tutorial is free.
                    Options()->stageId = -1;
                    Options()->difficulty = -1;
                    credit = CREDIT_MUSIC_SELECT_GAME;
                    step = STEP_BEGIN;
#ifdef PC_EDITION
                } else if (pc::songLeft()) {   // no result, and no stage is used
                    credit = CREDIT_JOIN;
                    step = STEP_BEGIN;
#endif
                } else {
                    credit = CREDIT_MUSIC_RESULT;
                    step = STEP_BEGIN;
                }
                Inputs()->GuardOn();
            }
            break;
        }
        break;
    case CREDIT_MUSIC_RESULT:
        switch (step) {
        case STEP_BEGIN:
            if (!GuideVoice()->LoadListedMusic(2, false)) {
            } else {
                GuideVoice()->MusicRequested();
                step = STEP_WAIT;
            }
            break;
        case STEP_WAIT:
            if (!GuideVoice()->MusicLoading()) {
                GuideVoice()->SeekMusic(0);
                GuideVoice()->StartMusic(0, true);
                Voice()->Idle(170);
                credit = CREDIT_RESULT;
#ifdef PC_EDITION
                if (Options()->StagesLeft() == 0) {
                    credit = CREDIT_REWARD;     // the end of Free Play, there is no new result
                }
#endif
                step = STEP_BEGIN;
            }
            break;
        }
        break;
    case CREDIT_RESULT:
        switch (step) {
        case STEP_BEGIN:
            if (Options()->controllers == GAME_LINKED || Options()->controllers == GAME_EVENT) {
                CResultLocalTask* task = TaskPlace(600, ID_RESULT, "CResultLocalTask").Start(new CResultLocalTask);
                if (task != NULL) {
                    task->Join(this);
                }
            } else if (Options()->controllers == GAME_EVENT_SOLO) {
                CResultEventSoloTask* task =
                    TaskPlace(600, ID_RESULT, "CResultEventSoloTask").Start(new CResultEventSoloTask);
                if (task != NULL) {
                    task->Join(this);
                }
            } else {
                CResultTask* task = TaskPlace(600, ID_RESULT, "CResultTask").Start(new CResultTask);
                if (task != NULL) {
                    task->Join(this);
                }
            }
            step = STEP_WAIT;
            break;
        case STEP_WAIT:
            if (!HasChild(ID_RESULT)) {
#ifdef PC_EDITION
                if (pc::freePlay()) {
                    pc::nextFreeSong();
                } else
#endif
                Options()->UseStages(1);
                if (Options()->StagesLeft() <= 0) {
                    Session* session = CurrentSession();
                    if (session->SignedIn() && Rule()->alternate == 0) {
                        if (Options()->IsEvent() &&
                            Event()->NewRewards(NULL, Options()->eventPointsBefore, session->EventPoints(), session)) {
                            credit = CREDIT_EVENT_REWARD_AFTER;
                            step = STEP_BEGIN;
                        } else {
                            credit = CREDIT_REWARD;
                            step = STEP_BEGIN;
                        }
                    } else {
                        GuideVoice()->Stop(SOUND_MUSIC, 200);
                        GuideVoice()->DropMusic();
                        credit = CREDIT_GAME_OVER;
                        step = STEP_BEGIN;
                    }
                } else {
                    GuideVoice()->Stop(SOUND_MUSIC, 200);
                    GuideVoice()->DropMusic();
                    credit = CREDIT_JOIN;
                    step = STEP_BEGIN;
                }
            }
            break;
        }
        break;
    case CREDIT_EVENT_REWARD_AFTER:
        switch (step) {
        case STEP_BEGIN: {
            {
                CEventRewardTask* task = TaskPlace(600, ID_EVENT_REWARD, "CEventRewardTask").Start(new CEventRewardTask);
                if (task != NULL) {
                    task->Join(this);
                }
            }
            CEventRewardTask* added = (CEventRewardTask*)Child(ID_EVENT_REWARD);
            if (added != NULL) {
                added->SetAfterGame();
            }
            step = STEP_WAIT;
            break;
        }
        case STEP_WAIT:
            if (!HasChild(ID_EVENT_REWARD)) {
                credit = CREDIT_REWARD;
                step = STEP_BEGIN;
            }
            break;
        }
        break;
    case CREDIT_REWARD:
        switch (step) {
        case STEP_BEGIN: {
            CRewardTask* task = TaskPlace(600, ID_REWARD, "CRewardTask").Start(new CRewardTask);
            if (task != NULL) {
                task->Join(this);
            }
            step = STEP_WAIT;
            break;
        }
        case STEP_WAIT:
            if (!HasChild(ID_REWARD)) {
                credit = CREDIT_UNLOCK_REWARD;
                step = STEP_BEGIN;
            }
            break;
        }
        break;
    case CREDIT_UNLOCK_REWARD:
        switch (step) {
        case STEP_BEGIN: {
            CUnlockRewardTask* task = TaskPlace(600, ID_UNLOCK_REWARD, "CUnlockRewardTask").Start(new CUnlockRewardTask);
            if (task != NULL) {
                task->Join(this);
            }
            step = STEP_WAIT;
            break;
        }
        case STEP_WAIT:
            if (!HasChild(ID_UNLOCK_REWARD)) {
                GuideVoice()->Stop(SOUND_MUSIC, 200);
                GuideVoice()->DropMusic();
                credit = CREDIT_GAME_OVER;
                step = STEP_BEGIN;
            }
            break;
        }
        break;
    case CREDIT_GAME_OVER:
        switch (step) {
        case STEP_BEGIN: {
            CGameOverTask* task = TaskPlace(600, ID_GAME_OVER, "CGameOverTask").Start(new CGameOverTask);
            if (task != NULL) {
                task->Join(this);
            }
            step = STEP_WAIT;
            break;
        }
        case STEP_WAIT:
            if (!HasChild(ID_GAME_OVER)) {
                Options()->UseStages(Options()->StagesLeft());
                LinkUp()->Leave();
                NavigatorOfGame()->Reset();
                credit = CREDIT_END;
                step = STEP_BEGIN;
            }
            break;
        }
        break;
    case CREDIT_END:
        switch (step) {
        case STEP_BEGIN:
            if (ChildCount() == 0) {
                step = STEP_WAIT;
            }
            break;
        case STEP_WAIT:
            Close();
            break;
        }
        break;
    }
    CSeqTaskBase::Update();
}

// FUNCTION: GC471 0x0042a2c0
void CEventRewardTask::SetAfterGame()
{
    afterGame = true;
}

// Written by the compiler for the virtual destructors.
// FUNCTION: GC471 0x0042a340 ??_GCGameTask@@UAEPAXI@Z
// FUNCTION: GC471 0x0042a420 ??_ECGameTask@@WEI@AEPAXI@Z
// FUNCTION: GC471 0x0042a430 ??_ECGameTask@@WCI@AEPAXI@Z
