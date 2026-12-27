/**
 * @file
 * HD pictures inside the movies of the menus, such as buttons, tabs and grades.
 *
 * The renderer of the movies belongs to the songs too, so nothing is changed in it. It draws through a device of ours, see
 * quietDevice(). When it is about to draw triangles with a picture of a movie, that picture is exchanged for the better one, if
 * there is one. Places, triangles, colors, masks and blending stay what the renderer has worked out, and the places in the
 * picture go from 0 to 1 whatever its size.
 *
 * Which texture is which picture is found out by having the renderer draw each picture once, without anything reaching the
 * graphics card. Whether the pack is about it is decided by the number and all pixels of the picture that the movie has now. So
 * what the PC edition has painted anew or added stays as it is.
 */
#pragma once
#include "../anim_movie.hpp"
#include "../flow/flow.hpp"
#include <string>
#include <wrl/client.h>
namespace pc {
/** The device for the renderer that draws the menus again. NULL without a device of the game. */
Microsoft::WRL::ComPtr<IDirect3DDevice9> movieDevice();
/**
 * A movie is drawn next.
 * @param renderer  The renderer, made with movieDevice().
 * @param movie     The movie. It keeps its recording.
 * @param name      Its name, such as `common_eng`.
 */
void movieBegins(anim::Renderer& renderer,anim::Movie& movie,const std::string& name);
/** It was drawn. */
void movieEnds();
/**
 * For tests, `hd.parade`: draws every picture that the pack has for a movie over the menu, so that also those are looked at that
 * the game hardly ever shows. A page of them at a time, in their own size on the game's screen.
 * @param renderer  The renderer, made with movieDevice().
 * @param movie     The movie. It keeps its recording.
 * @param name      Its name.
 * @param window    Size of the target.
 */
void movieParade(anim::Renderer& renderer,anim::Movie& movie,const std::string& name,SIZE window);
/** The renderer goes, and its textures with it. */
void dropMovies();
}
