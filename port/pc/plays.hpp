/**
 * @file
 * Plays as a stream of bytes: what the player pressed in each frame of a song, small enough for a file or for the internet.
 *
 * The game reads its ten switches once a frame, 60 times a second, and its judge knows nothing else of the player. So the switches of
 * every frame are the whole play, and the same game gives the same notes hit, score and chain for them again. A stream begins with a
 * head that says what was played and how, and goes on with short records:
 *
 * | Record | Content |
 * |---|---|
 * | `H` | Version, length, then what PlayHead has |
 * | `I` | Frames since the last `I`, and the switches that are down from then on. Frame 0 is what the judge compares the first one with |
 * | `C` | A check: frame, points, chain, and a sum of everything that judge and score know. Every #kCheckEvery frames |
 * | `N` | Everything up to this frame is known. For a play that is still going on |
 * | `E` | The end: number of frames, points, longest chain, hits by grade, and a sum of all bytes before it |
 *
 * Numbers have seven bits in each byte, the lowest first, and the eighth says that more follow. A song takes 5 to 10 KB.
 *
 * A stream can be read while it still arrives, so a play over the internet is a file that is not finished yet.
 */
#pragma once
#include <cstdint>
#include <string>
#include <vector>
namespace pc {
constexpr int kPlayVersion=1,      ///< Of the stream. Another one is not read.
    kCheckEvery=30;                ///< Frames from one check to the next, half a second.
/** What was played, and everything that the judge depends on. */
struct PlayHead {
    int song=0,                    ///< Song id.
        difficulty=0,              ///< 0 to 3.
        item=0,                    ///< Item in play, 0 for none.
        skin=0,                    ///< Skin, 0 for that of the song.
        sound=0,                   ///< Tap sounds.
        avatar=0,                  ///< Avatar.
        title=0,                   ///< Player title.
        navigator=0,               ///< Navigator.
        tune=1,                    ///< Which song of his game it was, as the display of the song says.
        tunes=1,                   ///< Of how many.
        judge=0;                   ///< The judge's delay in ms, `inputDelay` of the game's settings. It has the player's picture delay in it.
    unsigned chart=0;              ///< A sum of the chart's notes, see chartSum(). Another chart cannot be played.
    unsigned when=0;               ///< When it was played, in seconds since 1970.
    std::string name;              ///< The player's name as the card has it, 8 bytes at most.
};
/** A check, see the table above. */
struct PlayCheck {
    int frame=0;                   ///< After this frame.
    unsigned points=0,             ///< Points.
        chain=0,                   ///< Chain.
        sum=0;                     ///< Sum of everything that judge and score know.
};
/** The end of a play. */
struct PlayEnd {
    int frames=0;                  ///< Frames of the song that were played.
    unsigned points=0,             ///< Points, without the bonus for clearing.
        chain=0;                   ///< Longest chain.
    unsigned hits[4]{};            ///< MISS, GOOD, COOL, GREAT.
    bool cleared=false;            ///< The song was cleared.
};
/** Makes a stream. */
class PlayWriter {
    std::vector<std::uint8_t> bytes; ///< The stream so far.
    unsigned bits=0;               ///< Switches that are down.
    int last=0;                    ///< Frame of the last `I`.
public:
    /** Begins it. */
    explicit PlayWriter(const PlayHead& head);
    /** What is down in a frame. Frames come in order. Only changes are written. */
    void input(int frame,unsigned down);
    /** Adds a check. */
    void check(const PlayCheck& c);
    /** Says up to which frame the input is known. */
    void known(int frame);
    /** Ends it. */
    void end(const PlayEnd& e);
    /** The stream so far. */
    const std::vector<std::uint8_t>& stream()const{return bytes;}
};
/** Reads a stream, also one that is still arriving. */
class PlayReader {
public:
    /** How far it is. */
    enum State {WAITING,           ///< The head has not arrived yet.
        PLAYING,                   ///< There is a head.
        ENDED,                     ///< All of it is there, and its sum is right.
        DAMAGED                    ///< It makes no sense. What came before is still good.
    };
private:
    std::vector<std::uint8_t> bytes; ///< What has arrived.
    size_t at=0;                   ///< The first byte that was not understood yet.
    State now=WAITING;             ///< See State.
    PlayHead head_;                ///< The head.
    PlayEnd end_;                  ///< The end.
    std::vector<std::pair<int,unsigned>> changes; ///< Frame and switches, in order.
    std::vector<PlayCheck> checks_;///< The checks, in order.
    int known_=-1;                 ///< The input is known up to this frame.
    /** Takes the next record. Returns false when it is not complete. */
    bool next();
public:
    /** Takes bytes that have arrived. Returns the state. */
    State feed(const void* data,size_t size);
    /** Nothing more will arrive. A stream without its end counts as damaged then, and what is there can still be played. */
    void close(){if(now!=ENDED)now=DAMAGED;}
    /** How far it is. */
    State state()const{return now;}
    /** The head. Only good after #WAITING. */
    const PlayHead& head()const{return head_;}
    /** The end. Only good with #ENDED. */
    const PlayEnd& end()const{return end_;}
    /** The input is known up to this frame. A play that has ended, or is damaged, presses nothing after that. */
    int known()const{return now==ENDED||now==DAMAGED?0x7fffffff:known_;}
    /** The switches that are down in a frame. */
    unsigned down(int frame)const;
    /** The checks so far. */
    const std::vector<PlayCheck>& checks()const{return checks_;}
    /** The last check that is not after a frame, or NULL. */
    const PlayCheck* checkAt(int frame)const;
};
/** The sum that a stream uses, CRC-32. */
unsigned playSum(const void* data,size_t size,unsigned before=0);
}
