#include "render.h"

#include "ghost.h"

#include <math.h>

static const float T = (float)TILE_SIZE;

/* How each theme looks: which sheet its ground comes from and where in it
   the pieces are, the sky, and its decorations and platforms. Terrain
   pieces are listed as {single column, left, middle, right}. */
typedef struct {
  Sheet terrain;
  int single[4];
  int top[4];
  int middle[4];
  int bottom[4];
  Sheet blocks;
  int block;
  /* First column of the background set and how many columns it has. */
  int sky_column;
  int sky_columns;
  Color sky_tint;
  Color water;
  Sheet decor_sheet;
  int decor[6];
  int decor_count;
  /* One-way platform: {single, left, middle, right}. */
  Sheet platform_sheet;
  int platform[4];
  /* Moving platform: {left, middle, right}. */
  Sheet mover_sheet;
  int mover[3];
} ThemeArt;

/* clang-format versions disagree on how to lay out braces in macros. */
// clang-format off
#define MAIN_TOP(row) {row + 0, row + 1, row + 2, row + 3}
#define DIRT_MIDDLE {120, 121, 122, 123}
#define DIRT_BOTTOM {140, 141, 142, 143}
#define WOOD_PLATFORM SHEET_TILES, {47, 48, 49, 50}
#define CLOUD_MOVER SHEET_TILES, {153, 154, 155}
#define WOOD_MOVER SHEET_TILES, {48, 49, 50}
// clang-format on

static const ThemeArt THEMES[THEME_COUNT] =
    {
        [THEME_GRASS] =
            {
                .terrain = SHEET_TILES,
                .single = MAIN_TOP(0),
                .top = MAIN_TOP(20),
                .middle = DIRT_MIDDLE,
                .bottom = DIRT_BOTTOM,
                .blocks = SHEET_BLOCKS_ROCK,
                .block = 3,
                .sky_column = 0,
                .sky_columns = 4,
                .sky_tint = {255, 255, 255, 255},
                .water = {255, 255, 255, 200},
                .decor_sheet = SHEET_TILES,
                .decor = {124, 125, 126, 128, 125, 124},
                .decor_count = 6,
                .platform_sheet = WOOD_PLATFORM,
                .mover_sheet = CLOUD_MOVER,
            },
        [THEME_SAND] =
            {
                .terrain = SHEET_TILES,
                .single = MAIN_TOP(40),
                .top = MAIN_TOP(60),
                .middle = DIRT_MIDDLE,
                .bottom = DIRT_BOTTOM,
                .blocks = SHEET_BLOCKS_SAND,
                .block = 3,
                .sky_column = 4,
                .sky_columns = 2,
                .sky_tint = {255, 255, 255, 255},
                .water = {255, 255, 255, 200},
                .decor_sheet = SHEET_TILES,
                .decor = {127, 124, 127, 129},
                .decor_count = 4,
                .platform_sheet = WOOD_PLATFORM,
                .mover_sheet = WOOD_MOVER,
            },
        [THEME_SNOW] =
            {
                .terrain = SHEET_TILES,
                .single = MAIN_TOP(80),
                .top = MAIN_TOP(100),
                .middle = DIRT_MIDDLE,
                .bottom = DIRT_BOTTOM,
                .blocks = SHEET_BLOCKS_MARBLE,
                .block = 3,
                .sky_column = 0,
                .sky_columns = 4,
                .sky_tint = {214, 228, 255, 255},
                .water = {230, 240, 255, 200},
                .decor_sheet = SHEET_TILES,
                .decor = {145, 126, 144, 126},
                .decor_count = 4,
                .platform_sheet = WOOD_PLATFORM,
                .mover_sheet = CLOUD_MOVER,
            },
        [THEME_FARM] =
            {
                .terrain = SHEET_FARM,
                .single = {0, 1, 2, 3},
                .top = {16, 17, 18, 19},
                .middle = {32, 33, 34, 35},
                .bottom = {48, 49, 50, 51},
                .blocks = SHEET_BLOCKS_SAND,
                .block = 4,
                .sky_column = 6,
                .sky_columns = 2,
                .sky_tint = {255, 255, 255, 255},
                .water = {255, 255, 255, 200},
                .decor_sheet = SHEET_FARM,
                .decor = {4, 20, 56, 57, 58, 5},
                .decor_count = 6,
                .platform_sheet = WOOD_PLATFORM,
                .mover_sheet = WOOD_MOVER,
            },
        [THEME_CANDY] =
            {
                .terrain = SHEET_FOOD,
                .single = {4, 5, 6, 7},
                .top = {20, 21, 22, 23},
                .middle = {36, 37, 38, 39},
                .bottom = {52, 53, 54, 55},
                .blocks = SHEET_BLOCKS_MARBLE,
                .block = 5,
                .sky_column = 4,
                .sky_columns = 2,
                .sky_tint = {255, 200, 230, 255},
                .water = {255, 255, 255, 200},
                .decor_sheet = SHEET_FOOD,
                .decor = {8, 9, 107, 108, 80, 13},
                .decor_count = 6,
                .platform_sheet = WOOD_PLATFORM,
                .mover_sheet = CLOUD_MOVER,
            },
        [THEME_FACTORY] =
            {
                .terrain = SHEET_INDUSTRIAL,
                .single = {0, 1, 2, 3},
                .top = {16, 17, 18, 19},
                .middle = {32, 33, 34, 35},
                .bottom = {48, 49, 50, 51},
                .blocks = SHEET_BLOCKS_STONE,
                .block = 3,
                .sky_column = 0,
                .sky_columns = 4,
                .sky_tint = {190, 196, 214, 255},
                .water = {200, 255, 200, 200},
                .decor_sheet = SHEET_INDUSTRIAL,
                .decor = {9, 10, 42, 64, 65, 25},
                .decor_count = 6,
                .platform_sheet = SHEET_INDUSTRIAL,
                .platform = {25, 87, 88, 90},
                .mover_sheet = SHEET_INDUSTRIAL,
                .mover = {87, 88, 90},
            },
        [THEME_CASTLE] =
            {
                .terrain = SHEET_BLOCKS_STONE,
                .single = {3, 3, 3, 3},
                .top = {3, 27, 28, 29},
                .middle = {3, 36, 37, 38},
                .bottom = {3, 45, 46, 47},
                .blocks = SHEET_BLOCKS_STONE,
                .block = 5,
                .sky_column = 6,
                .sky_columns = 2,
                .sky_tint = {170, 190, 200, 255},
                .water = {255, 255, 255, 200},
                .decor_sheet = SHEET_TILES,
                .decor = {128, 26, 125, 6},
                .decor_count = 4,
                .platform_sheet = WOOD_PLATFORM,
                .mover_sheet = WOOD_MOVER,
            },
};

