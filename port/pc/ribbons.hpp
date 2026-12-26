/**
 * @file
 * The bands, ribbons and lines of the wide menus, in the colors of the PC edition's own pages (`theme.hpp`).
 *
 * Lengths are units, see `layout.hpp`. Everything is drawn on the target that is set.
 */
#pragma once
#include "../flow/flow.hpp"
#include <vector>
namespace pc {
/** Draws shapes without a picture. */
class Ribbons {
    IDirect3DDevice9* d;           ///< The device.
    float unit;                    ///< Pixels for a unit.
public:
    /** A point with a color. */
    struct Point {
        float x,                   ///< To the right.
            y;                     ///< Down.
        unsigned color;            ///< ARGB.
    };
    /** Begins to draw. Sets the states of the device. */
    Ribbons(IDirect3DDevice9* device,float pixels);
    /** A rectangle whose color changes from its upper to its lower edge. */
    void band(float x,float y,float w,float h,unsigned above,unsigned below)const;
    /** The same from the left to the right. */
    void across(float x,float y,float w,float h,unsigned left,unsigned right)const;
    /** A shape without dents, as a fan around its first point. */
    void shape(const std::vector<Point>& points)const;
    /** A line of a thickness through points. */
    void line(const std::vector<Point>& points,float thickness,bool closed=false)const;
    /** The line with a point at each end that marks the focus, with its glow. `alpha` is 0 to 1. Dark for white letters. */
    void focus(float x,float middle,float w,float h,float alpha=1,bool dark=false)const;
    /** Fine circles around a middle, like those of the PC edition's pages. */
    void orbit(float x,float y,float size,float alpha=1)const;
    /**
     * What is beside a page of the PC edition: its header, colors and footer go on from its edges, see `backdrop()` in
     * `theme.cpp`.
     * @param from  Where the page begins.
     * @param to    Where it ends.
     * @param wide  Width of the window.
     */
    void page(float from,float to,float wide)const;
    /** The stripes of a header, across the whole width. */
    void header(float width,float height,float alpha)const;
    /** The band of a footer, from `top` to the lower edge. */
    void footer(float width,float top,float alpha)const;
};
}
