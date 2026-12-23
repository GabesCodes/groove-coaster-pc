/**
 * @file
 * The reader of `reader.h`. Our program adds a limit for data that is cut short.
 */
#include "reader.h"
#include <new>
#include <stddef.h>

/** The data that is being read, or NULL. Belongs to whoever called OpenData(). */
// GLOBAL: GC471 0x007f1048
static const char* data_;
/** Next byte to read, counted from the start of #data_. */
// GLOBAL: GC471 0x007e1044
static int position;

/**
 * @def STOP_OUTSIDE(data, at, count, result)
 * Leaves the function if it would read outside of the limit set by `LimitData`. Empty in the matching build.
 * @param data    Data that is about to be read.
 * @param at      First byte.
 * @param count   Number of bytes.
 * @param result  What the function returns then. Nothing for a function without a result.
 */

#ifdef PORT_FILES
// Charts load on one thread while sprites may be read on another.
/** The data that has a limit, or NULL. */
static thread_local const char* limitFrom;
/** Its size in bytes. */
static thread_local int limitSize;
/** Something was read outside of it. */
static thread_local bool ended;

void LimitData(const char* data, int size)
{
    if (data && !limitFrom)
        ended = false;
    limitFrom = data;
    limitSize = size;
}

bool DataEnded()
{
    return ended;
}

/**
 * Whether bytes lie outside of the limit. Remembers it for `DataEnded`.
 * @param data   Data that is about to be read.
 * @param at     First byte.
 * @param count  Number of bytes.
 * @return False if all is well, and for data without a limit.
 */
static bool Outside(const char* data, int at, int count)
{
    if (!limitFrom || data != limitFrom || (at >= 0 && at <= limitSize - count))
        return false;
    ended = true;
    return true;
}
#define STOP_OUTSIDE(data, at, count, result) if (Outside(data, at, count)) return result
#else
#define STOP_OUTSIDE(data, at, count, result)
#endif

// FUNCTION: GC471 0x005d80f0
int DataPosition()
{
    return position;
}

// FUNCTION: GC471 0x005d8170
int PeekInt(const char* data, int at)
{
    STOP_OUTSIDE(data, at, 4, 0);
    return data[at] << 24 | (data[at + 1] << 16 & 0xFF0000) | (data[at + 2] << 8 & 0xFF00) | (data[at + 3] & 0xFF);
}

// FUNCTION: GC471 0x005d81c0
int PeekShort(const char* data, int at)
{
    STOP_OUTSIDE(data, at, 2, 0);
    return data[at] << 8 | (data[at + 1] & 0xFF);
}

// FUNCTION: GC471 0x005d81f0
void SkipData(int count)
{
    if (data_ != NULL)
        position += count;
}

// FUNCTION: GC471 0x005d8210
void SkipLongString()
{
    int length = PeekShort(data_, position);
    position += length + 2;
}

// FUNCTION: GC471 0x005d8250
void SkipString()
{
    STOP_OUTSIDE(data_, position, 1, );
    int length = (unsigned char)(data_[position] & 0xFF);
    position += length + 1;
}

// FUNCTION: GC471 0x005d8290
float ReadFloat()
{
    STOP_OUTSIDE(data_, position, 4, 0.0f);
    union { int bits; float number; } value;
    value.bits = 0;
    if (data_ != NULL) {
        value.bits = data_[position + 3] & 0xFF;
        value.bits |= data_[position + 2] << 8 & 0xFF00;
        value.bits |= data_[position + 1] << 16 & 0xFF0000;
        value.bits |= data_[position] << 24 & 0xFF000000;
        position += 4;
    }
    return value.number;
}

// FUNCTION: GC471 0x005d8330
int ReadInt()
{
    STOP_OUTSIDE(data_, position, 4, 0);
    int value = 0;
    if (data_ != NULL) {
        value = data_[position + 3] & 0xFF;
        value |= data_[position + 2] << 8 & 0xFF00;
        value |= data_[position + 1] << 16 & 0xFF0000;
        value |= data_[position] << 24 & 0xFF000000;
        position += 4;
    }
    return value;
}

// FUNCTION: GC471 0x005d83d0
short ReadShort()
{
    STOP_OUTSIDE(data_, position, 2, 0);
    int value = 0;
    if (data_ != NULL) {
        value = data_[position + 1] & 0xFF;
        value |= data_[position] << 8 & 0xFF00;
        position += 2;
    }
    return (short)value;
}

// FUNCTION: GC471 0x005d8430
unsigned char ReadByte()
{
    STOP_OUTSIDE(data_, position, 1, 0);
    unsigned char value = 0;
    if (data_ != NULL) {
        value = data_[position] & 0xFF;
        position += 1;
    }
    return value;
}

// FUNCTION: GC471 0x005d8470
char ReadChar()
{
    STOP_OUTSIDE(data_, position, 1, 0);
    char value = 0;
    if (data_ != NULL) {
        value = data_[position];
        position += 1;
    }
    return value;
}

// FUNCTION: GC471 0x005d84b0
void CloseData()
{
    data_ = NULL;
    position = -1;
}

// FUNCTION: GC471 0x005d84d0
void OpenData(const char* data, int at)
{
    data_ = data;
    position = at;
}

// FUNCTION: GC471 0x005d8f40
char* ReadString()
{
    char* textNo = NULL;
#ifdef PORT_FILES
    if (Outside(data_, position, 1) || Outside(data_, position, 1 + (unsigned char)data_[position])) {
        textNo = new char[1];
        textNo[0] = 0;
        return textNo;
    }
#endif
    int length = (unsigned char)(data_[position] & 0xFF);
    if (data_ != NULL) {
        textNo = new char[length + 1];
        CopyBytes(data_, position + 1, textNo, 0, length);
        textNo[length] = 0;
        position += length + 1;
    }
    return textNo;
}

// FUNCTION: GC471 0x005d9070
char* ReadName()
{
    return ReadString();
}