/* Character sheet: the first sprite of each astronaut; the next one is its
   walking frame. */
static const int SKINS[] = {0, 2, 4, 6, 9};

enum {
  SPRITE_COIN_EDGE = 152,
  SPRITE_SPIKES = 68,
  SPRITE_LADDER = 71,
  SPRITE_LADDER_TOP = 51,
  SPRITE_BOX = 10,
  SPRITE_BOX_EMPTY = 6,
  SPRITE_WATER_TOP = 33,
  SPRITE_WATER = 73,
  SPRITE_SPRING = 108,
  SPRITE_SPRING_PRESSED = 107,
  SPRITE_POLE = 131,
  SPRITE_DOOR_TOP = 130,
  SPRITE_DOOR = 150,
  CHAR_WALKER = 18,
  CHAR_WALKER_FLAT = 20,
  CHAR_SPIKY = 15,
  CHAR_BAT = 24,
  CHAR_SAW = 8,
};

static const int FOOD[] = {13, 14, 15, 8, 9, 88, 91, 105, 107, 25};

int render_skin_sprite(int skin) {
  int count = (int)(sizeof(SKINS) / sizeof(SKINS[0]));
  return SKINS[skin >= 0 && skin < count ? skin : 0];
}

/* A stable pseudo-random number for a tile, for picking variants. */
static unsigned hash(int x, int y) {
  unsigned h = (unsigned)x * 73856093u ^ (unsigned)y * 19349663u;
  h ^= h >> 13;
  h *= 0x5bd1e995u;
  return h ^ (h >> 15);
}

static const ThemeArt *art_for(Theme theme) {
  return &THEMES[theme >= 0 && theme < THEME_COUNT ? theme : THEME_GRASS];
}

void render_background(const Assets *assets, Theme theme, View view,
                       float level_height) {
  const ThemeArt *art = art_for(theme);
  const float size = (float)assets_tile_size(SHEET_BACKGROUNDS);
  const int columns = art->sky_columns;

  /* Far away, so it moves slowly. Rising through a tall level lowers the
     horizon. */
  float horizon = floorf(view.height * 0.5f +
                         (level_height - view.height - view.y) * 0.15f);
  float period = size * (float)columns;
  float shift = fmodf(view.x * 0.3f, period);
  /* A level narrower than the view is centred with a negative view.x. */
  if (shift < 0) {
    shift += period;
  }
  int across = (int)(view.width / size) + columns + 2;

  for (int i = 0; i < across; i++) {
    float x = floorf((float)i * size - shift);
    int column = art->sky_column + i % columns;

    for (float y = horizon - size; y > -size; y -= size) {
      assets_draw(assets, SHEET_BACKGROUNDS, column, x, y, false,
                  art->sky_tint);
    }
    assets_draw(assets, SHEET_BACKGROUNDS, 8 + column, x, horizon, false,
                art->sky_tint);
    for (float y = horizon + size; y < view.height; y += size) {
      assets_draw(assets, SHEET_BACKGROUNDS, 16 + column, x, y, false,
                  art->sky_tint);
    }
  }
}

