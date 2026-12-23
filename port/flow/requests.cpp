/**
 * @file
 * What the game asks the network for. Nobody answers offline: requests for lists fail, and reports about a game count
 * as sent.
 *
 * "Online" is always true, because the game only lists all songs and reads the card when it is.
 */
#include "flow.hpp"
#include "../../decomp/src/requests.h"

NetworkManager* Network(){static NetworkManager one;return &one;}
int NetworkManager::IsOnline(){return 1;}
int NetworkManager::Region(){return -1;}
unsigned LinkedGroup::Count(){return 0;}
bool CNesysCommTask::RequestRankings(){return false;}
bool CNesysCommTask::RequestMusic(){return false;}
bool CNesysCommTask::RequestUnlockRewards(){return false;}
// Every game reports its start, kind and end. Nobody listens, so they are done at once.
ProcessGameStart::ProcessGameStart(CNesysCommTask*,bool show)throw():Process(8,0,show,false){}
int ProcessGameStart::Step(CNesysCommTask*){state=2;return 0;}
int ProcessGameStart::Send(CNesysCommTask*){return 1;}
ProcessGameKind::ProcessGameKind(CNesysCommTask*,bool show)throw():Process(0,0,show,false){}
int ProcessGameKind::Step(CNesysCommTask*){state=2;return 0;}
int ProcessGameKind::Send(CNesysCommTask*,const char*){return 1;}

CNesysCommTask::Process::Process(int i,int r,bool busy,bool end):id(i),result(r),showBusy(busy),showEnd(end),state(0),timeLeft(0){}
CNesysCommTask::Process::~Process(){}
ProcessGameEnd::ProcessGameEnd(CNesysCommTask*,bool show):Process(9,0,show,false){}
int ProcessGameEnd::Step(CNesysCommTask*){state=2;return 0;}
int ProcessGameEnd::Send(CNesysCommTask*){return 1;}
