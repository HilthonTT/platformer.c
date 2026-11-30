#ifndef PLATFORMER_RENDER_H
#define PLATFORMER_RENDER_H

#include "assets.h"
#include "game.h"

#include <raylib.h>

/* The visible part of the world, in world pixels. */
typedef struct {
  float x;
  float y;
  float width;
  float height;
} View;

/* Draws the parallax sky for theme. Call outside any camera transform. */
void render_background(const Assets *assets, Theme theme, View view,
                       float level_height);

/* Draws the level, its objects and the player. Call inside a camera whose
   target is the top-left of view. */
void render_world(const Assets *assets, const Game *game, View view, int skin,
                  float time);

/* Draws a see-through player at (x, y) with GHOST_ flags, for the ghost of
   the best run. Call inside the same camera as render_world. */
void render_ghost(const Assets *assets, float x, float y, unsigned flags,
                  int skin, float time);

/* The sprites used on the HUD and in menus. */
enum {
  SPRITE_HEART_FULL = 44,
  SPRITE_HEART_EMPTY = 46,
  SPRITE_COIN = 151,
  SPRITE_GEM = 67,
  SPRITE_KEY = 27,
  SPRITE_LOCK = 28,
  SPRITE_FLAG = 111,
};

/* The idle sprite of skin on the characters sheet. */
int render_skin_sprite(int skin);

#endif