static bool is_ground(const Game *game, int x, int y) {
  if (x < 0 || x >= game->level.width || y >= game->level.height) {
    return true;
  }
  return game_tile(game, x, y) == TILE_GROUND;
}

static int terrain_sprite(const ThemeArt *art, const Game *game, int x, int y) {
  bool up = y > 0 && is_ground(game, x, y - 1);
  bool down = is_ground(game, x, y + 1);
  bool left = is_ground(game, x - 1, y);
  bool right = is_ground(game, x + 1, y);

  int column = 2;
  if (!left && !right) {
    column = 0;
  } else if (!left) {
    column = 1;
  } else if (!right) {
    column = 3;
  }

  if (!up && !down) {
    return art->single[column];
  }
  if (!up) {
    return art->top[column];
  }
  if (!down) {
    return art->bottom[column];
  }
  return art->middle[column];
}

static int platform_sprite(const ThemeArt *art, const Game *game, int x,
                           int y) {
  bool left = game_tile(game, x - 1, y) == TILE_PLATFORM;
  bool right = game_tile(game, x + 1, y) == TILE_PLATFORM;
  if (!left && !right) {
    return art->platform[0];
  }
  if (!left) {
    return art->platform[1];
  }
  if (!right) {
    return art->platform[3];
  }
  return art->platform[2];
}

static void draw_tile(const Assets *assets, const ThemeArt *art,
                      const Game *game, int x, int y) {
  float px = (float)x * T;
  float py = (float)y * T;

  switch (game_tile(game, x, y)) {
  case TILE_GROUND:
    assets_draw(assets, art->terrain, terrain_sprite(art, game, x, y), px, py,
                false, WHITE);
    break;
  case TILE_BLOCK:
    assets_draw(assets, art->blocks, art->block, px, py, false, WHITE);
    break;
  case TILE_PLATFORM:
    assets_draw(assets, art->platform_sheet, platform_sprite(art, game, x, y),
                px, py, false, WHITE);
    break;
  case TILE_LADDER:
    assets_draw(assets, SHEET_TILES,
                game_tile(game, x, y - 1) == TILE_LADDER ? SPRITE_LADDER
                                                         : SPRITE_LADDER_TOP,
                px, py, false, WHITE);
    break;
  case TILE_SPIKES:
    assets_draw(assets, SHEET_TILES, SPRITE_SPIKES, px, py, false, WHITE);
    break;
  case TILE_BOX:
    assets_draw(assets, SHEET_TILES, SPRITE_BOX, px, py, false, WHITE);
    break;
  case TILE_BOX_EMPTY:
    assets_draw(assets, SHEET_TILES, SPRITE_BOX_EMPTY, px, py, false, WHITE);
    break;
  case TILE_LOCK:
    assets_draw(assets, SHEET_TILES, SPRITE_LOCK, px, py, false, WHITE);
    break;
  case TILE_EMPTY:
  case TILE_WATER:
  case TILE_STOP:
    break;
  }
}

static void draw_water(const Assets *assets, const ThemeArt *art,
                       const Game *game, int x, int y, float time) {
  if (game_tile(game, x, y) != TILE_WATER) {
    return;
  }

  float px = (float)x * T;
  float py = (float)y * T;
  if (game_tile(game, x, y - 1) == TILE_WATER) {
    assets_draw(assets, SHEET_TILES, SPRITE_WATER, px, py, false, art->water);
  } else {
    float bob = floorf(sinf(time * 2.0f + (float)x) * 1.0f);
    assets_draw(assets, SHEET_TILES, SPRITE_WATER_TOP, px, py + bob, false,
                art->water);
  }
}

/* Draws a 24 pixel character sprite standing on the bottom of the box
   (x, y, w, h), centred. */
