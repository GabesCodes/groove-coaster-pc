/**
 * @file
 * HD pictures for the menus: a folder `HD` beside the game, which the player may have or not.
 *
 * Every picture of a pack takes the place of a rectangle of one file of the game. `decomp/tools/hd_pack.py` makes packs and
 * describes their index. When the menus are drawn at the window's own size (`menus.hpp`), hdSourceOf() tells by the content of a
 * texture which file of the game it is, and playAt() asks findHd() for each rectangle that it draws. If the better picture is
 * there it is drawn, at the same place, with the same color. If not, the game's own is, and the better one gets loaded.
 *
 * The folder with the Switch songs (`pack.hpp`) can bring an index of its own, for jackets only. Those are the very covers of its
 * songs in full size, so they are used whatever the player has chosen here, except where a pack has something better.
 *
 * All categories share one thread that reads, one budget, and one list of textures. The code that loads the game's files knows
 * nothing of all this. In a song nothing is read, and nothing of a song asks for pictures.
 *
 * Everything here belongs to the thread that draws.
 */
#pragma once
#include "../flow/flow.hpp"
#include "hd_image.hpp"
#include <filesystem>
#include <string>
namespace pc {
/** What a pack can have, each in a folder of its own. Another one needs a name and the folder of its originals in `hd.cpp`. */
enum HdCategory {HD_JACKETS,HD_TYPOGRAPHY,HD_NAVIGATORS,HD_AVATARS,HD_MENUS,HD_TITLES,HD_CATEGORIES};
/** The player's choice, `hd.mode` in `pc.ini`. */
enum HdMode {HD_ORIGINAL,           ///< The game's pictures.
    HD_ENHANCED,                   ///< Every category that is there.
    HD_CUSTOM                      ///< Those that the player has switched on.
};
/** The choice. */
HdMode hdMode();
/** Changes it, at once. */
void setHdMode(HdMode mode);
/** Whether a category is switched on for #HD_CUSTOM. */
bool hdChosen(HdCategory category);
/** Switches it on or off. */
void chooseHd(HdCategory category,bool on);
/** How many pictures of a category are there. 0 without its folder, or when its index cannot be used. */
int hdInstalled(HdCategory category);
/** Whether a category is there and used now. */
bool hdUses(HdCategory category);
/** Whether any is. */
bool hdOn();
/** Whether there can be a better picture at all: hdOn(), or the Switch songs brought their covers. */
bool hdThere();
/** The budget that the player has chosen in MB, 16 to 512, or 0 for the automatic one. `hd.cache` in `pc.ini`. */
int hdBudget();
/** Chooses one. */
void setHdBudget(int megabytes);
/** Looks at the folder again. */
void rescanHd();

// ---- the textures of the game
/**
 * The file of the game that a texture shows. The first time its pixels are compared with the marks of the pack, and the answer
 * is kept with the texture. Only a few textures are compared in a frame, and the others are unknown until then.
 * @return Its name in the pack's index. Empty for one that no category is about.
 */
const std::string& hdSourceOf(IDirect3DBaseTexture9* texture);
/**
 * The mark of a picture, as `hd_pack.py` describes it.
 * @param dots    The first pixel, blue first.
 * @param pitch   Bytes from one row to the next.
 * @param width   Width.
 * @param height  Height.
 */
std::string hdMark(const void* dots,int pitch,unsigned width,unsigned height);

// ---- drawing
/** The menus are drawn next: uploads what was read, and has the thread read what the last picture needed. */
void hdFrame();
/** A song is played: nothing is read until hdFrame(). */
void hdRest();
/** A better picture. */
struct HdPart {
    IDirect3DTexture9* texture=nullptr; ///< The picture. Not owned, and only good for this frame.
    HdRect place;                  ///< The rectangle of the original that all of it stands for, in the original's pixels.
    bool nearest=false,            ///< Pixel art: its pixels are not to be mixed.
        levels=false;              ///< But it has smaller levels, for when it is seen smaller than it is.
};
/**
 * Finds the better picture for a part of a file of the game.
 * @param source   The file, see hdSourceOf().
 * @param part     The part, in pixels of the original. Up to one pixel beyond the rectangle of a picture is fine.
 * @param scale    Pixels of the window for one of the original.
 * @param[out] out  The picture.
 * @param urgency  0 for what is seen now, more for what may be seen soon.
 * @return False when there is none, or not yet.
 */
bool findHd(const std::string& source,const HdRect& part,float scale,HdPart& out,int urgency=0);
/**
 * A song is in the list near the chosen one, so its jacket and lettering may be needed soon.
 * @param source    Its sheet.
 * @param scale     Scale of the list's lettering.
 * @param distance  Lines to the chosen one, about.
 */
void expectHd(const std::string& source,float scale,float distance);
/** A navigator in better pictures. */
struct HdFigure {
    HdPart body,                   ///< The figure with its normal face.
        face;                      ///< The other face with some of the figure around it. No texture for the normal one.
    HdRect cut;                    ///< What of #face is to be drawn in the place of #body, in the original's pixels.
};
/**
 * Finds the pictures of a navigator. They are there when all of their faces are, so that they do not change while they talk.
 * @param source  The file with the figure, `.../base.dds`.
 * @param eyes    Number of the eyes, 0 to 5. -1 without a face of its own.
 * @param mouth   Number of the mouth, 0 to 4.
 * @param scale   Pixels of the window for one of the original.
 * @param[out] out  The pictures.
 */
bool findHdFigure(const std::string& source,int eyes,int mouth,float scale,HdFigure& out);
/** Has a texture drawn as it should be: #HdPart::nearest, #HdPart::levels or smooth. For the first texture of the device. */
void setHdSampling(bool nearest,bool levels=false);

// ---- pictures inside the movies of the menus, see `hd_movies.hpp`
/** Counts how often the pack was read. What hdMovieLine() says is only good for the same one. */
int hdPack();
/** Whether the pack has pictures for a movie, such as `common_eng`, and they are used now. */
bool hdMovie(const std::string& movie);
/**
 * Finds the line of the pack for a picture of a movie. It must be the very picture: number, size and every pixel.
 * @param movie   The movie, such as `common_eng`.
 * @param number  The picture's number in it.
 * @param width   Width.
 * @param height  Height.
 * @param dots    Its pixels, blue first.
 * @return The line, or -1.
 */
int hdMovieLine(const std::string& movie,int number,unsigned width,unsigned height,const void* dots);
/** The better picture of a line, see findHd(). Those of a group are there together or not at all. False when there is no such line. */
bool findHdLine(int line,float scale,HdPart& out);
/**
 * The file of a better picture, for those who read it themselves.
 * @param source  The file of the game.
 * @param part    The rectangle in it.
 * @param[out] width   Its width.
 * @param[out] height  Its height.
 * @param[out] mark    What hdMark() must say about the file of the game, or the picture is not for it.
 * @return Its path. Empty when there is none or it is not used.
 */
std::filesystem::path hdFile(const std::string& source,const HdRect& part,unsigned& width,unsigned& height,std::string& mark);

/** The device is reset or freed: forgets all textures. They are read again when needed. */
void dropHd();
/** Ends the thread. */
void closeHd();
/** Writes to the log what the cache has done. */
void hdTotals();
}
