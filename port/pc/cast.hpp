/**
 * @file
 * What the pages of a room show of a player and of a song: avatar, title, stickers and jacket. All from the player's own game files, read
 * when they are needed for the first time, and kept.
 */
#pragma once
#include "paint.hpp"
#include <string>
#include <vector>
namespace Gdiplus { class Bitmap; }
namespace pc {
/** The picture of a title, only the part that is not empty. NULL when there is none. */
Gdiplus::Bitmap* titlePlate(int title);
/** The picture of a sticker, 256 x 64 pixels. These are the arcade's messages between linked cabinets. NULL when there is none. */
Gdiplus::Bitmap* stickerPicture(int id);
/** The small picture of an avatar, 60 x 60 pixels. NULL when there is none. */
Gdiplus::Bitmap* avatarPicture(int avatar);
/** The jacket of a song, 196 x 196 pixels. NULL when there is none. */
Gdiplus::Bitmap* jacketPicture(int song);
/** Whether a sticker can be sent. */
bool stickerThere(int id);
/** All stickers, those in English first. */
const std::vector<int>& allStickers();
/** What a sticker says, for whoever cannot see it. Japanese for most of them. */
std::wstring stickerText(int id);
/** Draws one of these pictures into a sheet. Nothing happens for NULL. */
void place(Sheet& s,Gdiplus::Bitmap* picture,float x,float y,float w,float h,float alpha=1);
/**
 * Draws a title in its own proportions, as large as fits.
 * @param s      The sheet.
 * @param title  The title.
 * @param x      Left edge of the room for it.
 * @param y      Upper edge.
 * @param w      Width of the room.
 * @param h      Its height.
 * @param side   Where it stands in there.
 */
void placeTitle(Sheet& s,int title,float x,float y,float w,float h,Side side);
/** The same picture for showSprite(). NULL for NULL. Kept as well. */
const Sprite* spriteOf(Gdiplus::Bitmap* picture);
/** Frees everything. */
void dropCast();
}