static void draw_character(const Assets *assets, int sprite, float x, float y,
                           float w, float h, bool flip, float sx, float sy,
                           Color tint) {
  float size = (float)assets_tile_size(SHEET_CHARACTERS);
  float left = x + w / 2 - size / 2;
  float top = y + h - size;
  if (sx == 1.0f && sy == 1.0f) {
    assets_draw(assets, SHEET_CHARACTERS, sprite, left, top, flip, tint);
  } else {
    assets_draw_scaled(assets, SHEET_CHARACTERS, sprite, left, top, flip, sx,
                       sy, tint);
  }
}

static void draw_spinning(const Assets *assets, Sheet sheet, int sprite,
                          float cx, float cy, float angle) {
  float size = (float)assets_tile_size(sheet);
  int columns = (int)((float)assets->sheets[sheet].width / size);
  Rectangle src = {(float)(sprite % columns) * size,
                   (float)(sprite / columns) * size, size, size};
  Rectangle dest = {floorf(cx), floorf(cy), size, size};
  DrawTexturePro(assets->sheets[sheet], src, dest,
                 (Vector2){size / 2, size / 2}, angle, WHITE);
}

static int frame(float time, float rate, int count) {
  return (int)(time * rate) % count;
}

static void draw_entity(const Assets *assets, const ThemeArt *art,
                        const Entity *e, float time) {
  float bob = floorf(sinf(time * 3.0f + (float)e->tx) * 1.5f);
  float tx = (float)e->tx * T;
  float ty = (float)e->ty * T;

  switch (e->type) {
  case ENT_COIN:
    assets_draw(assets, SHEET_TILES,
                frame(time + (float)e->tx * 0.1f, 5, 4) == 3 ? SPRITE_COIN_EDGE
                                                             : SPRITE_COIN,
                tx, ty + bob, false, WHITE);
    break;
  case ENT_GEM:
    assets_draw(assets, SHEET_TILES, SPRITE_GEM, tx, ty + bob, false, WHITE);
    break;
  case ENT_HEART:
    assets_draw(assets, SHEET_TILES, SPRITE_HEART_FULL, tx, ty + bob, false,
                WHITE);
    break;
  case ENT_KEY:
    assets_draw(assets, SHEET_TILES, SPRITE_KEY, tx, ty + bob, false, WHITE);
    break;
  case ENT_FOOD: {
    int count = (int)(sizeof(FOOD) / sizeof(FOOD[0]));
    assets_draw(assets, SHEET_FOOD, FOOD[hash(e->tx, e->ty) % (unsigned)count],
                tx, ty + bob, false, WHITE);
    break;
  }
  case ENT_SPRING:
    assets_draw(assets, SHEET_TILES,
                e->timer > 0 ? SPRITE_SPRING_PRESSED : SPRITE_SPRING, tx, ty,
                false, WHITE);
    break;
  case ENT_CHECKPOINT: {
    bool active = e->index != 0;
    Color tint = active ? WHITE : (Color){140, 140, 150, 255};
    assets_draw(assets, SHEET_TILES, SPRITE_POLE, tx, ty, false, tint);
    assets_draw(assets, SHEET_TILES,
                SPRITE_FLAG + (active ? frame(time, 4, 2) : 0), tx, ty - T,
                false, tint);
    break;
  }
  case ENT_DOOR:
    assets_draw(assets, SHEET_TILES, SPRITE_DOOR_TOP, tx, ty - T, false, WHITE);
    assets_draw(assets, SHEET_TILES, SPRITE_DOOR, tx, ty, false, WHITE);
    break;
  case ENT_WALKER:
    if (e->dying) {
      draw_character(assets, CHAR_WALKER_FLAT, e->x, e->y, e->w, e->h,
                     e->dir > 0, 1.2f, 0.5f, WHITE);
    } else {
      draw_character(assets, CHAR_WALKER + frame(e->t, 5, 2), e->x, e->y, e->w,
                     e->h, e->dir > 0, 1, 1, WHITE);
    }
    break;
  case ENT_SPIKY:
    draw_character(assets, CHAR_SPIKY + frame(e->t, 4, 2), e->x, e->y, e->w,
                   e->h, e->dir > 0, 1, 1, WHITE);
    break;
  case ENT_BAT: {
    static const int FLAP[] = {0, 1, 2, 1};
    int sprite = CHAR_BAT + FLAP[frame(e->t, 10, 4)];
    if (e->dying) {
      draw_character(assets, sprite, e->x, e->y + 4, e->w, e->h, e->dir > 0,
                     1.2f, 0.5f, WHITE);
    } else {
      draw_character(assets, sprite, e->x, e->y + 4, e->w, e->h, e->dir > 0, 1,
                     1, WHITE);
    }
    break;
  }
  case ENT_SAW:
    draw_spinning(assets, SHEET_CHARACTERS, CHAR_SAW, e->x + e->w / 2,
                  e->y + e->h / 2, e->t * 360.0f);
    break;
  case ENT_PLATFORM_H:
  case ENT_PLATFORM_V:
    for (int i = 0; i < 3; i++) {
      assets_draw(assets, art->mover_sheet, art->mover[i], e->x + (float)i * T,
                  e->y, false, WHITE);
    }
    break;
  case ENT_DECOR:
    assets_draw(assets, art->decor_sheet,
                art->decor[hash(e->tx, e->ty) % (unsigned)art->decor_count], tx,
                ty, false, WHITE);
    break;
  }
}

