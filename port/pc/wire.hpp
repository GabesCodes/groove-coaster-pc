/**
 * @file
 * A player's connection to the relay of a room, see `relay.hpp`: a WebSocket that is opened from here to there, like a web page. So no
 * router has to be set up. It comes back by itself when it was lost.
 *
 * The game never waits for it. Two threads do that, and only hand messages over.
 */
#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>
namespace pc {
/** How a connection is. */
enum WireState {WIRE_OFF,          ///< There is none, see Wire::end().
    WIRE_LOOKS,                    ///< It looks for the room, or connects for the first time.
    WIRE_OPEN,                     ///< It is there.
    WIRE_LOST                      ///< It was there, and tries to come back.
};
/** Why there is no connection. */
enum WireEnd {END_NONE,            ///< Nothing has gone wrong.
    END_NO_ROOM,                   ///< Nobody has this code.
    END_TAKEN,                     ///< The host wanted a code that is in use.
    END_FULL,                      ///< All seats are taken.
    END_NO_RELAY,                  ///< The relay cannot be reached.
    END_LOST                       ///< The connection was lost and did not come back.
};
/** Where a relay is. */
struct WirePlace {
    std::wstring host;             ///< Its name or address. Empty: look for the code on the local network.
    int port=0;                    ///< Its port.
    bool secure=false;             ///< With encryption, as it has to be on the internet.
    int look=0;                    ///< UDP port to look for the code, for an empty #host.
    bool here=false;               ///< Look only on this computer.
};
/** Reads an address such as `wss://relay.example` or `ws://127.0.0.1:4000`. An empty one without a name when it is none. */
WirePlace readPlace(const std::string& address);
/** A connection. */
class Wire {
public:
    /** Makes one that does nothing yet. */
    Wire();
    /** Leaves the room. */
    ~Wire();
    /**
     * Connects.
     * @param places Where the relay may be. All are tried at once, and the first one that has the room is used from then on.
     * @param code   Code of the room.
     * @param host   The player opens the room, instead of joining it.
     * @param key    His secret number, see newKey().
     */
    void open(const std::vector<WirePlace>& places,const std::string& code,bool host,const std::string& key);
    /** Leaves the room and says so to the others. Waits a moment for that, a quarter of a second at most. */
    void close();
    /** Sends a message. It begins with a letter, see `relay.hpp`. Nothing happens without a connection. */
    void send(std::vector<std::uint8_t> message);
    /** What has arrived since the last question, in its order. The first message after every connection is a `W`. */
    std::vector<std::vector<std::uint8_t>> take();
    /** How it is. */
    WireState state()const;
    /** Why it is #WIRE_OFF. */
    WireEnd end()const;
    /** Lines for the log since the last question. */
    std::vector<std::string> notes();
private:
    struct Line;                   ///< Everything about it.
    std::shared_ptr<Line> line;    ///< Shared with the threads, which may outlive this object for a moment.
};
/** A number that nobody can guess, as `size` letters out of `letters`. */
std::string secret(size_t size,const char* letters);
/** A new secret number for a player. */
inline std::string newKey(){return secret(32,"0123456789abcdef");}
}
