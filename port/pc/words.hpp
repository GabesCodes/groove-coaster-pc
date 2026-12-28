/**
 * @file
 * Small texts that are drawn over a running song in every frame, for practice. Each letter becomes a small picture once and is only moved
 * from then on, so a number that changes costs nothing.
 */
#pragma once
#include "paint.hpp"
namespace pc {
/**
 * Draws a word. Between `flow::beginFrame()` and `flow::endFrame()`.
 * @param text    The word. Its picture is kept, so it should not be one of many.
 * @param x       Its left end, middle or right end.
 * @param middle  Its middle downwards.
 * @param size    Height of the letters in pixels.
 * @param color   Its color.
 * @param side    What `x` means.
 * @param alpha   0 invisible to 1 solid.
 */
void showWord(const std::wstring& text,float x,float middle,float size,unsigned color,Side side=SIDE_LEFT,float alpha=1);
/** Draws a number letter by letter, all of them as wide as a digit. The parameters are those of showWord(). */
void showNumber(const std::wstring& text,float x,float middle,float size,unsigned color,Side side=SIDE_LEFT);
/** Minutes and seconds, such as `1:05`. */
std::wstring clockText(float ms);
}
