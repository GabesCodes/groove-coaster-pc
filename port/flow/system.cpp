/**
 * @file
 * Bodies of small engine classes that single files of the game declare for themselves.
 */
#include "flow.hpp"
#include "../../decomp/src/common2d.h"

/** An entry of the draw queue that draws a text. The same as in `text.cpp` of the game. */
struct TextCall {
    /** Holds no text. */
    TextCall();
    /** Does nothing. */
    ~TextCall();
    void* text;                    ///< The text, or NULL.
    int unknown04;                 ///< Unknown. The game never sets it.
};
TextCall::TextCall():text(nullptr),unknown04(0){}
TextCall::~TextCall(){}
/** A vector with more operators. The same as in `common3d.cpp` of the game. */
struct MovingPoint {
    /** The vector as an array of numbers. */
    operator float*();
};
MovingPoint::operator float*(){return reinterpret_cast<float*>(this);}
#include "../../decomp/src/setup.h"
