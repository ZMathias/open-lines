#pragma once

#include <SDL3/SDL.h>

#include "assets.h"
#include "game_view.h"

namespace Backdrop {

/// Re-composes the Blue Star backdrop (gradient, board bezel, and 9-slice
/// score/time/preview plates) for non-Baked responsive views.
void draw(SDL_Renderer* renderer, const Assets& assets, const GameView& view, bool timeBased);

/// Draws a 9-slice sprite from `tex` using `border` pixels (in source texture
/// units) around each edge.
void drawNineSlice(SDL_Renderer* renderer, SDL_Texture* tex,
                   const SDL_FRect& src, const SDL_FRect& dst,
                   float borderL, float borderT, float borderR, float borderB);

} // namespace Backdrop