static void draw_player(const Assets *assets, const Game *game, int skin,
                        float time) {
  const Player *p = &game->player;
  int base = render_skin_sprite(skin);
  float w = (float)PLAYER_WIDTH;
  float h = (float)PLAYER_HEIGHT;
  bool flip = p->facing < 0;

  if (game->status == GAME_DEAD || game->status == GAME_OVER) {
    float size = (float)assets_tile_size(SHEET_CHARACTERS);
    Rectangle src = {(float)(base % 9) * size, (float)(base / 9) * size, size,
                     -size};
    Rectangle dest = {floorf(p->x + w / 2 - size / 2), floorf(p->y + h - size),
                      size, size};
    DrawTexturePro(assets->sheets[SHEET_CHARACTERS], src, dest, (Vector2){0, 0},
                   0, WHITE);
    return;
  }

  /* Blink while invulnerable after a hit. */
  if (p->invulnerable > 0 && frame(time, 14, 2) == 0) {
    return;
  }

  int sprite = base;
  float sx = 1;
  float sy = 1;
  if (p->climbing) {
    flip = frame(p->y * 0.06f, 1, 2) == 0;
    sprite = base + 1;
  } else if (!p->on_ground) {
    sprite = base + 1;
    if (p->vy < -150.0f) {
      sx = 0.9f;
      sy = 1.1f;
    }
  } else if (p->walk_time > 0) {
    sprite = base + frame(p->walk_time, 8, 2);
  }

  draw_character(assets, sprite, p->x, p->y + 1, w, h, flip, sx, sy, WHITE);
}

static bool in_view(View view, float x, float y, float w, float h) {
  const float margin = 2 * T;
  return x + w > view.x - margin && x < view.x + view.width + margin &&
         y + h > view.y - margin && y < view.y + view.height + margin;
}

void render_ghost(const Assets *assets, float x, float y, unsigned flags,
                  int skin, float time) {
  int base = render_skin_sprite(skin);
  int sprite = base;
  bool flip = (flags & GHOST_LEFT) != 0;
  if ((flags & (GHOST_AIRBORNE | GHOST_CLIMBING)) != 0) {
    sprite = base + 1;
  } else if ((flags & GHOST_WALKING) != 0) {
    sprite = base + frame(time, 8, 2);
  }
  draw_character(assets, sprite, x, y + 1, (float)PLAYER_WIDTH,
                 (float)PLAYER_HEIGHT, flip, 1, 1, (Color){200, 230, 255, 110});
}

void render_world(const Assets *assets, const Game *game, View view, int skin,
                  float time) {
  const ThemeArt *art = art_for(game->level.theme);
  int x0 = (int)floorf(view.x / T) - 1;
  int x1 = (int)floorf((view.x + view.width) / T) + 1;
  int y0 = (int)floorf(view.y / T) - 1;
  int y1 = (int)floorf((view.y + view.height) / T) + 1;

  for (int i = 0; i < game->entity_count; i++) {
    const Entity *e = &game->entities[i];
    if (e->type == ENT_DECOR && in_view(view, e->x, e->y, e->w, e->h)) {
      draw_entity(assets, art, e, time);
    }
  }

  for (int y = y0; y <= y1; y++) {
    for (int x = x0; x <= x1; x++) {
      if (x >= 0 && x < game->level.width && y >= 0 && y < game->level.height) {
        draw_tile(assets, art, game, x, y);
      }
    }
  }

  for (int i = 0; i < game->entity_count; i++) {
    const Entity *e = &game->entities[i];
    if (e->alive && e->type != ENT_DECOR &&
        in_view(view, e->x, e->y - T, e->w, e->h + T)) {
      draw_entity(assets, art, e, time);
    }
  }

  /* A level still being drawn in the editor may have no start yet. */
  if (game->level.start_x >= 0) {
    draw_player(assets, game, skin, time);
  }

  for (int y = y0; y <= y1; y++) {
    for (int x = x0; x <= x1; x++) {
      draw_water(assets, art, game, x, y, time);
    }
  }
}
