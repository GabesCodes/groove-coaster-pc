/**
 * @file
 * The boundaries of the original program: linked cabinets, network and the screens that need them. The program plays
 * alone and offline, so these only give the answers of a cabinet without partners.
 *
 * Requests to the server are in `requests.cpp`, the card is in `saves.cpp`.
 */
#include "flow.hpp"
#include "../../decomp/src/flow.h"
#include "../../decomp/src/credit.h"

// ---- linked machines
int LinkChoices::Send(int,int){return 0;}
/** The group of linked cabinets. Always empty here. */
struct RoomInfo {
    int unknown00,                 ///< Unknown.
        self,                      ///< This cabinet's player number, from 0.
        count,                     ///< Number of players in the group.
        more[13];                  ///< Unknown. The original has more behind the part the game uses.
};
/**
 * The link between cabinets.
 *
 * One object, which the game's files know by several names: `LinkSetup`, `LinkSelect`, HallLink and others. The files
 * `common2d.cpp` and `tune.h` of the game describe the functions.
 */
class LinkPlay {
public:
    /** What this cabinet does in the link: 0, it is alone. */
    int Role();
    /** The next message of another cabinet: 0, there is none. */
    int Receive(int,void*,int,int*);
    /** Sends a message to the others. Does nothing and gives 0. */
    int Send(const void*,int);
    /** Comes to a point where all wait for each other. Always 1. */
    int Reach(int);
    /** Whether all have come to such a point. Always 1. */
    int AllReached(int);
    /** The group. An empty one. */
    RoomInfo* Room();
    /** Whether a player has sent a message. Always 0. */
    int HasMessage(int);
    /** The message a player sent. -1, because HasMessage() never says yes. */
    int TakeMessage(int);
    /** Marks a message as seen. Does nothing. */
    void ClearMessage(int);
    /** Sends a prepared message. Does nothing and gives 0. */
    int SendMessageId(int);
    /** Whether another cabinet gathers players. Always 0. */
    int IsLinked();
};
LinkPlay* Link(){static LinkPlay one;return &one;}
int LinkPlay::Role(){return 0;}
int LinkPlay::Receive(int,void*,int,int*){return 0;}
int LinkPlay::Send(const void*,int){return 0;}
int LinkPlay::Reach(int){return 1;}
int LinkPlay::AllReached(int){return 1;}
RoomInfo* LinkPlay::Room(){static RoomInfo none{};return &none;}
int LinkPlay::HasMessage(int){return 0;}
int LinkPlay::TakeMessage(int){return -1;}
void LinkPlay::ClearMessage(int){}
int LinkPlay::SendMessageId(int){return 0;}
int LinkPlay::IsLinked(){return 0;}
void LinkSetup::Enter(const char*,int,int,int,const char*,int,int,int,int,__int64){}
int LinkSetup::OpenLocal(){return 0;}
int LinkSetup::OpenOnline(){return 0;}
void LinkSetup::Leave(){}
LinkMember* LinkSetup::Member(int){static LinkMember none{};return &none;}
LinkRoom* LinkSetup::Room(){static LinkRoom none{};return &none;}
LinkRules* LinkSetup::Rules(){static LinkRules none{};return &none;}
int LinkSetup::EventGame(){return -1;}
int LinkSetup::InTournament(){return 0;}
/** The game that another cabinet gathers players for, as in `selectgame.cpp` of the game. Always empty. */
struct HallRules {
    char unknown00[0x40];          ///< Nothing but zeros. The game reads two numbers of it.
};
/** The link between cabinets, as in `selectgame.cpp` of the game. The same object as LinkPlay. */
class HallLink {
public:
    /** Whether another cabinet gathers players. Always 0. */
    int IsGathering();
    /** Its game. An empty one. */
    HallRules* Rules();
    /** Whether online play is possible. Always 0. */
    int IsOnline();
};
int HallLink::IsGathering(){return 0;}
HallRules* HallLink::Rules(){static HallRules none{};return &none;}
int HallLink::IsOnline(){return 0;}
int LinkSelect::DecidedSong(){return -1;}
int LinkSelect::DecidedCharts(){return 0;}
void LinkSelect::Decide(int,int,int){}
void LinkSelect::Wish(int,int,int){}
int* LinkSelect::WishOf(int){static int none;none=-1;return &none;}
int LinkSelect::AllWished(){return 0;}
int LinkSelect::StateOf(int){return 0;}
unsigned LinkSelect::Seed(){return GetTickCount();}
/** What a player of a linked game has chosen, as in `tunehud.cpp` of the game. */
struct LinkItem {
    int unknown00,                 ///< The difficulty. The game does not use it here.
        item;                      ///< Id of the item. Always 0, none.
};
/** The link between cabinets, as in `tunehud.cpp` of the game. The same object as LinkPlay. */
struct LinkItems {
    /** What a player has chosen. Always nothing. */
    LinkItem* Member(int);
};
LinkItem* LinkItems::Member(int){static LinkItem none{};return &none;}

