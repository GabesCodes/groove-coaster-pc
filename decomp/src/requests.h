/**
 * @file
 * The three requests that CNesysCommTask makes itself, and the network objects it asks directly.
 *
 * None of this is decompiled. In the original each request sends messages to the game's server. Our program puts
 * `port/flow/requests.cpp` in its place: every request is sent, does nothing and is over after one step.
 * CNesysCommTask::Process has the list of all requests.
 */
#pragma once
#include "session.h"

/** Tells the server that a game starts. 32 bytes. Request 8, sent by CNesysCommTask::StartGame(). */
class ProcessGameStart : public CNesysCommTask::Process {
public:
    /**
     * Makes the request. Nothing is sent yet.
     * @param owner     The task. Not used.
     * @param showBusy  Whether the saving sign appears. Always false.
     */
    // EXTERN: GC471 0x0061cdc0
    ProcessGameStart(CNesysCommTask* owner, bool showBusy) throw();
    /**
     * Sends the message with the card's data, then waits for the answer. Our program is done at once.
     * @param owner  The task with the player's data.
     * @return Not 0 to go on in the next frame, 0 when it is over.
     */
    virtual int Step(CNesysCommTask* owner);
    /**
     * Prepares the request. There is nothing to prepare here, all of the work is in Step().
     * @param owner  The task. Not used.
     * @return 1. A 0 would drop the request.
     * @callers CNesysCommTask::StartGame()
     */
    // EXTERN: GC471 0x0061cd00
    int Send(CNesysCommTask* owner);

    char unknown18[8];             ///< The number of the step and the message. Our program does not use them.
};

/**
 * Saves the player's data at the end of a game. 60 bytes. Request 10, sent by CNesysCommTask::SaveChoices().
 *
 * With a card and outside the tournament mode the original sends every row with #SAVE_CHANGED, one message for each,
 * and marks it with #SAVE_SENT. ExpConfig can switch off each kind of row. Then it sends the charts played, the event game
 * and a line for the operator's books. In our program CNesysCommTask::RequestFinish() writes the save file instead.
 */
class ProcessGameEnd : public CNesysCommTask::Process {
public:
    /**
     * Makes the request. Nothing is sent yet.
     * @param owner     The task. Not used.
     * @param showBusy  Whether the saving sign appears.
     */
    // EXTERN: GC471 0x0061d140
    ProcessGameEnd(CNesysCommTask* owner, bool showBusy);
    /**
     * Sends the next row or waits for an answer. Our program is done at once.
     * @param owner  The task with the player's data.
     * @return Not 0 to go on in the next frame, 0 when it is over.
     */
    virtual int Step(CNesysCommTask* owner);
    /**
     * Prepares the request. There is nothing to prepare here, all of the work is in Step().
     * @param owner  The task. Not used.
     * @return 1. A 0 would drop the request.
     * @callers CNesysCommTask::SaveChoices()
     */
    // EXTERN: GC471 0x0061cfc0
    int Send(CNesysCommTask* owner);

    char unknown18[36];            ///< The number of the step, five messages and the place in the tables. Our program
                                   ///< does not use them.
};

/** Tells the server which kind of game was chosen. 32 bytes. Request 9, sent by CNesysCommTask::ChooseGame(). */
class ProcessGameKind : public CNesysCommTask::Process {
public:
    /**
     * Makes the request. Nothing is sent yet.
     * @param owner     The task. Not used.
     * @param showBusy  Whether the saving sign appears. Always false.
     */
    // EXTERN: GC471 0x00654ae0
    ProcessGameKind(CNesysCommTask* owner, bool showBusy) throw();
    /**
     * Sends the message, then waits for the answer. Our program is done at once.
     * @param owner  The task with the player's data.
     * @return Not 0 to go on in the next frame, 0 when it is over.
     */
    virtual int Step(CNesysCommTask* owner);
    /**
     * Makes the message.
     * @param owner  The task. The card's number goes into the message.
     * @param text   Kind of game and price, such as `SOLO_PLAY,normal` or `SOLO_PLAY,free` for a first visit.
     * @return 1, or 0 to drop the request. Our program always returns 1.
     * @callers CNesysCommTask::ChooseGame()
     */
    // EXTERN: GC471 0x00654b30
    int Send(CNesysCommTask* owner, const char* text);

    char unknown18[8];             ///< The number of the step and the message. Our program does not use them.
};

/** The network service of the arcade. The same object as in other files, which know other parts of it. */
class NetworkManager {
public:
    /**
     * Whether the game's server can be reached. The original also says no when ExpConfig::noNetwork is set.
     * @return 1 for yes. Our program always says yes, because it answers for the server.
     * @callers CGameData::CheckNetwork()
     */
    // EXTERN: GC471 0x00591f30
    int IsOnline();
    /**
     * Where the arcade is.
     * @return Prefecture of Japan, 1 to 47, or 10000 plus the number of another country. Our program returns -1, which
     *         is no place at all.
     * @callers CNesysCommTask::AddResult()
     */
    // EXTERN: GC471 0x0044eaa0
    int Region();
};
/** The one NetworkManager. */
// EXTERN: GC471 0x0063bb20
NetworkManager* Network();

/** The linked cabinets of the arcade. The same object as Link(). Our program has none. */
class LinkedGroup {
public:
    /**
     * Number of cabinets that are linked, this one included.
     * @return The number, or 0 without a connection. Our program always returns 0.
     * @callers CGameData::CheckNetwork()
     */
    // EXTERN: GC471 0x004082e0
    unsigned Count();
};
/** The one LinkedGroup. */
// EXTERN: GC471 0x0063bb10
LinkedGroup* LinkedMachines();
