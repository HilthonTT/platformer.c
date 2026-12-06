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
  SPRITE_HEART_HALF = 45,
  SPRITE_HEART_EMPTY = 46,
  SPRITE_COIN = 151,
  SPRITE_GEM = 67,
  SPRITE_KEY = 27,
  SPRITE_LOCK = 28,
  SPRITE_FLAG = 111,
};

/* Speech-bubble emotes: their places on the emotes sheet. */
typedef enum {
  EMOTE_NONE = 0,
  EMOTE_DOTS = 3,
  EMOTE_HEART = 5,
  EMOTE_EXCLAIMS = 7,
  EMOTE_EXCLAIM = 8,
  EMOTE_QUESTION = 9,
  EMOTE_SLEEP = 10,
  EMOTE_SLEEPS = 11,
  EMOTE_HAPPY = 13,
  EMOTE_SAD = 14,
  EMOTE_ANGRY = 15,
  EMOTE_ALERT = 16,
  EMOTE_STAR = 17,
  EMOTE_STARS = 18,
  EMOTE_MUSIC = 19,
  EMOTE_ANGER = 22,
  EMOTE_CASH = 23,
  EMOTE_SWIRL = 24,
  EMOTE_CROSS = 25,
  EMOTE_CIRCLE = 26,
  EMOTE_IDEA = 27,
  EMOTE_LAUGH = 28,
} Emote;

/* Draws emote in a bubble whose tail points down at (cx, bottom). age is
   seconds since it appeared, for a pop as it does. */
void render_emote(const Assets *assets, Emote emote, float cx, float bottom,
                  float age, float time);

/* The idle sprite of skin on the characters sheet. */
int render_skin_sprite(int skin);

/* Draws text in the pixel digits of the tiles sheet: digits, 'x', '.',
   '%', ':' and spaces, from its top-left at (x, y). large picks the bigger
   digits. Returns the width drawn. */
float render_number(const Assets *assets, const char *text, float x, float y,
                    bool large, float scale, Color tint);

float render_number_width(const char *text, bool large, float scale);

/* Back-layer stamps, the props of several tiles each theme has: how many
   theme has, the character that places stamp i, a stamp's name (NULL if
   c places none in theme), and its picture fitted in a size-pixel square
   at (x, y). */
int render_stamp_count(Theme theme);
char render_stamp_key(int i);
const char *render_stamp_name(Theme theme, char c);
void render_stamp_icon(const Assets *assets, Theme theme, char c, float x,
                       float y, float size);

/* Draws the picture of a piece that has no plain sprite (a turret, red
   walker, ghost, pumpkin, flame jet, icicle, switch block, fake wall,
   secret exit, the boss, a diver bird, fish, wall crawler, snowball or
   mimic), for the editor: scale
   times its size, the middle of its bottom edge at (cx, bottom). Returns
   false, drawing nothing, for any other character. */
bool render_piece_icon(const Assets *assets, char c, float cx, float bottom,
                       float scale, unsigned char alpha);

#endif
