/**
 * @file
 * Encryption between the players of a room on the internet, and the invitation that carries its key.
 *
 * Only standard parts, so that anybody can write it again: HMAC-SHA256 and AES-256-GCM.
 *
 * - The host's game makes a secret of 16 random bytes for every room. It is only in the invitation, never on the line.
 * - Name of the room at the relay: the first 16 bytes of HMAC(secret, "GC4MAX room 1"), in hexadecimal digits.
 * - Key of the room: HMAC(secret, "GC4MAX seal 1"). Every player makes 16 random bytes, his salt, and his key is
 *   HMAC(key of the room, salt). So no two players ever use the same key.
 * - A sealed message: salt (16 bytes), number (8 bytes, the highest first), seat of the receiver or 255 for all, the encrypted
 *   message, and the 16 bytes of GCM's proof. The nonce is four zeros and the number, which begins with 1 and never repeats. GCM also
 *   proves the text "GC4MAX", the sender's seat and the receiver's.
 *
 * So whoever listens on the way reads nothing, and a message that was changed, sent twice, or comes from another seat than its sender's
 * is dropped. What stays visible is who talks to whom, when, and how much.
 *
 * An invitation is `GC4MAX` and letters of #kSealLetters, five bits each, the highest first: a 1 for this format, the secret, the number
 * of addresses, the addresses, and the first four bytes of the SHA-256 of all that. An address is its kind (4, 6 or the length of a name
 * plus 128), its bytes, and its port.
 */
#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <vector>
namespace pc {
constexpr const char* kSealLetters="ABCDEFGHJKLMNPQRSTUVWXYZ23456789"; ///< Letters of an invitation, like those of a code.
constexpr size_t kSecretSize=16;   ///< Bytes of a room's secret.
/** Where a room can be reached. */
struct Address {
    std::string host;              ///< A name, or an address in the usual form.
    int port=0;                    ///< The TCP port.
    /** The same. */
    bool operator==(const Address&)const=default;
};
/** What a host gives to his friends. */
struct Invitation {
    std::string secret;            ///< The room's secret. Empty for none.
    std::vector<Address> places;   ///< Where the room may be reached. Eight at most.
};
/** Writes one as text. */
std::string writeInvitation(const Invitation& invitation);
/** Finds one in a text, whatever stands around it. Without a secret when there is none, or it is damaged. */
Invitation readInvitation(const std::string& text);
/** Random bytes that nobody can guess. */
std::string randomBytes(size_t size);
/** Seals and opens the messages of a room for one player. */
class Seal {
    std::string key,               ///< Key of the room. Empty: nothing is encrypted.
        name,                      ///< See room().
        salt;                      ///< The player's own.
    std::uint64_t count=0;         ///< Number of the last message that was sealed.
    std::map<std::string,std::uint64_t> seen; ///< The last number of every salt.
public:
    using Bytes=std::vector<std::uint8_t>; ///< A message.
    /** Begins with a room. An empty secret switches the encryption off, for the home network. */
    void begin(const std::string& secret);
    /** Whether messages are encrypted. */
    bool on()const{return !key.empty();}
    /** Name of the room at the relay. */
    const std::string& room()const{return name;}
    /**
     * Seals a message.
     * @param from   The player's seat.
     * @param to     Seat of the receiver, -1 for all others.
     * @param plain  The message.
     * @return What goes over the line. Empty when Windows cannot do it.
     */
    Bytes close(int from,int to,const Bytes& plain);
    /**
     * Opens a message.
     * @param from    Seat of its sender, as the relay says.
     * @param me      The player's own seat.
     * @param sealed  What came over the line.
     * @param[out] plain  The message.
     * @return False when it is not genuine, was here before, or is for somebody else.
     */
    bool open(int from,int me,const Bytes& sealed,Bytes& plain);
};
}
