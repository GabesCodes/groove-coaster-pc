/**
 * @file
 * Reads numbers and texts from the game's binary files: charts, models, motions, sprites and the lists in `data/boot`.
 *
 * All numbers are big-endian. There are two ways:
 *
 * - PeekInt() and PeekShort() read at a given place.
 * - OpenData(), the `Read...` and `Skip...` functions and CloseData() go through the data from front to back. There is
 *   only one position for the whole program, as in the original, so only one file can be read at a time.
 *
 * Nothing looks for the end of the data in the original. In our program charts have a limit, see `LimitData`.
 */
#pragma once

#ifdef PORT_FILES
/**
 * Sets a limit for reading, only in our program. The original reads on behind the end of a chart that is cut short.
 *
 * Until the next call, reading outside of this data gives 0 and does not move the position. Other data is not
 * limited. Counts for the calling thread only.
 * @param data  The data that is limited. NULL ends the limit.
 * @param size  Its size in bytes.
 */
void LimitData(const char* data, int size);
/** Whether something was read outside of the limit, since the first `LimitData` after a pause. Only in our program. */
bool DataEnded();
#endif
/**
 * Reads 4 bytes. Independent of OpenData().
 * @param data  The data. NULL crashes.
 * @param at    Place in it, in bytes.
 * @return The number, with sign.
 * @callers StageData::Load(), LoadPages(), ResourceBoostTextureDat::Loaded(), SpriteManager::DataOffset()
 */
int PeekInt(const char* data, int at);
/**
 * Reads 2 bytes. Independent of OpenData().
 * @param data  The data. NULL crashes.
 * @param at    Place in it, in bytes.
 * @return The number, with sign: -32768 to 32767. Sprites cut the sign off themselves.
 * @callers The functions of Sprite, SpriteManager::DataOffset(), SpritePage::Load(), LoadPages(), SkipLongString()
 */
int PeekShort(const char* data, int at);
/**
 * Begins reading data from front to back. Forgets what was open before.
 * @param data  The data. Not copied. With NULL most `Read...` functions give 0.
 * @param at    Where to begin, in bytes.
 * @callers StageData::Load(), Model::Parse(), Motion::Parse(), CTuneGameParamManager::Load()
 */
void OpenData(const char* data, int at);
/** Forgets the data and sets the position to -1. Frees nothing. */
void CloseData();
/** The position in the open data, in bytes from its start. -1 after CloseData(). Used by StageData::Load(). */
int DataPosition();
/**
 * Moves the position on. Does nothing when no data is open.
 * @param count  Bytes to leave out.
 */
void SkipData(int count);
/** Leaves out a text whose length is stored in 2 bytes. Only the start of a chart has such texts, four of them. */
void SkipLongString();
/** Leaves out a text whose length is stored in 1 byte. */
void SkipString();
/** Reads a 4-byte floating point number. 0 when no data is open. */
float ReadFloat();
/** Reads a 4-byte number with sign. 0 when no data is open. */
int ReadInt();
/** Reads a 2-byte number with sign. 0 when no data is open. */
short ReadShort();
/** Reads a byte as 0 to 255. 0 when no data is open. */
unsigned char ReadByte();
/** Reads a byte as -128 to 127. 0 when no data is open. */
char ReadChar();
/** Same as ReadString(). Charts, models and motions use this one, the lists in `data/boot` the other. */
char* ReadName();
/**
 * Reads a text: one byte with its length, then that many bytes.
 * @return A copy with a zero at the end, made with `new[]`. The caller frees it. An empty text is a copy too, not NULL.
 * @callers ReadName(), CTuneGameParamManager::Load()
 * @quirk Reads the length before it looks whether data is open. So without data it crashes instead of giving NULL.
 */
char* ReadString();
/**
 * Copies bytes, like `memcpy`.
 * @param from    Where to read.
 * @param fromAt  First byte in `from`.
 * @param to      Where to write.
 * @param toAt    First byte in `to`.
 * @param count   Number of bytes.
 * @callers ReadString()
 */
// EXTERN: GC471 0x0043c750
void CopyBytes(const char* from, int fromAt, char* to, int toAt, int count);
