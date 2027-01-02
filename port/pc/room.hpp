/**
 * @file
 * A room of Link Play: up to four players who play the same song at the same time, each on his own computer.
 *
 * The host opens it and gets a code of six letters, the others type that. Everybody is connected to a relay (`relay.hpp`) and to nobody
 * else. What the players tell each other are short messages: who they are, how far they are, which song it is, and during a song the
 * stream of what they press (`plays.hpp`), ten times a second.
 *
 * A match goes like a course with one song (`courses.hpp`): the song list closes, and the game's own screens for difficulty, item and
 * sounds and for the result come as always. Two things are added, and none of them inside the running song: before its first frame the
 * game is held until everybody is there, and afterwards all results are on one page.
 *
 * Nothing in here ever waits for the network. When a connection is lost, the song goes on.
 */
#pragma once
#include "relay.hpp"
#include "wire.hpp"
#include <array>
#include <deque>
#include <string>
#include <vector>
struct PlayResult;
namespace pc {
constexpr int kRoomVersion=2,      ///< Of the messages. Players with another one cannot play together.
    kCodeSize=6;                   ///< Letters of a code.
constexpr const char* kCodeLetters="ABCDEFGHJKLMNPQRSTUVWXYZ23456789"; ///< Those of a code. None looks like another.
/** How far a player is. */
enum Phase {PHASE_ROOM,            ///< Not in a match.
    PHASE_CHOOSING,                ///< Chooses difficulty and item.
    PHASE_LOADING,                 ///< The song loads.
    PHASE_WAITING,                 ///< Ready, and waits for the others.
    PHASE_PLAYING,                 ///< The song runs.
    PHASE_DONE,                    ///< He has a result.
    PHASE_LEFT,                    ///< He has left the match, or could not begin.
    PHASE_COUNT                    ///< Number of these.
};
/** Where a player is while no match runs. */
enum Whereabouts {WHERE_ROOM,      ///< Looks at the page of the room.
    WHERE_SONGS,                   ///< In the song list, or in another menu there.
    WHERE_PICKING,                 ///< Chooses a song for the room.
    WHERE_RESULT,                  ///< Looks at his result.
    WHERE_ELSE,                    ///< On another screen, or in a song of his own.
    WHERE_AWAY,                    ///< Another window is in front.
    WHERE_COUNT                    ///< Number of these.
};
/** The result of a player. */
struct RoomResult {
    bool there=false,              ///< It has arrived.
        clear=false,               ///< The song was cleared.
        fullChain=false,           ///< With a full chain.
        perfect=false;             ///< Full score.
    unsigned score=0,              ///< Points as on the result screen.
        chain=0,                   ///< Longest chain.
        hits[4]{};                 ///< MISS, GOOD, COOL, GREAT.
};
/** What a player tells the others about how far he is. */
struct RoomState {
    bool ready=false,              ///< He wants the match to begin.
        playable=false;            ///< He has the files of the song.
    int phase=PHASE_ROOM,          ///< A #Phase.
        round=0,                   ///< The match that #phase is about.
        difficulty=0,              ///< His difficulty in it.
        where=WHERE_ELSE;          ///< One of #Whereabouts.
    unsigned files=0;              ///< A sum of the chart files of the song that is chosen. The same for all who can play together.
    /** The same. */
    bool operator==(const RoomState&)const=default;
};
/** A player. */
struct RoomPlayer {
    bool here=false,               ///< The seat is taken.
        linked=false,              ///< And he is connected.
        known=false,               ///< He has said who he is.
        other=false;               ///< He has another version of the game.
    unsigned long long lost=0;     ///< Since when he is not #linked, in ms of the computer's clock.
    std::string name;              ///< His name as the card has it, 8 bytes at most. Empty for a guest.
    int avatar=0,                  ///< His avatar.
        title=0,                   ///< His player title.
        navigator=0;               ///< His navigator.
    RoomState state;               ///< How far he is.
    int playRound=0;               ///< The match that #stream belongs to.
    std::vector<std::uint8_t> stream; ///< What he has pressed in it so far.
    int resultRound=0;             ///< The match that #result belongs to.
    RoomResult result;             ///< His result.
    int sticker=0,                 ///< The last sticker that he has sent, 0 for none, #kVoice for his navigator's voice.
        stickers=0;                ///< How many times in a row he has sent it.
    unsigned long long stuck=0;    ///< When that was, in ms of the computer's clock.
};

// ---- The room
/** Opens a room on the local network, or on the relay that `link.relay` names. The player is its host. */
void hostRoom();
/** Opens a room for friends on the internet. They come with roomInvitation(), straight to this computer, and everything is encrypted. */
void hostInternet();
/** Goes into the room with this code, or with an invitation, whatever stands around that. */
void joinRoom(const std::string& code);
/** Whether the room is one for the internet. */
bool roomIsInternet();
/** The host's invitation, for his friends. Empty while the router has not answered. It has his address in it, so it is never shown. */
std::string roomInvitation();
/** How friends on the internet can reach the host, in a sentence. */
std::wstring roomDoor();
/** Whether #roomDoor() is good news. */
bool doorOpen();
/** Leaves it. A song goes on. */
void leaveRoom();
/** Whether the player is in a room, or on his way into one. */
bool inRoom();
/** Counts the rooms that he went into, so that a page knows whether it is still the same one. */
unsigned roomVisit();
/** Whether the connection to the relay is there. */
bool roomOpen();
/** Why the player is in no room any more, or a word about the connection. Empty when all is well. */
std::wstring roomTrouble();
/** The code. */
const std::string& roomCode();
/** The player's own seat. -1 without a connection. */
int mySeat();
/** His seat in the last match. It stays when the room is gone, so that its result can still be shown. */
int matchOwnSeat();
/** The seat of the host: the first one that is taken. */
int hostSeat();
/** Whether the player is the host. */
bool isHost();
/** A seat. That of the player himself too. */
const RoomPlayer& roomPlayer(int seat);
/** Players in the room, with himself. */
int roomPlayers();
/** The song that is chosen, -1 for none. */
int roomSong();
/** Whether that song was played already, so that another one comes next. */
bool roomSongPlayed();
/** The host chooses a song. */
void setRoomSong(int song);
/** Why the player cannot be ready. Empty when he can. */
std::wstring whyNotReady();
/** Whether he is. */
bool amReady();
/** Says that he is ready, or not any more. The match begins as soon as all are. */
void setReady(bool ready);

// ---- Talking
constexpr int kVoice=-1;           ///< In the place of a sticker: the navigator of the sender says something.
/** A line of the talk in the room. */
struct TalkLine {
    int seat=-1,                   ///< Who, or -1 for the room itself.
        sticker=0,                 ///< The sticker. 0 for a line with #text.
        times=1;                   ///< How many times in a row.
    std::wstring name,             ///< His name at that time.
        text;                      ///< What he says.
};
/** What was said, the newest last. 60 lines at most. */
const std::deque<TalkLine>& talk();
/** Counts everything that changes in talk(), and in the queue. */
unsigned talkCount();
/** Lines that there ever were in talk(). */
unsigned talkLines();
/** Says something to all, #kSayMost letters at most. Nothing happens for an empty text, or when it is too much at once. */
void sayText(const std::wstring& text);
constexpr size_t kSayMost=120;     ///< Letters of a text.
/** Sends a sticker, or #kVoice. False when there were too many in a moment. */
bool sendSticker(int id);
/** Whether stickers and texts of others are shown, and whether they are heard. */
enum TalkMode {TALK_ALL,TALK_SILENT,TALK_OFF};
/** The player's choice. */
TalkMode talkMode();

// ---- The queue
/** A song that waits. */
struct Queued {
    int song=0,                    ///< Its id.
        seat=0;                    ///< Who has added it.
    /** The same. */
    bool operator==(const Queued&)const=default;
};
constexpr int kQueueMost=20;       ///< Songs that can wait.
/** What comes next, the next one first. */
const std::vector<Queued>& roomQueue();
/** Whether only the host can add songs. */
bool queueLocked();
/** Whether the next song is drawn by lot instead of the first one. */
bool queueDraws();
/** Whether this player can add a song now. */
bool canQueue();
/** Adds a song. When the room has none, or has played the one that it has, it becomes the room's song at once. */
void queueSong(int song);
/** Takes one out. Only the host, or whoever has added it. */
void unqueue(int at);
/** The host moves one to another place. */
void moveQueued(int from,int to);
/** The host makes it the room's song at once. */
void playQueued(int at);
/** The host allows or forbids others to add songs. */
void lockQueue(bool locked);
/** The host has the next song drawn by lot, or takes them in order. */
void drawQueue(bool draw);
/** The page of the room, or the one that picks a song, is open: for the others, see #Whereabouts. */
void lookingAt(Whereabouts where);

// ---- A match
/** Whether a match runs, from its beginning until the song list is back. */
bool matchOn();
/** Its number. */
int matchRound();
/** The song of the last match. */
int matchSongNow();
/** The others in it, as seats. */
std::vector<int> matchFriends();
/** Everybody who took part in the last match, as seats, with the player himself. */
std::vector<int> lastMatch();
/** Whether this player still counts for the others: he is there, or was a moment ago. */
bool stillThere(int seat);
/** Whether the player waits before the first frame of the song. */
bool matchWaits();
/** Seconds until the song begins, once that is known, else -1. */
int matchCount();
/** Whether the song begins now: the moment has come, or there is no connection to wait for. */
bool matchDue();
/** The host begins without those who are not ready. */
void beginAnyway();
/** The player gives up the match: before the song, and in it with leaveSong(). */
void leaveMatch();
/** Whether he can do that in the menu now: on the screen before the song. */
bool canLeaveMatch();
/** The key for the menu was pressed in the song of a match. There is no pause: pressed twice within two seconds it leaves the song. */
void matchEscape();

// ---- For the game's screens, see `courses.cpp`
/** The song list takes orders. */
void matchListReady();
/** Whether the song list shall close for a match. */
bool matchBegins();
/** Sets its song. False without a match. */
bool nextMatchSong();
/** Whether the player has left the match and the song list has not come yet. */
bool matchStopped();
/** The song has a result, and the game's own result screen is over. */
void matchResult(const PlayResult& result);
/** Whether everybody who still counts has a result of the last match. */
bool allResults();

// ---- For the main loop
/** Once a pass, also while a menu is open: takes and sends messages. */
void roomFrame();
/** Once a frame of the game, after its tasks: follows the match and opens its pages. */
void watchMatch();
/** For tests: whether the test player has to leave the song list alone, because he waits there for a match. */
bool testerWaits();
/** Leaves the room at the end of the program. */
void closeRoom();
}
