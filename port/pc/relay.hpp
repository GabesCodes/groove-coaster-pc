/**
 * @file
 * The relay of a room: every player connects to it and nobody to another player, so nobody has to know where the others are.
 *
 * It passes messages on and understands none of them. On a local network it runs inside the host's game, on a thread of its own, so
 * there is no server to start. A relay on the internet has to speak the same language:
 *
 * - A player asks for `GET /v1/CODE?key=KEY`, the host with `&host=1`, and gets a WebSocket. `CODE` names the room, `KEY` is a secret
 *   number of the player, with which he gets his seat back when his connection was lost. Refused with 404: no such room, 409: the host
 *   wants a code that is taken, 423: the room is full, 400: anything else.
 * - Every binary message has one of these letters in front:
 *
 * | From the relay | Content |
 * |---|---|
 * | `W` | Welcome: the player's seat, and a bit for every seat that is connected |
 * | `J` | This seat has connected |
 * | `L` | This seat has lost its connection. It is kept for #kSeatKept ms |
 * | `G` | This seat is free: its player has left |
 * | `M` | Seat of the sender, then his message |
 *
 * | To the relay | Content |
 * |---|---|
 * | `A` | A message for all others |
 * | `T` | A seat, then a message for this one only |
 * | `X` | The player leaves |
 *
 * - The text `ping` is answered with the text `pong`. Players send it every two seconds.
 *
 * On the internet `CODE` is the name of the room that `seal.hpp` makes from its secret, and all messages between players are encrypted
 * there. The relay cannot read them. A connection that has not asked for the room within #kGreeting ms ends, and there are never more
 * than #kStrangers of them.
 *
 * On a local network the host's game also answers those who look for its code, see findRelay() in `wire.cpp`: they ask everybody with a
 * broadcast, `GC4MAX-LINK? 1 CODE`, and only the game with that code answers, `GC4MAX-LINK! 1 CODE PORT`.
 */
#pragma once
#include <memory>
#include <string>
#include <vector>
namespace pc {
constexpr int kSeats=4,            ///< Players in a room.
    kLookPort=47147,               ///< UDP port for those who look for a code.
    kMessageMost=16*1024;          ///< Bytes of a message at most.
constexpr int kStrangers=8,        ///< Connections at most that have not asked for the room yet.
    kInternetPort=47147;           ///< TCP port of a room for the internet, unless `link.port` names another one.
constexpr unsigned kGreeting=5000, ///< See #kStrangers.
    kSeatKept=60000,///< For so many ms a lost player gets his seat back.
    kSilent=10000;                 ///< After so many ms without a sign a player counts as lost.
/** A running relay with one room. */
class Relay {
public:
    /** Makes one that does not run yet. */
    Relay();
    /** Stops it. All connections end. */
    ~Relay();
    /**
     * Starts it.
     * @param code     Code of the room.
     * @param host     Secret number of the host, so that nobody else can take his seat.
     * @param here     Only for this computer. Nothing can come from outside then, and Windows does not ask about its firewall.
     * @param look     Port for those who look for the code, usually #kLookPort.
     * @return False when Windows does not allow it, or something else uses the port for looking.
     */
    bool open(const std::string& code,const std::string& host,bool here,int look);
    /**
     * Starts it for a room on the internet. It does not answer to those who look for a code.
     * @param code  Name of the room, see `seal.hpp`.
     * @param host  Secret number of the host.
     * @param here  Only for this computer, for tests.
     * @param port  The port. If something else uses it, one of the next three.
     * @return False when Windows does not allow it.
     */
    bool openInternet(const std::string& code,const std::string& host,bool here,int port);
    /** The TCP port that it listens on. */
    int port()const;
    /** Lines for the log since the last question. The relay's thread must not write there itself. */
    std::vector<std::string> notes();
private:
    struct Room;                   ///< Everything about it.
    std::shared_ptr<Room> room;    ///< Shared with the thread.
};
}
