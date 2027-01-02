/**
 * @file
 * Opens a port on the player's own router, so that friends on the internet can reach the room in his game. UPnP, which most routers at
 * home understand: the game asks the network for the router, and the router for the port. Nobody else is asked, no service is needed.
 *
 * The port is only open while there is a room. The router closes it by itself an hour after the game has last asked, should the game not
 * have come to it. Some routers only know ports without an end: for those `link.left` in `pc.ini` says what is open, and the next start of a game that
 * has crashed closes it, see Router::sweep().
 */
#pragma once
#include <memory>
#include <string>
#include <vector>
namespace pc {
/** What came of it. */
enum RouterState {ROUTER_ASKS,     ///< Nobody knows yet.
    ROUTER_OPEN,                   ///< The port is open.
    ROUTER_SILENT,                 ///< No router has answered, or UPnP is switched off in it.
    ROUTER_REFUSES,                ///< It does not want to.
    ROUTER_SHARED,                 ///< It has no address of its own on the internet: the provider shares one between many homes.
    ROUTER_CLOSED                  ///< An old port is settled, see Router::sweep().
};
/** An open port. */
class Router {
public:
    /** Makes one that does nothing yet. */
    Router();
    /** Closes the port. */
    ~Router();
    /**
     * Begins to ask, on a thread of its own.
     * @param port  The port of the room on this computer.
     * @param ask   For tests: `address:port` of what stands in for a router. Empty for the real one.
     */
    void open(int port,const std::string& ask);
    /**
     * Closes a port that an earlier game has left open, if the router still says that it is ours. state() is #ROUTER_CLOSED once that is settled.
     * @param port  The port on the router.
     * @param ask   See open().
     */
    void sweep(int port,const std::string& ask);
    /**
     * Closes the port. Waits for the router, a second and a half at most.
     * @return Whether nothing is open there now. False when the router has not answered in time.
     */
    bool close();
    /** Whether the port is open without an end, because the router knows no other way. */
    bool forever()const;
    /** How it is. */
    RouterState state()const;
    /** The router's address on the internet, once the port is open. */
    std::string address()const;
    /** The port there. Mostly the same as on this computer. */
    int port()const;
    /** Lines for the log since the last question. No addresses: players send their logs to others. */
    std::vector<std::string> notes();
private:
    struct Work;                   ///< Everything about it.
    std::shared_ptr<Work> work;    ///< Shared with the thread, which may outlive this object for a moment.
};
/** This computer's addresses in its networks, those with a way out first. VPNs count too. Four at most. */
std::vector<std::string> homeAddresses();
/** Its address on the internet where every computer has one of its own, IPv6. Empty when there is none. */
std::string ownSix();
/** Whether an address like `203.0.113.5` can be reached from the internet. */
bool isPublic(const std::string& address);
}
