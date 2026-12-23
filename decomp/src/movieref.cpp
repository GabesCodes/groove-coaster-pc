/**
 * @file
 * Counted references to movies and text fields: MoviePtr of `anim.h` and TextFieldPtr of `common2d.h`.
 *
 * The compiler of the original made one function out of several with the same code. That is why HookRef and the other
 * references of the movie library share these addresses.
 */
#include <windows.h>
#include "common2d.h"

/**
 * Counts one more holder.
 * @param movie  A movie, or a text field cast to one. Not NULL.
 * @callers MoviePtr::operator=(), TextFieldPtr::operator=()
 */
// FUNCTION: GC471 0x00449800
static void Keep(Anim::Movie* movie)
{
    movie->AddRef();
}

/**
 * Counts one holder less, which can delete the object.
 * @param movie  A movie, or a text field cast to one. Not NULL.
 * @callers MoviePtr::Clear(), MoviePtr::operator=(), TextFieldPtr::operator=()
 */
// FUNCTION: GC471 0x00432d30
static void Drop(Anim::Movie* movie)
{
    movie->Release();
}

// FUNCTION: GC471 0x00432440 ??0MoviePtr@@QAE@XZ
MoviePtr::MoviePtr() throw() : movie(NULL)
{
}

// The same code as Ref(int).
// EXTERN: GC471 0x00432420 ??0MoviePtr@@QAE@H@Z
MoviePtr::MoviePtr(int none) : movie(NULL)
{
}

// FUNCTION: GC471 0x0040e420 ??0MoviePtr@@QAE@ABV0@@Z
MoviePtr::MoviePtr(const MoviePtr& other) : movie(NULL)
{
    if (other.movie != NULL) {
        if (other.movie != NULL) {
            Keep(other.movie);
        }
        movie = other.movie;
    } else {
        movie = NULL;
    }
}

// FUNCTION: GC471 0x004330a0
MoviePtr::~MoviePtr()
{
    if (movie != NULL) {
        Anim::Movie* old = movie;
        movie = NULL;
        Drop(old);
    }
}

// FUNCTION: GC471 0x0040cbe0 ??4MoviePtr@@QAEAAV0@ABV0@@Z
MoviePtr& MoviePtr::operator=(const MoviePtr& other)
{
    Anim::Movie* next = other.Get();
    if (next != NULL) {
        Keep(next);
    }
    if (movie != NULL) {
        Drop(movie);
    }
    movie = next;
    return *this;
}

// FUNCTION: GC471 0x0040cc30
MoviePtr& MoviePtr::Clear(int unused)
{
    if (movie != NULL) {
        Drop(movie);
    }
    movie = NULL;
    return *this;
}

// FUNCTION: GC471 0x004345e0 ??0TextFieldPtr@@QAE@PAVTextField@@@Z
TextFieldPtr::TextFieldPtr(TextField* newField) : field(newField)
{
    if (newField != NULL) {
        Keep((Anim::Movie*)newField);
    }
}

// FUNCTION: GC471 0x004497c0
TextFieldPtr& TextFieldPtr::operator=(TextField* newField)
{
    if (newField != NULL) {
        Keep((Anim::Movie*)newField);
    }
    if (field != NULL) {
        Drop((Anim::Movie*)field);
    }
    field = newField;
    return *this;
}