// ---- the network service. "Online" lists every song and lets the game read
// the player's card, which here is a file (saves.cpp).
bool Campaign::Load(){Clear();return false;}                          // as the original without the server's files
bool EventInfo::Load(){Clear();return false;}
bool NavigatorTargets::Load(){Clear();return false;}
/** This cabinet in the network. The same object as `Network()`. */
struct Machine {
    /** Its number, always 0. */
    int Number();
    /** Its name, always empty. */
    const char* Name();
};
int Machine::Number(){return 0;}
const char* Machine::Name(){return "";}
const char* NetworkFiles::Picture(int){return "";}
const char* NetworkFiles::Text(int){return "";}
void NetworkFiles::SetGame(int,int,int,int){}
void NetworkFiles::SetSlot(unsigned,int,const char*,const char*){}
/**
 * Switches the output of the card reader on. There is none. The names of these three are wrong, they are not about the
 * network.
 */
void OnlineAgain();
/** Breaks off reading a card. Does nothing: our card needs no reader. */
void OnlineLost();
/** Switches the output of the card reader off. There is none. */
void OnlineLost2();
void OnlineAgain(){}
void OnlineLost(){}
void OnlineLost2(){}
/** The start of the network service, as in `attract.cpp` of the game. */
struct NetworkState {
    /** Whether it is through with its start. Always 1, there is nothing to wait for. */
    int Ready();
};
int NetworkState::Ready(){return 1;}
/** Where the cabinet stands, as in `reward.cpp` of the game. */
struct RegionFiles {
    /** The country. Always -1, unknown. So nobody gets a title for a country. */
    int Region();
};
int RegionFiles::Region(){return -1;}
/** Fetches the texts the network has changed. There are none: always 0. */
int UpdateShops();
int UpdateShops(){return 0;}
/** Notes when a play begins, for the operator's statistics, which do not exist here. Always 0. */
int StartPlayTime(int);
/** Notes when a play ends, for the same statistics. Always 0. */
int StopPlayTime(int,int,int);
int StartPlayTime(int){return 0;}
int StopPlayTime(int,int,int){return 0;}
// ---- screens left out: rewards of campaigns and events, linked play, and
// lists from the server while nobody plays. They end at once.
namespace {
/** A screen that ends at once. LEFT_OUT() puts it in the place of a real one. */
class Skipped final:public CSeqTaskBase {
public:
    /** Has the screen end in its first update. */
    void Init()override{flow::note("  left out");state=TASK_ENDING;}
    /** Draws nothing. */
    void Draw()override{}
};
/**
 * Makes a screen that is just being constructed into a Skipped one.
 * @param task  The screen, still without anything of its own.
 */
void skip(CSeqTaskBase* task){
    static_assert(sizeof(Skipped)==sizeof(CSeqTaskBase));
    task->CSeqTaskBase::~CSeqTaskBase();
    new(task) Skipped;
}
}
/** The constructor of a screen that is left out. It needs the server or a second cabinet, see `docs/guide/game.md`. */
#define LEFT_OUT(name) name::name(){skip(this);}
/** @cond */
LEFT_OUT(CStampTask) LEFT_OUT(CEventRewardTask) LEFT_OUT(CMatchingTask)
LEFT_OUT(CEventRegulationTask) LEFT_OUT(CResultLocalTask) LEFT_OUT(CResultEventSoloTask)
LEFT_OUT(CUnlockRewardTask)
/** @endcond */
/** The same for a screen of the attract loop, which has no class in the game's headers. */
#define ATTRACT(name) class name:public CSeqTaskBase {public:name();}; LEFT_OUT(name)
ATTRACT(CHitChartTask) ATTRACT(CRankingTask) ATTRACT(CRecruitTask)
