/**
 * @file
 * Hands pictures from a hidden copy to the running game.
 *
 * There are two ways. With the faster display (`flip.hpp`) both programs have a device whose textures other programs can open, so the
 * picture never leaves the graphics card. Otherwise the pixels go through memory that both see, which costs more and is meant for the
 * smaller pictures.
 *
 * There are some places for pictures. The copy works a few frames ahead. It draws into the place with the oldest picture that nobody
 * looks at, and says which frame it shows when the graphics card is done with it. The running game takes the picture of the frame that
 * it wants, or the one before, and never waits. So the friend moves as evenly as the own song.
 */
#pragma once
#include "../flow/flow.hpp"
#include "board.hpp"
#include <string>
#include <wrl/client.h>
namespace pc {
/** The board of the running game. NULL when this program is no hidden copy. In `copy.cpp`. */
Board* copyBoard();
/**
 * In a copy: hands over a picture.
 * @param picture  The picture, on the device behind the recorder.
 * @param part     The part of it that counts.
 */
void handOver(IDirect3DSurface9* picture,const RECT& part);
/** In a copy: looks whether the last picture is finished, while no new one is drawn. */
void finishHandOver();
/** In a copy: a new song begins, and the pictures of the last one do not count any more. */
void forgetHandOver();
/** In a copy: writes to the log how many there were. */
void handOverTotals();
/** In a copy: frees everything. */
void closeHandOver();
/** Name of the memory for the pixels that belongs to a board. */
std::wstring pixelsName(const std::wstring& board);
/** Largest picture whose pixels go through memory. */
constexpr LONG kPixelsMost=720*1280;
/** In the running game: the pictures of one copy. */
class FriendPictures {
    Microsoft::WRL::ComPtr<IDirect3DTexture9> places[kPictures]; ///< Those of the copy, or with pixels only the first one, which is ours.
    Microsoft::WRL::ComPtr<IDirect3DSurface9> passing; ///< Pixels on their way to the graphics card.
    HANDLE map=nullptr;            ///< The memory for pixels.
    const BYTE* pixels=nullptr;    ///< It.
    LONG made=0,                   ///< Board::made of #places.
        width=0,                   ///< Their size.
        height=0,                  ///< See #width.
        now=-1,                    ///< The one that was taken last.
        frame=-1;                  ///< What it shows. With pixels to see whether there is a newer one.
    int count=0;                   ///< Pictures taken so far.
public:
    /** Makes the memory for the pixels. */
    explicit FriendPictures(const std::wstring& board);
    /** Frees everything. */
    ~FriendPictures();
    FriendPictures(const FriendPictures&)=delete;
    FriendPictures& operator=(const FriendPictures&)=delete;
    /**
     * The picture of a frame, or the last one before it. Good until the next question.
     * @param b      The board.
     * @param want   The frame.
     * @param oldest Older ones do not count.
     * @return The picture. NULL when there is none.
     */
    Microsoft::WRL::ComPtr<IDirect3DSurface9> look(Board& b,LONG want,LONG oldest);
    /** The frame that the last one showed. */
    LONG shown()const{return frame;}
    /** The device goes, or a new song begins: lets go of all pictures. */
    void drop(Board& b);
    /** How many different ones were taken. */
    int taken()const{return count;}
};
}
