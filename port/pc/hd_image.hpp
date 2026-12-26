/**
 * @file
 * Reads the PNG files of an HD pack and makes smaller levels of them. For the thread of `hd.cpp`; nothing here knows the
 * game or Direct3D.
 */
#pragma once
#include <cstdint>
#include <filesystem>
#include <span>
#include <vector>
namespace pc {
/** A picture in memory, blue first, with an alpha that the colors are not multiplied with. */
struct HdPixels {
    unsigned width=0,              ///< Width in pixels.
        height=0;                  ///< Height in pixels.
    std::vector<std::uint32_t> dots; ///< The pixels, row by row from the top.
    /** Bytes that it takes. */
    size_t bytes()const{return dots.size()*4;}
};
/** A rectangle in pixels. */
struct HdRect {
    int x=0,                       ///< Left edge.
        y=0,                       ///< Upper edge.
        width=0,                   ///< Width.
        height=0;                  ///< Height.
    /** The same rectangle. */
    bool operator==(const HdRect&)const=default;
};
/** Reads PNG files with the Windows Imaging Component. One for each thread that reads. */
class HdReader {
public:
    /** Gets ready. COM is started for the thread. */
    HdReader();
    /** Ends COM for the thread again. */
    ~HdReader();
    /** Cannot be copied. */
    HdReader(const HdReader&)=delete;
    /** Cannot be copied. */
    HdReader& operator=(const HdReader&)=delete;
    /**
     * Reads a file or a part of it. Throws `std::exception` when that is impossible.
     * @param file    The file.
     * @param width   Width that it must have.
     * @param height  Height that it must have.
     * @param part    What to read of it. All when empty.
     * @return The pixels.
     */
    HdPixels read(const std::filesystem::path& file,unsigned width,unsigned height,HdRect part={});
private:
    struct Tools;                  ///< The objects of Windows.
    Tools* tools;                  ///< Owned.
};
/** The largest width or height of a picture. */
constexpr unsigned kHdLargest=4096;
/**
 * Makes a picture half as large. Colors count by their alpha, so that what is invisible does not darken an edge.
 * @param from  The picture. An odd last row or column is left out.
 */
HdPixels halved(const HdPixels& from);
/**
 * Makes the levels of a texture.
 * @param picture  The largest one.
 * @param first    How many of the largest levels are left out.
 * @param all      False makes only one.
 * @return The levels, the largest first. Pixels that are invisible get the color of what is beside them, which counts as
 *         soon as the graphics card mixes neighbors.
 */
std::vector<HdPixels> levelsOf(HdPixels picture,int first,bool all);
/** CRC-32 as in PNG and ZIP files. `before` is that of the bytes before these. */
std::uint32_t crc32(std::span<const char> bytes,std::uint32_t before=0);
}
