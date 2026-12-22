#include "game.h"

#include <math.h>
#include <string.h>

/* Movement tuning, in pixels and seconds. A jump rises about 3.4 tiles and
   clears gaps of about 4 tiles. */
static const float RUN_SPEED = 105.0f;
static const float GROUND_ACCEL = 1000.0f;
static const float AIR_ACCEL = 700.0f;
static const float GROUND_FRICTION = 1100.0f;
static const float AIR_FRICTION = 350.0f;
static const float GRAVITY = 950.0f;
static const float JUMP_SPEED = 340.0f;
static const float JUMP_CUT = 0.45f;
static const float MAX_FALL = 400.0f;
/* A rising player whose head clips a corner by up to this much is moved
   round it. */
static const float CORNER_SLIP = 4.0f;
static const float COYOTE_TIME = 0.1f;
static const float JUMP_BUFFER = 0.12f;
static const float SPRING_SPEED = 540.0f;
static const float STOMP_BOUNCE = 240.0f;
static const float STOMP_BOUNCE_HELD = 340.0f;
static const float CLIMB_SPEED = 75.0f;
static const float WATER_GRAVITY = 0.3f;
static const float WATER_MAX_FALL = 70.0f;
static const float WATER_SPEED = 0.6f;
static const float SWIM_STROKE = 170.0f;
static const float SWIM_LEAP = 300.0f;
static const float HURT_TIME = 1.5f;
static const float RESPAWN_SAFE_TIME = 1.0f;
static const float DYING_TIME = 0.4f;
static const float WALL_SLIDE_SPEED = 65.0f;
static const float WALL_JUMP_X = 135.0f;
static const float WALL_JUMP_Y = 315.0f;
static const float WALL_LOCK = 0.14f;
static const float WALL_COYOTE = 0.09f;
/* How fast a landing's squash springs back, per second. */
static const float SQUASH_RECOVER = 7.0f;

static const float WALKER_SPEED = 30.0f;
static const float SPIKY_SPEED = 22.0f;
static const float BAT_SPEED = 40.0f;
static const float BAT_RANGE = 3.0f * (float)TILE_SIZE;
static const float SAW_SPEED = 45.0f;
static const float SAW_RANGE = 5.0f * (float)TILE_SIZE;
static const float PLATFORM_SPEED = 40.0f;
static const float BIG_WALKER_SPEED = 24.0f;
static const float BIG_WALKER_ANGRY_SPEED = 46.0f;
static const float HOPPER_SPEED = 55.0f;
static const float HOPPER_JUMP = 250.0f;
static const float HOPPER_REST = 0.7f;
static const float CRUSHER_FALL = 520.0f;
static const float CRUSHER_RISE = 35.0f;
static const float CRUSHER_WAIT = 0.9f;
static const float CRUSHER_SIGHT = 9.0f * (float)TILE_SIZE;
static const float LEVER_TIME = 0.18f;
/* A turret fires at a player within this far along its row, after glowing
   for GAME_TURRET_WARN seconds, then waits TURRET_RELOAD. */
static const float TURRET_RANGE = 10.0f * (float)TILE_SIZE;
static const float TURRET_ROW = 1.5f * (float)TILE_SIZE;
static const float TURRET_RELOAD = 2.0f;
/* Slower than the player runs, so a shot can be outrun or jumped. */
static const float SHOT_SPEED = 80.0f;
static const float SHOT_RANGE = 16.0f * (float)TILE_SIZE;
static const int SHOT_SIZE = 8;
/* A red walker strolls like a walker and charges a player it sees along its
   row within RED_SIGHT. */
static const float RED_SPEED = 32.0f;
static const float RED_CHARGE_SPEED = 78.0f;
static const float RED_SIGHT = 7.0f * (float)TILE_SIZE;
/* A ghost hunts a player within GHOST_SIGHT, unless they face it. */
static const float GHOST_SPEED = 30.0f;
static const float GHOST_SIGHT = 9.0f * (float)TILE_SIZE;
/* A pumpkin wakes when the player comes within PUMPKIN_SIGHT, and rolls
   after PUMPKIN_WAKE seconds. */
static const float PUMPKIN_SIGHT = 6.0f * (float)TILE_SIZE;
static const float PUMPKIN_WAKE = 0.35f;
static const float PUMPKIN_SPEED = 72.0f;
/* An icicle falls on a player passing below within this far to either
   side, after shaking for ICICLE_SHAKE seconds, and grows back after
   ICICLE_REGROW. */
static const float ICICLE_REACH = 1.4f * (float)TILE_SIZE;
static const float ICICLE_SHAKE = 0.4f;
static const float ICICLE_REGROW = 3.0f;
/* The boss wakes when the player comes within BOSS_SIGHT along the floor
   and BOSS_SIGHT_UP above it. A leap rises about four tiles, so the player
   can run under it, and covers up to BOSS_LEAP_SPEED a second sideways. */
static const float BOSS_SIGHT = 11.0f * (float)TILE_SIZE;
static const float BOSS_SIGHT_UP = 5.0f * (float)TILE_SIZE;
static const float BOSS_JUMP = 380.0f;
static const float BOSS_LEAP_SPEED = 140.0f;
static const float BOSS_ROAR = 1.2f;
static const float BOSS_HURT_TIME = 1.0f;
static const int BOSS_W = 40;
static const int BOSS_H = 38;
/* Waves: how big, and how far they run before they fade. */
static const int WAVE_W = 10;
static const int WAVE_H = 9;
static const float WAVE_RANGE = 20.0f * (float)TILE_SIZE;

/* A diver bird spots the player below it within DIVER_SIGHT across and
   DIVER_DEPTH down, cries out for DIVER_AIM seconds, swoops at
   DIVER_SPEED, flies home at DIVER_RETURN and rests DIVER_REST before it
   can swoop again. */
static const float DIVER_SIGHT = 5.0f * (float)TILE_SIZE;
static const float DIVER_DEPTH = 8.0f * (float)TILE_SIZE;
static const float DIVER_AIM = 0.5f;
static const float DIVER_SPEED = 190.0f;
static const float DIVER_RETURN = 70.0f;
static const float DIVER_REST = 1.2f;
/* A fish waits FISH_REST seconds between leaps; a leap rises about four
   tiles from where it waits. */
static const float FISH_REST = 1.6f;
static const float FISH_JUMP = 370.0f;
/* Events from farther away than this are not reported, so a level's
   fish and flame jets do not all sound in the player's ears. */
static const float HEAR_RANGE = 14.0f * (float)TILE_SIZE;
static const float CRAWLER_SPEED = 32.0f;
/* A snowball grows from SNOW_MIN to SNOW_MAX pixels across at SNOW_GROW a
   second, and rolls faster the bigger it is. One of SNOW_BIG or more takes
   two stomps. */
static const float SNOW_MIN = 10.0f;
static const float SNOW_MAX = 18.0f;
static const float SNOW_BIG = 14.0f;
static const float SNOW_GROW = 2.5f;
static const float SNOW_SPEED = 34.0f;
static const float SNOW_SPEED_GROWN = 4.0f;
/* An awake mimic's hops. */
static const float MIMIC_HOP = 270.0f;
static const float MIMIC_SPEED = 62.0f;
static const float MIMIC_REST = 0.45f;

/* How the boss fights at each hit point left, from the last up: leaps
   before it is dazed, seconds between leaps, seconds dazed, and how fast
   its shockwaves run. */
static const struct {
  int leaps;
  float wait;
  float dazed;
  float wave_speed;
} BOSS_PHASES[GAME_BOSS_HP] = {
    {3, 0.35f, 1.2f, 135.0f},
    {2, 0.55f, 1.5f, 112.0f},
    {1, 0.85f, 1.8f, 92.0f},
};

/* Level spawns become entities of the same number. */
_Static_assert((int)SPAWN_MIMIC == (int)ENT_MIMIC,
               "SpawnType and EntityType must line up");

/* A pumpkin's, flame jet's and icicle's index. */
enum {
  PUMPKIN_ASLEEP,
  PUMPKIN_WAKING,
  PUMPKIN_ROLLING,
};
enum {
  FLAME_OFF,
  FLAME_WARN,
  FLAME_ON,
};
enum {
  ICICLE_HANGING,
  ICICLE_SHAKING,
  ICICLE_FALLING,
  ICICLE_GONE,
};

/* A boss's index. */
enum {
  BOSS_ASLEEP,
  /* Woken, and roaring for a moment before the fight. */
  BOSS_ROARING,
  /* On the ground, about to leap. */
  BOSS_WAITING,
  BOSS_LEAPING,
  /* Stompable. */
  BOSS_DAZED,
  /* Just stomped: flashing and harmless for a moment. */
  BOSS_HURT,
};

/* A diver bird's, a fish's and a mimic's index. */
enum {
  DIVER_HOVERING,
  DIVER_AIMING,
  DIVER_SWOOPING,
  DIVER_RETURNING,
};
enum {
  FISH_WAITING,
  FISH_LEAPING,
};
enum {
  MIMIC_HIDING,
  MIMIC_AWAKE,
};

/* The four ways a wall crawler can move or cling, clockwise from right; a
   crawler's index is the way it moves and its count the way to the
   surface it clings to. */
static const int WAYS[4][2] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}};

/* A crusher's index. */
enum {
  CRUSHER_IDLE,
  CRUSHER_FALLING,
  CRUSHER_LANDED,
  CRUSHER_RISING,
};

static const float PW = (float)PLAYER_WIDTH;
static const float PH = (float)PLAYER_HEIGHT;
static const float T = (float)TILE_SIZE;
/* Keeps a box edge that sits exactly on a tile boundary out of the next
   tile. */
static const float EDGE = 0.01f;

static int tile_of(float v) {
  return (int)floorf(v / T);
}

static float approach(float value, float target, float step) {
  if (value < target) {
    return value + step < target ? value + step : target;
  }

  return value - step > target ? value - step : target;
}

static bool overlaps(float ax, float ay, float aw, float ah, float bx, float by,
                     float bw, float bh) {
  return ax < bx + bw && bx < ax + aw && ay < by + bh && by < ay + ah;
}

/* Reports an event; returns it, or NULL if the step has too many. */
static GameEvent *emit(Game *game, EventType type, float x, float y) {
  if (game->event_count >= GAME_MAX_EVENTS) {
    return NULL;
  }

  GameEvent *e = &game->events[game->event_count++];
  *e = (GameEvent){type, x, y, 0, 0};
  return e;
}

Tile game_tile(const Game *game, int x, int y) {
  return level_tile(&game->level, x, y);
}

int game_gems_collected(const Game *game) {
  int count = 0;
  for (unsigned g = game->gems; g != 0; g >>= 1) {
    count += (int)(g & 1u);
  }

  return count;
}

/* A one-way tile the player can stand on but pass through from below: a
   platform, or the top rung of a ladder. */
static bool is_one_way(const Game *game, int tx, int ty) {
  Tile tile = game_tile(game, tx, ty);
  return tile_is_one_way(tile) ||
         (tile == TILE_LADDER && game_tile(game, tx, ty - 1) != TILE_LADDER);
}

/* Whether any solid tile (or, with stops, a stop marker) overlaps the box. */
static bool box_hits_tiles(const Game *game, float x, float y, float w, float h,
                           bool stops) {
  for (int ty = tile_of(y); ty <= tile_of(y + h - EDGE); ty++) {
    for (int tx = tile_of(x); tx <= tile_of(x + w - EDGE); tx++) {
      Tile tile = game_tile(game, tx, ty);
      if (tile_is_solid(tile) || (stops && tile == TILE_STOP)) {
        return true;
      }
    }
  }

  return false;
}

/* Room for one more entity: a new slot or, when all are taken, that of one
   that is spent. NULL if there is none. A boss's slot is left alone, as
   game->boss may still point at it. */
static Entity *new_slot(Game *game) {
  if (game->entity_count < GAME_MAX_ENTITIES) {
    return &game->entities[game->entity_count++];
  }
  for (int i = 0; i < game->entity_count; i++) {
    if (!game->entities[i].alive && game->entities[i].type != ENT_BOSS) {
      return &game->entities[i];
    }
  }
  return NULL;
}

static void spawn_entity(Game *game, const Spawn *spawn, int *gem_slot) {
  Entity *slot = new_slot(game);
  if (slot == NULL) {
    return;
  }

  float tx = (float)spawn->x * T;
  float ty = (float)spawn->y * T;
  Entity e = {
      .type = (EntityType)spawn->type,
      .alive = true,
      .dir = -1,
      .tx = spawn->x,
      .ty = spawn->y,
  };

  switch (e.type) {
  case ENT_COIN:
    e.x = tx + 4, e.y = ty + 4, e.w = 10, e.h = 10;
    break;
  case ENT_GEM:
    e.x = tx + 3, e.y = ty + 3, e.w = 12, e.h = 12;
    e.index = (*gem_slot)++;
    break;
  case ENT_HEART:
  case ENT_KEY:
  case ENT_FOOD:
    e.x = tx + 3, e.y = ty + 3, e.w = 12, e.h = 12;
    break;
  case ENT_SPRING:
    e.x = tx + 1, e.y = ty + 9, e.w = 16, e.h = 9;
    break;
  case ENT_CHECKPOINT:
    e.x = tx + 3, e.y = ty, e.w = 12, e.h = T;
    break;
  case ENT_DOOR:
  case ENT_SECRET_DOOR:
    e.x = tx + 4, e.y = ty, e.w = 10, e.h = T;
    break;
  case ENT_BOSS:
    /* Standing on the floor under its cell, centred on it. */
    e.x = tx + T / 2 - (float)BOSS_W / 2, e.y = ty + T - (float)BOSS_H;
    e.w = (float)BOSS_W, e.h = (float)BOSS_H;
    e.hp = GAME_BOSS_HP;
    break;
  case ENT_WAVE:
    e.x = tx, e.y = ty, e.w = (float)WAVE_W, e.h = (float)WAVE_H;
    break;
  case ENT_WALKER:
    e.x = tx + 2, e.y = ty + 7, e.w = 14, e.h = 11;
    break;
  case ENT_SPIKY:
    e.x = tx + 2, e.y = ty + 5, e.w = 14, e.h = 13;
    break;
  case ENT_BAT:
    e.x = tx + 2, e.y = ty + 4, e.w = 14, e.h = 10;
    break;
  case ENT_SAW:
    e.x = tx + 1, e.y = ty + 1, e.w = 16, e.h = 16;
    e.dir = 1;
    break;
  case ENT_PLATFORM_H:
    e.x = tx, e.y = ty, e.w = 3 * T, e.h = 8;
    e.dir = 1;
    break;
  case ENT_PLATFORM_V:
    e.x = tx, e.y = ty, e.w = 3 * T, e.h = 8;
    break;
  case ENT_DECOR:
    e.x = tx, e.y = ty, e.w = T, e.h = T;
    break;
  case ENT_CRUSHER:
    e.x = tx - 1, e.y = ty - 2, e.w = 20, e.h = 20;
    break;
  case ENT_HOPPER:
    e.x = tx + 3, e.y = ty + 6, e.w = 12, e.h = 12;
    e.timer = HOPPER_REST;
    break;
  case ENT_BIG_WALKER:
    e.x = tx - 1, e.y = ty + 1, e.w = 20, e.h = 17;
    e.index = 2;
    break;
  case ENT_LEVER:
    e.x = tx + 2, e.y = ty + 8, e.w = 14, e.h = 10;
    break;
  case ENT_BUTTON:
    e.x = tx + 3, e.y = ty + 12, e.w = 12, e.h = 6;
    break;
  case ENT_TURRET:
    e.x = tx + 2, e.y = ty + 5, e.w = 14, e.h = 13;
    /* Ready to fire as soon as the player is in range, after a moment. */
    e.timer = 0.5f;
    break;
  case ENT_SHOT:
    e.x = tx, e.y = ty, e.w = (float)SHOT_SIZE, e.h = (float)SHOT_SIZE;
    break;
  case ENT_RED_WALKER:
    e.x = tx + 2, e.y = ty + 7, e.w = 14, e.h = 11;
    break;
  case ENT_GHOST:
    e.x = tx + 2, e.y = ty + 4, e.w = 14, e.h = 10;
    break;
  case ENT_PUMPKIN:
    e.x = tx + 2, e.y = ty + 4, e.w = 14, e.h = 14;
    break;
  case ENT_FLAME:
    /* Its box grows with the flame; while off it touches nothing. Jets side
       by side take turns. */
    e.x = tx + 4, e.y = ty + T, e.w = 10, e.h = 0;
    e.timer = GAME_FLAME_OFF * (float)(spawn->x % 3) / 3.0f;
    break;
  case ENT_ICICLE:
    e.x = tx + 5, e.y = ty, e.w = 8, e.h = 14;
    break;
  case ENT_DIVER:
    e.x = tx + 2, e.y = ty + 4, e.w = 14, e.h = 10;
    break;
  case ENT_FISH:
    e.x = tx + 3, e.y = ty + 3, e.w = 12, e.h = 12;
    /* Fish side by side take turns. */
    e.timer = FISH_REST * (float)(spawn->x % 3 + 1) / 3.0f;
    break;
  case ENT_CRAWLER:
    e.x = tx + 2, e.y = ty + 2, e.w = 14, e.h = 14;
    /* Not clinging to anything yet: it looks below it first. */
    e.dir = 0, e.count = 1;
    break;
  case ENT_SNOWBALL:
    e.x = tx + (T - SNOW_MIN) / 2, e.y = ty + T - SNOW_MIN;
    e.w = SNOW_MIN, e.h = SNOW_MIN;
    break;
  case ENT_MIMIC:
    e.x = tx + 1, e.y = ty + 1, e.w = 16, e.h = 16;
    break;
  }

  e.home_x = e.x;
  e.home_y = e.y;
  *slot = e;
}

static void place_player(Game *game) {
  Player *p = &game->player;
  p->x = game->respawn_x;
  p->y = game->respawn_y;
  p->vx = 0;
  p->vy = 0;
  p->hp = GAME_MAX_HP;
  p->on_ground = false;
  p->climbing = false;
  p->ladder_jump = false;
  p->in_water = false;
  p->platform = -1;
  p->coyote = 0;
  p->jump_buffer = 0;
  p->jumping = false;
  p->walk_time = 0;
  p->wall_slide = 0;
  p->wall_side = 0;
  p->wall_coyote = 0;
  p->wall_jumped = 0;
  p->wall_lock = 0;
  p->combo = 0;
  p->squash = 0;
}

void game_init(Game *game, const Level *level) {
  memset(game, 0, sizeof(*game));
  game->level = *level;

  int gem_slot = 0;
  for (int i = 0; i < level->spawn_count; i++) {
    spawn_entity(game, &level->spawns[i], &gem_slot);
  }

  game->respawn_x = (float)level->start_x * T + (T - PW) / 2;
  game->respawn_y = (float)level->start_y * T + T - PH;
  game->player.facing = 1;
  game->lives = -1;
  game->bump_time = 1.0f;
  game->boss = -1;
  for (int y = 0; y < level->height; y++) {
    for (int x = 0; x < level->width; x++) {
      Tile tile = (Tile)level->tiles[y][x];
      if (tile == TILE_RED_SOLID || tile == TILE_BLUE_OPEN) {
        game->has_switches = true;
      }
    }
  }
  place_player(game);
  game->status = GAME_PLAYING;
}

void game_set_lives(Game *game, int lives) {
  game->lives = lives;
}

/* A solid tile in the player's way. A locked block opens instead if the
   player has a key. */
static bool blocks_player(Game *game, int tx, int ty) {
  Tile tile = game_tile(game, tx, ty);
  if (tile == TILE_LOCK && game->keys > 0 && ty >= 0 &&
      ty < game->level.height && tx >= 0 && tx < game->level.width) {
    game->level.tiles[ty][tx] = TILE_EMPTY;
    game->keys--;
    emit(game, EVENT_UNLOCK, ((float)tx + 0.5f) * T, ((float)ty + 0.5f) * T);
    return false;
  }

  return tile_is_solid(tile);
}

static void move_player_x(Game *game, float dx) {
  Player *p = &game->player;
  p->x += dx;

  int top = tile_of(p->y);
  int bottom = tile_of(p->y + PH - EDGE);

  if (dx > 0) {
    int tx = tile_of(p->x + PW - EDGE);
    for (int ty = top; ty <= bottom; ty++) {
      if (blocks_player(game, tx, ty)) {
        p->x = (float)tx * T - PW;
        p->vx = 0;
        return;
      }
    }
  } else if (dx < 0) {
    int tx = tile_of(p->x);
    for (int ty = top; ty <= bottom; ty++) {
      if (blocks_player(game, tx, ty)) {
        p->x = (float)(tx + 1) * T;
        p->vx = 0;
        return;
      }
    }
  }
}

static void add_entity(Game *game, EntityType type, int tx, int ty) {
  Spawn spawn = {.type = (SpawnType)type, .x = tx, .y = ty};
  int gem_slot = 0;
  spawn_entity(game, &spawn, &gem_slot);
}

static void hit_box(Game *game, int tx, int ty) {
  game->bump_x = tx;
  game->bump_y = ty;
  game->bump_time = 0;

  if (game->level.tiles[ty][tx] == TILE_BOX_HEART) {
    game->level.tiles[ty][tx] = TILE_BOX_HEART_EMPTY;
    add_entity(game, ENT_HEART, tx, ty - 1);
    emit(game, EVENT_HEART_BOX, ((float)tx + 0.5f) * T, (float)ty * T);
    return;
  }

  game->level.tiles[ty][tx] = TILE_BOX_EMPTY;
  game->coins++;
  game->score += SCORE_COIN;
  emit(game, EVENT_BOX, ((float)tx + 0.5f) * T, (float)ty * T);
}

/* Moves a rising player sideways round the corner of a tile that only the
   edge of their head clips, rather than stopping the jump. left and right
   are the columns they are in, and ty the row their head is in. */
static void slip_round_corner(Game *game, int left, int right, int ty) {
  Player *p = &game->player;
  Tile over_left = game_tile(game, left, ty);
  Tile over_right = game_tile(game, right, ty);
  if (left == right || tile_is_solid(over_left) == tile_is_solid(over_right)) {
    return;
  }

  bool hit_left = tile_is_solid(over_left);
  Tile hit = hit_left ? over_left : over_right;
  /* These are there to be hit. */
  if (hit == TILE_BOX || hit == TILE_BOX_HEART ||
      (hit == TILE_LOCK && game->keys > 0)) {
    return;
  }

  float edge = (float)right * T;
  float x = hit_left ? edge : edge - PW;
  if (fabsf(x - p->x) <= CORNER_SLIP &&
      !box_hits_tiles(game, x, p->y, PW, PH, false)) {
    p->x = x;
  }
}

/* Moves the player vertically. Returns true if they landed on something. */
static bool move_player_y(Game *game, float dy, bool drop_through) {
  Player *p = &game->player;
  float prev_bottom = p->y + PH;
  p->y += dy;

  int left = tile_of(p->x);
  int right = tile_of(p->x + PW - EDGE);

  if (dy < 0) {
    int ty = tile_of(p->y);
    slip_round_corner(game, left, right, ty);
    left = tile_of(p->x);
    right = tile_of(p->x + PW - EDGE);
    bool bumped = false;
    for (int tx = left; tx <= right; tx++) {
      if (blocks_player(game, tx, ty)) {
        Tile tile = game_tile(game, tx, ty);
        if (tile == TILE_BOX || tile == TILE_BOX_HEART) {
          hit_box(game, tx, ty);
        }
        bumped = true;
      }
    }

    if (bumped) {
      p->y = (float)(ty + 1) * T;
      p->vy = 0;
      p->jumping = false;
    }
    return false;
  }

  if (dy <= 0) {
    return false;
  }

  int ty = tile_of(p->y + PH - EDGE);
  float top = (float)ty * T;

  for (int tx = left; tx <= right; tx++) {
    if (blocks_player(game, tx, ty)) {
      p->y = top - PH;
      p->vy = 0;
      return true;
    }
  }

  if (!drop_through && prev_bottom <= top + 0.5f) {
    for (int tx = left; tx <= right; tx++) {
      if (is_one_way(game, tx, ty)) {
        p->y = top - PH;
        p->vy = 0;
        return true;
      }
    }
  }

  for (int i = 0; i < game->entity_count; i++) {
    const Entity *e = &game->entities[i];
    if (e->type != ENT_PLATFORM_H && e->type != ENT_PLATFORM_V &&
        e->type != ENT_CRUSHER) {
      continue;
    }

    float prev_top = e->y - e->vy * GAME_DT;
    if (prev_bottom <= prev_top + 0.5f && p->y + PH >= e->y &&
        p->x < e->x + e->w && e->x < p->x + PW) {
      p->y = e->y - PH;
      p->vy = 0;
      p->platform = i;
      return true;
    }
  }

  return false;
}

static void die(Game *game, bool pop) {
  Player *p = &game->player;
  game->status = GAME_DEAD;
  game->status_time = 0;
  game->deaths++;
  if (game->lives > 0) {
    game->lives--;
  }
  p->hp = 0;
  p->vx = 0;
  p->vy = pop ? -280.0f : 0.0f;
  p->climbing = false;
  emit(game, EVENT_DIE, p->x + PW / 2, p->y + PH / 2);
}

static void hurt(Game *game, float from_x) {
  Player *p = &game->player;
  if (p->invulnerable > 0 || game->status != GAME_PLAYING) {
    return;
  }

  p->hp--;
  if (p->hp <= 0) {
    die(game, true);
    return;
  }

  emit(game, EVENT_HURT, p->x + PW / 2, p->y + PH / 2);
  p->invulnerable = HURT_TIME;
  p->vy = -220.0f;
  p->vx = p->x + PW / 2 < from_x ? -130.0f : 130.0f;
  p->climbing = false;
  p->jumping = false;
  p->platform = -1;
  p->on_ground = false;
}

static void start_jump(Game *game, float speed) {
  Player *p = &game->player;
  p->vy = -speed;
  p->jumping = true;
  p->coyote = 0;
  p->jump_buffer = 0;
  p->on_ground = false;
  p->platform = -1;
  emit(game, EVENT_JUMP, p->x + PW / 2, p->y + PH);
}

/* The side, -1 left or 1 right, of a solid wall right beside the player's
   body, or 0. */
static int wall_beside(const Game *game) {
  const Player *p = &game->player;
  int top = tile_of(p->y + 3);
  int bottom = tile_of(p->y + PH - 3);
  int sides[2] = {p->facing, -p->facing};
  for (int i = 0; i < 2; i++) {
    int side = sides[i];
    int tx = side > 0 ? tile_of(p->x + PW + 0.5f) : tile_of(p->x - 0.5f);
    for (int ty = top; ty <= bottom; ty++) {
      Tile tile = game_tile(game, tx, ty);
      /* The map's sides count as walls only within its height. */
      if (tile_is_solid(tile) && ty >= 0 && ty < game->level.height) {
        return side;
      }
    }
  }

  return 0;
}

static void wall_jump(Game *game) {
  Player *p = &game->player;
  int side = p->wall_side;
  p->vy = -WALL_JUMP_Y;
  p->jumping = true;
  p->coyote = 0;
  p->jump_buffer = 0;
  p->vx = -(float)side * WALL_JUMP_X;
  p->facing = -side;
  p->wall_jumped = side;
  p->wall_lock = WALL_LOCK;
  p->wall_coyote = 0;
  p->wall_slide = 0;
  emit(game, EVENT_WALL_JUMP, side > 0 ? p->x + PW : p->x, p->y + PH / 2);
}

/* Returns true while the player is on a ladder and handled by it. Clears
   jump_pressed if the press was spent on jumping off. */
static bool update_climbing(Game *game, const GameInput *input,
                            bool *jump_pressed) {
  Player *p = &game->player;
  int cx = tile_of(p->x + PW / 2);
  int cy = tile_of(p->y + PH / 2);
  int feet = tile_of(p->y + PH - EDGE);
  bool on_ladder = game_tile(game, cx, cy) == TILE_LADDER ||
                   game_tile(game, cx, feet) == TILE_LADDER;
  bool ladder_below =
      game_tile(game, cx, tile_of(p->y + PH + 1)) == TILE_LADDER;

  if (!input->up || p->vy >= 0) {
    p->ladder_jump = false;
  }

  if (!p->climbing) {
    bool grab_up = input->up && !p->ladder_jump &&
                   game_tile(game, cx, cy) == TILE_LADDER;
    bool grab_down = input->down && p->on_ground && ladder_below;
    if (!grab_up && !grab_down) {
      return false;
    }

    p->climbing = true;
    p->jumping = false;
    p->platform = -1;
    p->x = (float)cx * T + (T - PW) / 2;
  } else if (!on_ladder && !ladder_below) {
    p->climbing = false;
    return false;
  }

  if (*jump_pressed) {
    *jump_pressed = false;
    p->climbing = false;
    p->ladder_jump = true;
    start_jump(game, JUMP_SPEED * 0.85f);
    return false;
  }

  /* On a ladder the player stays centred on it, so a ladder through a hole
     in the floor cannot catch their head; left and right only turn them, and
     jumping gets off. */
  float dir = (input->right ? 1.0f : 0.0f) - (input->left ? 1.0f : 0.0f);
  float climb = (input->down ? 1.0f : 0.0f) - (input->up ? 1.0f : 0.0f);
  if (dir != 0) {
    p->facing = dir > 0 ? 1 : -1;
  }
  p->x = (float)cx * T + (T - PW) / 2;
  p->vx = 0;
  p->vy = climb * CLIMB_SPEED;

  p->on_ground = move_player_y(game, p->vy * GAME_DT, true);
  if (p->on_ground) {
    p->climbing = false;
    return true;
  }

  /* Climbed past the top rung: step off onto it. */
  cx = tile_of(p->x + PW / 2);
  cy = tile_of(p->y + PH / 2);
  feet = tile_of(p->y + PH - EDGE);
  if (input->up && game_tile(game, cx, cy) != TILE_LADDER &&
      game_tile(game, cx, feet) == TILE_LADDER && is_one_way(game, cx, feet)) {
    p->y = (float)feet * T - PH;
    p->vy = 0;
    p->climbing = false;
    p->on_ground = true;
    return true;
  }

  on_ladder = game_tile(game, cx, cy) == TILE_LADDER ||
              game_tile(game, cx, feet) == TILE_LADDER;
  if (!on_ladder) {
    p->climbing = false;
  }

  return true;
}

static void update_player(Game *game, const GameInput *input) {
  Player *p = &game->player;
  bool jump_pressed = input->jump && !p->jump_held;
  p->jump_held = input->jump;

  if (p->invulnerable > 0) {
    p->invulnerable -= GAME_DT;
  }

  bool was_in_water = p->in_water;
  int cx = tile_of(p->x + PW / 2);
  int cy = tile_of(p->y + PH / 2);
  p->in_water = game_tile(game, cx, cy) == TILE_WATER;
  if (p->in_water && !was_in_water && p->vy > 60.0f) {
    emit(game, EVENT_SPLASH, p->x + PW / 2, p->y + PH);
  }

  if (update_climbing(game, input, &jump_pressed)) {
    p->walk_time = 0;
    p->wall_jumped = 0;
    p->wall_coyote = 0;
    p->wall_slide = 0;
    p->wall_lock = 0;
    p->combo = 0;
    return;
  }

  float dir = (input->right ? 1.0f : 0.0f) - (input->left ? 1.0f : 0.0f);
  if (p->wall_lock > 0) {
    p->wall_lock -= GAME_DT;
    dir = 0;
  }
  float max_speed = RUN_SPEED * (p->in_water ? WATER_SPEED : 1.0f);
  float rate;
  if (p->wall_lock > 0) {
    rate = 0;
  } else if (dir != 0) {
    rate = p->on_ground ? GROUND_ACCEL : AIR_ACCEL;
    /* Turning around is snappier than speeding up. */
    if (p->vx * dir < 0) {
      rate *= 2.0f;
    }
    p->facing = dir > 0 ? 1 : -1;
  } else {
    rate = p->on_ground ? GROUND_FRICTION : AIR_FRICTION;
  }
  p->vx = approach(p->vx, dir * max_speed, rate * GAME_DT);

  p->coyote = p->on_ground ? COYOTE_TIME : p->coyote - GAME_DT;
  p->jump_buffer = jump_pressed ? JUMP_BUFFER : p->jump_buffer - GAME_DT;

  float gravity = GRAVITY;
  float max_fall = MAX_FALL;
  if (p->in_water) {
    gravity *= WATER_GRAVITY;
    max_fall = WATER_MAX_FALL;
    if (jump_pressed) {
      bool surface = game_tile(game, cx, cy - 1) != TILE_WATER;
      start_jump(game, surface ? SWIM_LEAP : SWIM_STROKE);
      p->jumping = false;
    }
  } else if (p->jump_buffer > 0 && p->coyote > 0) {
    start_jump(game, JUMP_SPEED);
  } else if (p->jump_buffer > 0 && p->wall_coyote > 0 &&
             p->wall_side != p->wall_jumped) {
    wall_jump(game);
  }

  if (p->jumping && (!input->jump || p->vy >= 0)) {
    if (p->vy < 0) {
      p->vy *= JUMP_CUT;
    }
    p->jumping = false;
  }

  /* Pressing into a wall while falling slides down it. */
  int toward = dir > 0 ? 1 : dir < 0 ? -1 : 0;
  int side = p->on_ground || p->in_water ? 0 : wall_beside(game);
  p->wall_slide = side != 0 && side == toward && p->vy > 0 ? side : 0;
  if (side != 0) {
    p->wall_side = side;
    p->wall_coyote = WALL_COYOTE;
  } else if (p->wall_coyote > 0) {
    p->wall_coyote -= GAME_DT;
  }
  if (p->wall_slide != 0) {
    max_fall = WALL_SLIDE_SPEED;
    p->facing = -p->wall_slide;
  }

  p->vy += gravity * GAME_DT;
  if (p->vy > max_fall) {
    /* Grabbing a wall slows a fast fall quickly rather than at once. */
    p->vy = p->wall_slide != 0 ? approach(p->vy, max_fall, 2400.0f * GAME_DT)
                               : max_fall;
  }

  move_player_x(game, p->vx * GAME_DT);

  bool was_on_ground = p->on_ground;
  float fall_speed = p->vy;
  p->platform = -1;
  p->on_ground = move_player_y(game, p->vy * GAME_DT, input->down);
  if (p->on_ground && !was_on_ground && fall_speed > 150.0f) {
    emit(game, EVENT_LAND, p->x + PW / 2, p->y + PH);
  }
  if (p->squash > 0) {
    p->squash = fmaxf(0, p->squash - SQUASH_RECOVER * GAME_DT);
  }
  if (p->on_ground && !was_on_ground && fall_speed > 60.0f) {
    p->squash = fminf(1.0f, fall_speed / MAX_FALL);
  }
  if (p->on_ground || p->in_water) {
    p->wall_jumped = 0;
    p->wall_coyote = 0;
    p->wall_slide = 0;
    p->combo = 0;
  }

  if (p->on_ground && fabsf(p->vx) > 10.0f) {
    p->walk_time += GAME_DT;
  } else {
    p->walk_time = 0;
  }
}

/* Whether the player is standing on e, so e carries them. */
static bool carries_player(const Game *game, const Entity *e) {
  const Player *p = &game->player;
  return game->status == GAME_PLAYING && p->on_ground && p->platform >= 0 &&
         &game->entities[p->platform] == e;
}

static void update_platform(Game *game, Entity *e) {
  float old_x = e->x;
  float old_y = e->y;
  float step = PLATFORM_SPEED * GAME_DT * (float)e->dir;

  if (e->type == ENT_PLATFORM_H) {
    if (box_hits_tiles(game, e->x + step, e->y, e->w, e->h, true)) {
      e->dir = -e->dir;
    } else {
      e->x += step;
    }
  } else {
    /* A rising platform also turns back before it pushes its rider into a
       ceiling. */
    const Player *p = &game->player;
    if (box_hits_tiles(game, e->x, e->y + step, e->w, e->h, true) ||
        (step < 0 && carries_player(game, e) &&
         box_hits_tiles(game, p->x, p->y + step, PW, PH, false))) {
      e->dir = -e->dir;
    } else {
      e->y += step;
    }
  }

  e->vx = (e->x - old_x) / GAME_DT;
  e->vy = (e->y - old_y) / GAME_DT;
}

static bool solid_or_one_way(const Game *game, int tx, int ty) {
  return tile_is_solid(game_tile(game, tx, ty)) || is_one_way(game, tx, ty);
}

/* Moves e sideways at speed in its direction, turning at walls. */
static void walk(const Game *game, Entity *e, float speed) {
  float step = speed * GAME_DT * (float)e->dir;
  if (box_hits_tiles(game, e->x + step, e->y, e->w, e->h - 1, false)) {
    e->dir = -e->dir;
  } else {
    e->x += step;
  }
}

/* Whether a walker on the ground at e should turn: the ground ends ahead,
   or spikes are there. ahead is how far in front to look. */
static bool ledge_ahead(const Game *game, const Entity *e, float ahead) {
  float front = e->dir > 0 ? e->x + e->w + ahead : e->x - ahead;
  int fx = tile_of(front);
  int below = tile_of(e->y + e->h + 1);
  return !solid_or_one_way(game, fx, below) ||
         game_tile(game, fx, below - 1) == TILE_SPIKES;
}

/* Lets e fall onto what is below it. Returns whether it stands on
   something. */
static bool fall(Game *game, Entity *e) {
  e->vy += GRAVITY * GAME_DT;
  if (e->vy > MAX_FALL) {
    e->vy = MAX_FALL;
  }

  float prev_bottom = e->y + e->h;
  e->y += e->vy * GAME_DT;
  int ty = tile_of(e->y + e->h - EDGE);
  bool grounded = false;
  for (int tx = tile_of(e->x); tx <= tile_of(e->x + e->w - EDGE); tx++) {
    if (tile_is_solid(game_tile(game, tx, ty)) ||
        (is_one_way(game, tx, ty) && prev_bottom <= (float)ty * T + 0.5f)) {
      e->y = (float)ty * T - e->h;
      e->vy = 0;
      grounded = true;
      break;
    }
  }

  if (e->y > (float)(game->level.height + 4) * T) {
    e->alive = false;
  }

  return grounded;
}

static void update_walker(Game *game, Entity *e, float speed) {
  walk(game, e, speed);
  /* Turn around at ledges and before spikes. */
  if (fall(game, e) && ledge_ahead(game, e, 1)) {
    e->dir = -e->dir;
  }
}

static void update_hopper(Game *game, Entity *e) {
  bool airborne = e->vy != 0;
  if (airborne) {
    walk(game, e, HOPPER_SPEED);
  }

  bool grounded = fall(game, e);
  if (!grounded || e->timer > 0) {
    return;
  }

  /* A hop covers about a tile and a half: turn first if it would land off
     the ground. */
  if (ledge_ahead(game, e, 1) || ledge_ahead(game, e, T + 6) ||
      box_hits_tiles(game, e->x + (float)e->dir * T, e->y - T, e->w, e->h,
                     false)) {
    e->dir = -e->dir;
  }
  e->vy = -HOPPER_JUMP;
  e->timer = HOPPER_REST + 2.0f * HOPPER_JUMP / GRAVITY;
}

static void update_crusher(Game *game, Entity *e) {
  const Player *p = &game->player;
  switch (e->index) {
  case CRUSHER_IDLE: {
    float px = p->x + PW / 2;
    if (e->timer <= 0 && game->status == GAME_PLAYING && px > e->x - 4 &&
        px < e->x + e->w + 4 && p->y > e->y + e->h - 4 &&
        p->y < e->y + CRUSHER_SIGHT) {
      e->index = CRUSHER_FALLING;
    }
    e->vy = 0;
    break;
  }
  case CRUSHER_FALLING: {
    e->vy += 2.0f * GRAVITY * GAME_DT;
    if (e->vy > CRUSHER_FALL) {
      e->vy = CRUSHER_FALL;
    }
    float step = e->vy * GAME_DT;
    /* Only what its bottom moves into stops it: its top pokes into the
       ceiling it hangs from, and its sides a pixel into the next columns. */
    if (box_hits_tiles(game, e->x + 1, e->y + e->h, e->w - 2, step, false)) {
      int ty = tile_of(e->y + step + e->h - EDGE);
      e->y = (float)ty * T - e->h;
      e->vy = 0;
      e->index = CRUSHER_LANDED;
      e->timer = CRUSHER_WAIT;
      emit(game, EVENT_CRUSH, e->x + e->w / 2, e->y + e->h);
    } else if (e->y > (float)(game->level.height + 2) * T) {
      e->y = e->home_y;
      e->vy = 0;
      e->index = CRUSHER_IDLE;
      e->timer = CRUSHER_WAIT;
    } else {
      e->y += step;
    }
    break;
  }
  case CRUSHER_LANDED:
    e->vy = 0;
    if (e->timer <= 0) {
      e->index = CRUSHER_RISING;
    }
    break;
  case CRUSHER_RISING: {
    float step = -CRUSHER_RISE * GAME_DT;
    /* Waits rather than pushing a rider into the ceiling. */
    if (carries_player(game, e) &&
        box_hits_tiles(game, p->x, p->y + step, PW, PH, false)) {
      e->vy = 0;
      break;
    }
    e->y += step;
    e->vy = -CRUSHER_RISE;
    if (e->y <= e->home_y) {
      e->y = e->home_y;
      e->vy = 0;
      e->index = CRUSHER_IDLE;
      e->timer = 0.4f;
    }
    break;
  }
  default:
    break;
  }
}

/* A free entity slot for something made during play, such as a shot:
   reuses a spent one of the same type first, so a level's turrets can fire
   forever. NULL if there is no room. */
static Entity *free_slot(Game *game, EntityType type) {
  for (int i = 0; i < game->entity_count; i++) {
    if (game->entities[i].type == type && !game->entities[i].alive) {
      return &game->entities[i];
    }
  }
  return new_slot(game);
}

/* Fires a shot from turret t. */
static void fire_shot(Game *game, const Entity *t) {
  Entity *slot = free_slot(game, ENT_SHOT);
  if (slot == NULL) {
    return;
  }

  float half = (float)SHOT_SIZE / 2;
  float mx = t->dir > 0 ? t->x + t->w : t->x;
  float my = t->y + 4;
  *slot = (Entity){
      .type = ENT_SHOT,
      .alive = true,
      .x = mx - half,
      .y = my - half,
      .w = (float)SHOT_SIZE,
      .h = (float)SHOT_SIZE,
      .vx = (float)t->dir * SHOT_SPEED,
      .dir = t->dir,
      .home_x = mx - half,
      .home_y = my - half,
      .tx = t->tx,
      .ty = t->ty,
  };
  emit(game, EVENT_SHOOT, mx, my);
}

/* Whether nothing solid lies along row ty between columns a and b. */
static bool clear_row(const Game *game, int ty, int a, int b) {
  int from = a < b ? a : b;
  int to = a < b ? b : a;
  for (int tx = from + 1; tx < to; tx++) {
    if (tile_is_solid(game_tile(game, tx, ty))) {
      return false;
    }
  }
  return true;
}

static void update_turret(Game *game, Entity *e) {
  const Player *p = &game->player;
  float px = p->x + PW / 2;
  float py = p->y + PH / 2;
  float ex = e->x + e->w / 2;
  float ey = e->y + 4;
  bool playing = game->status == GAME_PLAYING;
  bool in_range = playing && fabsf(px - ex) < TURRET_RANGE &&
                  fabsf(py - ey) < TURRET_ROW &&
                  clear_row(game, tile_of(ey), tile_of(ex), tile_of(px));

  if (e->index == 0) {
    /* Turns to face the player while not about to fire. */
    if (playing) {
      e->dir = px < ex ? -1 : 1;
    }
    if (in_range && e->timer <= 0) {
      e->index = 1;
      e->timer = GAME_TURRET_WARN;
      emit(game, EVENT_TURRET_WARN, ex, ey);
    }
  } else if (e->timer <= 0) {
    /* It fires where it faced when it began to glow, even if the player
       has since jumped over it. */
    e->index = 0;
    e->timer = TURRET_RELOAD;
    fire_shot(game, e);
  }
}

/* Whether the player stands about level with e and in sight along its
   row, within reach. */
static bool sees_player_on_row(const Game *game, const Entity *e, float reach) {
  const Player *p = &game->player;
  float px = p->x + PW / 2;
  float ex = e->x + e->w / 2;
  float feet = p->y + PH;
  float bottom = e->y + e->h;
  return game->status == GAME_PLAYING && fabsf(px - ex) < reach &&
         fabsf(feet - bottom) < T * 0.75f &&
         clear_row(game, tile_of(bottom - 1), tile_of(ex), tile_of(px));
}

static void update_red_walker(Game *game, Entity *e) {
  bool charging = sees_player_on_row(game, e, RED_SIGHT);
  e->index = charging;
  if (charging) {
    e->dir = game->player.x + PW / 2 < e->x + e->w / 2 ? -1 : 1;
    /* At a ledge it waits, glaring, rather than running off or away. */
    if (e->vy == 0 && ledge_ahead(game, e, 1)) {
      fall(game, e);
      return;
    }
    walk(game, e, RED_CHARGE_SPEED);
    fall(game, e);
    return;
  }
  update_walker(game, e, RED_SPEED);
}

static void update_ghost(Game *game, Entity *e) {
  const Player *p = &game->player;
  float dx = p->x + PW / 2 - (e->x + e->w / 2);
  float dy = p->y + PH / 2 - (e->y + e->h / 2);
  float dist = sqrtf(dx * dx + dy * dy);
  bool hunting = game->status == GAME_PLAYING && dist < GHOST_SIGHT;
  /* Shy: it holds still while the player faces it. */
  bool watched = hunting && (dx < 0) == (p->facing > 0);
  e->index = watched;
  if (hunting && !watched && dist > 1) {
    e->dir = dx < 0 ? -1 : 1;
    e->home_x += dx / dist * GHOST_SPEED * GAME_DT;
    e->home_y += dy / dist * GHOST_SPEED * GAME_DT;
  }
  e->x = e->home_x;
  e->y = e->home_y + sinf(e->t * 2.5f) * 3.0f;
}

static void update_pumpkin(Game *game, Entity *e) {
  switch (e->index) {
  case PUMPKIN_ASLEEP: {
    const Player *p = &game->player;
    float dx = p->x + PW / 2 - (e->x + e->w / 2);
    if (game->status == GAME_PLAYING && fabsf(dx) < PUMPKIN_SIGHT &&
        fabsf(p->y + PH - (e->y + e->h)) < 2 * T) {
      e->index = PUMPKIN_WAKING;
      e->timer = PUMPKIN_WAKE;
      e->dir = dx < 0 ? -1 : 1;
      emit(game, EVENT_PUMPKIN_WAKE, e->x + e->w / 2, e->y);
    }
    fall(game, e);
    break;
  }
  case PUMPKIN_WAKING:
    if (e->timer <= 0) {
      e->index = PUMPKIN_ROLLING;
    }
    fall(game, e);
    break;
  default:
    /* Rolls on, turning only at walls: off a ledge it falls. */
    walk(game, e, PUMPKIN_SPEED);
    fall(game, e);
    break;
  }
}

/* Whether the player is near enough to hear something at (x, y). */
static bool in_earshot(const Game *game, float x, float y) {
  const Player *p = &game->player;
  return fabsf(p->x - x) < HEAR_RANGE && fabsf(p->y - y) < HEAR_RANGE;
}

static void update_flame(Game *game, Entity *e) {
  if (e->timer <= 0) {
    if (e->index == FLAME_OFF) {
      e->index = FLAME_WARN;
      e->timer = GAME_FLAME_WARN;
    } else if (e->index == FLAME_WARN) {
      e->index = FLAME_ON;
      e->timer = GAME_FLAME_ON;
      float cx = e->x + e->w / 2;
      float floor_y = (float)e->ty * T + T;
      if (in_earshot(game, cx, floor_y)) {
        emit(game, EVENT_FLAME, cx, floor_y);
      }
    } else {
      e->index = FLAME_OFF;
      e->timer = GAME_FLAME_OFF;
    }
  }

  /* Alight, the flame shoots up two tiles in a moment; otherwise it
     touches nothing. */
  float bottom = (float)e->ty * T + T;
  float height = 0;
  if (e->index == FLAME_ON) {
    float lit = GAME_FLAME_ON - e->timer;
    height = 2 * T * fminf(1.0f, lit / 0.1f);
  }
  e->y = bottom - height;
  e->h = height;
}

static void update_icicle(Game *game, Entity *e) {
  switch (e->index) {
  case ICICLE_HANGING: {
    const Player *p = &game->player;
    float px = p->x + PW / 2;
    float ex = e->x + e->w / 2;
    int col = tile_of(ex);
    bool below = p->y > e->y + e->h - 2;
    bool clear = true;
    for (int ty = tile_of(e->y + e->h); ty < tile_of(p->y); ty++) {
      clear = clear && !tile_is_solid(game_tile(game, col, ty));
    }
    if (game->status == GAME_PLAYING && fabsf(px - ex) < ICICLE_REACH &&
        below && clear) {
      e->index = ICICLE_SHAKING;
      e->timer = ICICLE_SHAKE;
      emit(game, EVENT_ICICLE_SHAKE, ex, e->y);
    }
    break;
  }
  case ICICLE_SHAKING:
    if (e->timer <= 0) {
      e->index = ICICLE_FALLING;
      e->vy = 0;
    }
    break;
  case ICICLE_FALLING: {
    e->vy = fminf(e->vy + GRAVITY * GAME_DT, MAX_FALL);
    float step = e->vy * GAME_DT;
    if (box_hits_tiles(game, e->x, e->y + step, e->w, e->h, false) ||
        e->y > (float)(game->level.height + 2) * T) {
      emit(game, EVENT_ICICLE_BREAK, e->x + e->w / 2, e->y + e->h);
      e->index = ICICLE_GONE;
      e->timer = ICICLE_REGROW;
      e->y = e->home_y;
      e->vy = 0;
    } else {
      e->y += step;
    }
    break;
  }
  default:
    if (e->timer <= 0) {
      e->index = ICICLE_HANGING;
      e->t = 0;
    }
    break;
  }
}

static void update_shot(Game *game, Entity *e) {
  float step = e->vx * GAME_DT;
  if (box_hits_tiles(game, e->x + step, e->y, e->w, e->h, false)) {
    e->alive = false;
    float front = e->dir > 0 ? e->x + e->w : e->x;
    if (in_earshot(game, front, e->y)) {
      emit(game, EVENT_SHOT_BREAK, front, e->y + e->h / 2);
    }
    return;
  }
  e->x += step;
  if (fabsf(e->x - e->home_x) > SHOT_RANGE) {
    e->alive = false;
  }
}

/* Sends a shockwave from (x, bottom) along the floor in dir. */
static void send_wave(Game *game, float x, float bottom, int dir, float speed) {
  Entity *slot = free_slot(game, ENT_WAVE);
  if (slot == NULL) {
    return;
  }
  float left = dir > 0 ? x : x - (float)WAVE_W;
  *slot = (Entity){
      .type = ENT_WAVE,
      .alive = true,
      .x = left,
      .y = bottom - (float)WAVE_H,
      .w = (float)WAVE_W,
      .h = (float)WAVE_H,
      .vx = (float)dir * speed,
      .dir = dir,
      .home_x = left,
      .home_y = bottom - (float)WAVE_H,
      .tx = tile_of(left),
      .ty = tile_of(bottom - 1),
  };
}

static void update_wave(Game *game, Entity *e) {
  float step = e->vx * GAME_DT;
  float front = e->dir > 0 ? e->x + e->w + step : e->x + step;
  int below = tile_of(e->y + e->h + 1);
  /* It runs along the floor: a wall or a ledge ends it. */
  if (box_hits_tiles(game, e->x + step, e->y, e->w, e->h - 1, false) ||
      !solid_or_one_way(game, tile_of(front), below) ||
      fabsf(e->x - e->home_x) > WAVE_RANGE) {
    e->alive = false;
    return;
  }
  e->x += step;
}

/* Whether nothing solid lies on the straight line from (x0, y0) to
   (x1, y1). */
static bool clear_line(const Game *game, float x0, float y0, float x1,
                       float y1) {
  float dx = x1 - x0;
  float dy = y1 - y0;
  int steps = (int)(sqrtf(dx * dx + dy * dy) / 4.0f) + 1;
  for (int i = 1; i < steps; i++) {
    float k = (float)i / (float)steps;
    if (tile_is_solid(
            game_tile(game, tile_of(x0 + dx * k), tile_of(y0 + dy * k)))) {
      return false;
    }
  }
  return true;
}

/* Moves e's centre toward (x, y) by at most step; returns whether it got
   there. */
static bool fly_to(Entity *e, float x, float y, float step) {
  float dx = x - (e->x + e->w / 2);
  float dy = y - (e->y + e->h / 2);
  float dist = sqrtf(dx * dx + dy * dy);
  if (dist <= step) {
    e->x += dx;
    e->y += dy;
    return true;
  }
  e->x += dx / dist * step;
  e->y += dy / dist * step;
  return false;
}

static void update_diver(Game *game, Entity *e) {
  const Player *p = &game->player;
  float px = p->x + PW / 2;
  float py = p->y + PH / 2;
  float ex = e->x + e->w / 2;
  float ey = e->y + e->h / 2;

  switch (e->index) {
  case DIVER_HOVERING: {
    e->x = e->home_x;
    e->y = e->home_y + sinf(e->t * 4.0f) * 2.0f;
    float dy = py - ey;
    if (game->status == GAME_PLAYING && e->timer <= 0 &&
        fabsf(px - ex) < DIVER_SIGHT && dy > T && dy < DIVER_DEPTH &&
        clear_line(game, ex, ey, px, py)) {
      e->dir = px < ex ? -1 : 1;
      e->index = DIVER_AIMING;
      e->timer = DIVER_AIM;
      emit(game, EVENT_DIVE, ex, ey);
    }
    break;
  }
  case DIVER_AIMING:
    /* It keeps an eye on the player, and swoops at where they are when
       its cry ends. */
    e->dir = px < ex ? -1 : 1;
    if (e->timer <= 0) {
      float dx = px - ex;
      float dy = py - ey;
      float dist = fmaxf(1, sqrtf(dx * dx + dy * dy));
      e->vx = dx / dist * DIVER_SPEED;
      e->vy = dy / dist * DIVER_SPEED;
      e->index = DIVER_SWOOPING;
      /* It flies on a little past where the player was. */
      e->timer = (dist + T) / DIVER_SPEED;
    }
    break;
  case DIVER_SWOOPING: {
    float sx = e->vx * GAME_DT;
    float sy = e->vy * GAME_DT;
    if (e->timer <= 0 ||
        box_hits_tiles(game, e->x + sx, e->y + sy, e->w, e->h, false)) {
      e->index = DIVER_RETURNING;
      e->vx = 0;
      e->vy = 0;
    } else {
      e->x += sx;
      e->y += sy;
    }
    break;
  }
  default: {
    float hx = e->home_x + e->w / 2;
    float hy = e->home_y + e->h / 2;
    e->dir = hx < ex ? -1 : 1;
    if (fly_to(e, hx, hy, DIVER_RETURN * GAME_DT)) {
      e->index = DIVER_HOVERING;
      e->timer = DIVER_REST;
      e->t = 0;
    }
    break;
  }
  }
}

static void update_fish(Game *game, Entity *e) {
  if (e->index == FISH_WAITING) {
    e->x = e->home_x;
    e->y = e->home_y + sinf(e->t * 3.0f) * 1.5f;
    if (e->timer <= 0) {
      e->index = FISH_LEAPING;
      e->y = e->home_y;
      e->vy = -FISH_JUMP;
      e->dir = 1;
    }
    return;
  }

  /* It leaps through whatever is above the water, and splashes where it
     crosses the surface. */
  float cx = e->x + e->w / 2;
  bool wet =
      game_tile(game, tile_of(cx), tile_of(e->y + e->h / 2)) == TILE_WATER;
  e->vy += GRAVITY * GAME_DT;
  e->y += e->vy * GAME_DT;
  e->dir = e->vy < 0 ? 1 : -1;
  bool now_wet =
      game_tile(game, tile_of(cx), tile_of(e->y + e->h / 2)) == TILE_WATER;
  if (wet != now_wet && in_earshot(game, cx, e->y)) {
    emit(game, EVENT_SPLASH, cx, e->y + e->h / 2);
  }
  if (e->vy > 0 && e->y >= e->home_y) {
    e->y = e->home_y;
    e->vy = 0;
    e->index = FISH_WAITING;
    e->timer = FISH_REST;
    e->t = 0;
  }
}

static bool solid_at(const Game *game, int tx, int ty) {
  return tile_is_solid(game_tile(game, tx, ty));
}

/* At the centre of cell (cx, cy), picks the way a wall crawler goes next:
   round an outer corner when the surface ends, up an inner corner when a
   wall is ahead. With nothing to cling to it falls. */
static void crawler_turn(const Game *game, Entity *e, int cx, int cy) {
  if (e->dir != 0 &&
      !solid_at(game, cx + WAYS[e->count][0], cy + WAYS[e->count][1])) {
    /* The surface ended under it. The corner it went past is behind it on
       the clinging side: round it onto its far side, or fall if the
       surface has gone. */
    int bx = cx - WAYS[e->index][0] + WAYS[e->count][0];
    int by = cy - WAYS[e->index][1] + WAYS[e->count][1];
    if (solid_at(game, bx, by)) {
      int move = e->index;
      e->index = e->count;
      e->count = (move + 2) % 4;
    } else {
      e->dir = 0;
    }
  }

  if (e->dir == 0) {
    /* Spawned, or falling: cling to the first surface beside it, looking
       below first, and go along it, to the left on a floor. */
    int cling = -1;
    for (int k = 0; k < 4 && cling < 0; k++) {
      int w = (1 + k) % 4;
      if (solid_at(game, cx + WAYS[w][0], cy + WAYS[w][1])) {
        cling = w;
      }
    }
    if (cling < 0) {
      e->index = 1;
      e->count = 1;
      return;
    }
    e->count = cling;
    e->index = (cling + 1) % 4;
    e->dir = 1;
  }

  /* A wall ahead: climb it, as often as it takes in a corner. */
  for (int k = 0;
       k < 4 && solid_at(game, cx + WAYS[e->index][0], cy + WAYS[e->index][1]);
       k++) {
    int move = e->index;
    e->index = (e->count + 2) % 4;
    e->count = move;
  }
}

static void update_crawler(Game *game, Entity *e) {
  float step = CRAWLER_SPEED * GAME_DT * (e->dir == 0 ? 3.0f : 1.0f);
  int cx = tile_of(e->x + e->w / 2);
  int cy = tile_of(e->y + e->h / 2);
  if (solid_at(game, cx, cy)) {
    /* A switch block closed on it. */
    e->alive = false;
    return;
  }
  if (e->t <= GAME_DT) {
    crawler_turn(game, e, cx, cy);
  }

  /* It heads for the centre of the next cell along, which half a cell
     ahead of its own centre always lies in. */
  int nx = tile_of(e->x + e->w / 2 + (float)WAYS[e->index][0] * (T / 2 + EDGE));
  int ny = tile_of(e->y + e->h / 2 + (float)WAYS[e->index][1] * (T / 2 + EDGE));
  if (fly_to(e, ((float)nx + 0.5f) * T, ((float)ny + 0.5f) * T, step)) {
    crawler_turn(game, e, nx, ny);
  }
  if (e->y > (float)(game->level.height + 4) * T) {
    e->alive = false;
  }
}

static void update_snowball(Game *game, Entity *e) {
  float speed = SNOW_SPEED + (e->w - SNOW_MIN) * SNOW_SPEED_GROWN;
  walk(game, e, speed);
  bool grounded = fall(game, e);
  if (!grounded || e->timer > 0 || e->w >= SNOW_MAX) {
    return;
  }
  /* It grows about its bottom centre, where there is room. */
  float d = fminf(SNOW_GROW * GAME_DT, SNOW_MAX - e->w);
  if (!box_hits_tiles(game, e->x - d / 2, e->y - d, e->w + d, e->h + d - 1,
                      false)) {
    e->x -= d / 2;
    e->y -= d;
    e->w += d;
    e->h += d;
  }
}

static void update_mimic(Game *game, Entity *e) {
  if (e->index == MIMIC_HIDING) {
    return;
  }

  /* Awake, it hops after the player, in place at a ledge. */
  if (e->vy != 0) {
    float step = e->vx * GAME_DT;
    if (box_hits_tiles(game, e->x + step, e->y, e->w, e->h - 1, false)) {
      e->vx = 0;
    } else {
      e->x += step;
    }
  }
  bool grounded = fall(game, e);
  if (!grounded) {
    return;
  }
  e->vx = 0;
  if (e->timer > 0) {
    return;
  }
  if (game->status == GAME_PLAYING) {
    e->dir = game->player.x + PW / 2 < e->x + e->w / 2 ? -1 : 1;
  }
  bool safe = !ledge_ahead(game, e, 1) && !ledge_ahead(game, e, T);
  e->vx = safe ? (float)e->dir * MIMIC_SPEED : 0;
  e->vy = -MIMIC_HOP;
  e->timer = MIMIC_REST + 2.0f * MIMIC_HOP / GRAVITY;
}

/* Puts a boss back home, asleep, as it was. */
static void reset_boss(Entity *e) {
  e->alive = true;
  e->x = e->home_x;
  e->y = e->home_y;
  e->vx = 0;
  e->vy = 0;
  e->hp = GAME_BOSS_HP;
  e->index = BOSS_ASLEEP;
  e->timer = 0;
  e->dir = -1;
}

/* Has the bosses start over, for a player who died fighting, and clears
   their shockwaves. */
static void reset_bosses(Game *game) {
  for (int i = 0; i < game->entity_count; i++) {
    Entity *e = &game->entities[i];
    if (e->type == ENT_WAVE) {
      e->alive = false;
    } else if (e->type == ENT_BOSS && e->alive && !e->dying) {
      reset_boss(e);
    }
  }
  game->boss = -1;
}

static void boss_face_player(const Game *game, Entity *e) {
  float px = game->player.x + PW / 2;
  e->dir = px < e->x + e->w / 2 ? -1 : 1;
}

static int boss_phase(const Entity *e) {
  int hp = e->hp < 1 ? 1 : e->hp > GAME_BOSS_HP ? GAME_BOSS_HP : e->hp;
  return hp - 1;
}

static void update_boss(Game *game, Entity *e, int index) {
  const Player *p = &game->player;
  int phase = boss_phase(e);

  switch (e->index) {
  case BOSS_ASLEEP: {
    float dx = fabsf(p->x + PW / 2 - (e->x + e->w / 2));
    float dy = e->y + e->h - (p->y + PH);
    if (game->status == GAME_PLAYING && dx < BOSS_SIGHT && dy < BOSS_SIGHT_UP &&
        dy > -2 * T) {
      e->index = BOSS_ROARING;
      e->timer = BOSS_ROAR;
      game->boss = index;
      boss_face_player(game, e);
      emit(game, EVENT_BOSS_WAKE, e->x + e->w / 2, e->y);
    }
    fall(game, e);
    return;
  }
  case BOSS_ROARING:
  case BOSS_DAZED:
  case BOSS_HURT:
    if (e->timer <= 0) {
      e->index = BOSS_WAITING;
      e->timer = BOSS_PHASES[phase].wait;
      e->count = BOSS_PHASES[phase].leaps;
    }
    fall(game, e);
    return;
  case BOSS_WAITING: {
    boss_face_player(game, e);
    bool grounded = fall(game, e);
    if (e->timer > 0 || !grounded) {
      return;
    }
    /* Leaps to land where the player is now. */
    float air = 2.0f * BOSS_JUMP / GRAVITY;
    float dx = p->x + PW / 2 - (e->x + e->w / 2);
    e->vx = fmaxf(-BOSS_LEAP_SPEED, fminf(BOSS_LEAP_SPEED, dx / air));
    e->vy = -BOSS_JUMP;
    e->index = BOSS_LEAPING;
    e->count--;
    emit(game, EVENT_JUMP, e->x + e->w / 2, e->y + e->h);
    return;
  }
  case BOSS_LEAPING: {
    float step = e->vx * GAME_DT;
    if (box_hits_tiles(game, e->x + step, e->y, e->w, e->h - 1, false)) {
      e->vx = 0;
    } else {
      e->x += step;
    }
    /* It does not leap through a ceiling. */
    if (e->vy < 0 &&
        box_hits_tiles(game, e->x, e->y + e->vy * GAME_DT, e->w, 1, false)) {
      e->vy = 0;
    }
    bool was_falling = e->vy > 0;
    if (!fall(game, e) || !was_falling) {
      return;
    }
    e->vx = 0;
    float bottom = e->y + e->h;
    emit(game, EVENT_BOSS_SLAM, e->x + e->w / 2, bottom);
    send_wave(game, e->x, bottom, -1, BOSS_PHASES[phase].wave_speed);
    send_wave(game, e->x + e->w, bottom, 1, BOSS_PHASES[phase].wave_speed);
    if (e->count > 0) {
      e->index = BOSS_WAITING;
      e->timer = BOSS_PHASES[phase].wait;
    } else {
      e->index = BOSS_DAZED;
      e->timer = BOSS_PHASES[phase].dazed;
    }
    return;
  }
  default:
    return;
  }
}

/* The player landed on the boss: a stomp if it is dazed, otherwise a
   bounce off its head. */
static void stomp_boss(Game *game, Entity *e) {
  float ex = e->x + e->w / 2;
  if (e->index != BOSS_DAZED) {
    emit(game, EVENT_CLANK, ex, e->y);
    return;
  }

  e->hp--;
  e->vx = 0;
  if (e->hp > 0) {
    e->index = BOSS_HURT;
    e->timer = BOSS_HURT_TIME;
    game->score += SCORE_BOSS_HIT;
    GameEvent *ev = emit(game, EVENT_BOSS_HIT, ex, e->y);
    if (ev != NULL) {
      ev->value = e->hp;
      ev->combo = 1;
    }
    return;
  }

  e->dying = true;
  e->timer = GAME_BOSS_DEFEAT;
  game->score += SCORE_BOSS;
  GameEvent *ev = emit(game, EVENT_BOSS_DEFEAT, ex, e->y + e->h / 2);
  if (ev != NULL) {
    ev->value = SCORE_BOSS;
  }
  for (int i = 0; i < game->entity_count; i++) {
    if (game->entities[i].type == ENT_WAVE) {
      game->entities[i].alive = false;
    }
  }
  /* It drops the key to the way on, in the air over where it stood. */
  add_entity(game, ENT_KEY, tile_of(ex), tile_of(e->y + e->h - 1) - 1);
}

static void update_entities(Game *game) {
  for (int i = 0; i < game->entity_count; i++) {
    Entity *e = &game->entities[i];
    if (!e->alive) {
      continue;
    }

    e->t += GAME_DT;
    if (e->timer > 0) {
      e->timer -= GAME_DT;
    }

    if (e->dying) {
      if (e->timer <= 0) {
        e->alive = false;
      }
      continue;
    }

    switch (e->type) {
    case ENT_PLATFORM_H:
    case ENT_PLATFORM_V:
      update_platform(game, e);
      break;
    case ENT_WALKER:
      update_walker(game, e, WALKER_SPEED);
      break;
    case ENT_SPIKY:
      update_walker(game, e, SPIKY_SPEED);
      break;
    case ENT_BIG_WALKER:
      update_walker(game, e,
                    e->index > 1 ? BIG_WALKER_SPEED : BIG_WALKER_ANGRY_SPEED);
      break;
    case ENT_HOPPER:
      update_hopper(game, e);
      break;
    case ENT_CRUSHER:
      update_crusher(game, e);
      break;
    case ENT_TURRET:
      update_turret(game, e);
      break;
    case ENT_SHOT:
      update_shot(game, e);
      break;
    case ENT_WAVE:
      update_wave(game, e);
      break;
    case ENT_BOSS:
      update_boss(game, e, i);
      if (!e->alive) {
        /* It leapt into a pit. It has the key, so it starts over. */
        reset_boss(e);
        game->boss = -1;
      }
      break;
    case ENT_RED_WALKER:
      update_red_walker(game, e);
      break;
    case ENT_GHOST:
      update_ghost(game, e);
      break;
    case ENT_PUMPKIN:
      update_pumpkin(game, e);
      break;
    case ENT_FLAME:
      update_flame(game, e);
      break;
    case ENT_ICICLE:
      update_icicle(game, e);
      break;
    case ENT_DIVER:
      update_diver(game, e);
      break;
    case ENT_FISH:
      update_fish(game, e);
      break;
    case ENT_CRAWLER:
      update_crawler(game, e);
      break;
    case ENT_SNOWBALL:
      update_snowball(game, e);
      break;
    case ENT_MIMIC:
      update_mimic(game, e);
      break;
    case ENT_BAT: {
      float step = BAT_SPEED * GAME_DT * (float)e->dir;
      if (box_hits_tiles(game, e->x + step, e->y, e->w, e->h, false) ||
          fabsf(e->x + step - e->home_x) > BAT_RANGE) {
        e->dir = -e->dir;
      } else {
        e->x += step;
      }
      e->y = e->home_y + sinf(e->t * 4.0f) * 5.0f;
      break;
    }
    case ENT_SAW: {
      float step = SAW_SPEED * GAME_DT * (float)e->dir;
      if (box_hits_tiles(game, e->x, e->y + step, e->w, e->h, true) ||
          fabsf(e->y + step - e->home_y) > SAW_RANGE) {
        e->dir = -e->dir;
      } else {
        e->y += step;
      }
      break;
    }
    default:
      break;
    }
  }
}

/* Moves the player along with the platform they stand on. */
static void carry_player(Game *game) {
  Player *p = &game->player;
  if (p->platform < 0 || !p->on_ground) {
    return;
  }

  const Entity *e = &game->entities[p->platform];
  move_player_x(game, e->vx * GAME_DT);
  if (p->x < e->x + e->w && e->x < p->x + PW) {
    p->y = e->y - PH;
  }
}

/* Scores a stomp worth base points, doubled for each stomp in a row before
   this one without landing, and reports it. */
static void score_stomp(Game *game, int base, float x, float y) {
  Player *p = &game->player;
  p->combo++;
  int factor = 1;
  for (int i = 1; i < p->combo && factor < SCORE_COMBO_MAX; i++) {
    factor *= 2;
  }
  int points = base * factor;
  game->score += points;
  GameEvent *e = emit(game, EVENT_STOMP, x, y);
  if (e != NULL) {
    e->value = points;
    e->combo = p->combo;
  }
}

static void bounce(Game *game, float speed, bool held) {
  Player *p = &game->player;
  p->vy = -speed;
  p->jumping = held;
  p->on_ground = false;
  p->platform = -1;
  p->coyote = 0;
}

/* Moves the player out of a solid tile that has just appeared around
   them: up if there is room within two tiles, else to the nearer side. */
static void unstick_player(Game *game) {
  Player *p = &game->player;
  if (!box_hits_tiles(game, p->x, p->y, PW, PH, false)) {
    return;
  }
  for (float d = 1; d <= 2 * T; d += 1) {
    if (!box_hits_tiles(game, p->x, p->y - d, PW, PH, false)) {
      p->y -= d;
      p->vy = fminf(p->vy, 0);
      return;
    }
    for (int side = -1; side <= 1 && d <= T; side += 2) {
      if (!box_hits_tiles(game, p->x + (float)side * d, p->y, PW, PH, false)) {
        p->x += (float)side * d;
        return;
      }
    }
  }
}

/* Swaps the switch blocks: the solid ones open and the open ones close. */
static void swap_switches(Game *game) {
  Level *level = &game->level;
  for (int y = 0; y < level->height; y++) {
    for (int x = 0; x < level->width; x++) {
      unsigned char *t = &level->tiles[y][x];
      if (*t == TILE_RED_SOLID) {
        *t = TILE_RED_OPEN;
      } else if (*t == TILE_RED_OPEN) {
        *t = TILE_RED_SOLID;
      } else if (*t == TILE_BLUE_SOLID) {
        *t = TILE_BLUE_OPEN;
      } else if (*t == TILE_BLUE_OPEN) {
        *t = TILE_BLUE_SOLID;
      }
    }
  }
  game->swapped = !game->swapped;
  for (int i = 0; i < game->entity_count; i++) {
    if (game->entities[i].type == ENT_LEVER) {
      game->entities[i].index = game->swapped;
    }
  }

  const Player *p = &game->player;
  GameEvent *e = emit(game, EVENT_SWAP, p->x + PW / 2, p->y + PH / 2);
  if (e != NULL) {
    e->value = game->swapped;
  }
  unstick_player(game);
}

/* Counts down a button's swap, and swaps back when it runs out. */
static void update_switch_timer(Game *game) {
  if (game->switch_timer <= 0) {
    return;
  }
  float before = ceilf(game->switch_timer);
  game->switch_timer -= GAME_DT;
  if (game->switch_timer <= 0) {
    game->switch_timer = 0;
    swap_switches(game);
    return;
  }
  float after = ceilf(game->switch_timer);
  if (after != before) {
    const Player *p = &game->player;
    GameEvent *e = emit(game, EVENT_TICK, p->x + PW / 2, p->y);
    if (e != NULL) {
      e->value = (int)after;
    }
  }
}

/* Reveals the fake wall at (x, y) and every fake wall joined to it. */
static void reveal_fake_wall(Game *game, int x, int y) {
  static int stack[LEVEL_MAX_WIDTH * LEVEL_MAX_HEIGHT][2];
  Level *level = &game->level;
  int top = 0;
  level->tiles[y][x] = TILE_FAKE_SEEN;
  stack[top][0] = x;
  stack[top++][1] = y;

  while (top > 0) {
    top--;
    int cx = stack[top][0];
    int cy = stack[top][1];
    static const int DIRS[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    for (int d = 0; d < 4; d++) {
      int nx = cx + DIRS[d][0];
      int ny = cy + DIRS[d][1];
      if (nx >= 0 && nx < level->width && ny >= 0 && ny < level->height &&
          level->tiles[ny][nx] == TILE_FAKE) {
        level->tiles[ny][nx] = TILE_FAKE_SEEN;
        stack[top][0] = nx;
        stack[top++][1] = ny;
      }
    }
  }

  game->secrets++;
  emit(game, EVENT_SECRET, ((float)x + 0.5f) * T, ((float)y + 0.5f) * T);
}

static void check_fake_walls(Game *game) {
  const Player *p = &game->player;
  for (int ty = tile_of(p->y); ty <= tile_of(p->y + PH - EDGE); ty++) {
    for (int tx = tile_of(p->x); tx <= tile_of(p->x + PW - EDGE); tx++) {
      if (game_tile(game, tx, ty) == TILE_FAKE) {
        reveal_fake_wall(game, tx, ty);
      }
    }
  }
}

/* falling is whether the player was coming down when the step's touches
   began: a stomp sends them up, and another enemy under their feet in the
   same step is stomped too rather than hurting them. */
static void touch_entity(Game *game, Entity *e, float prev_bottom, bool falling,
                         const GameInput *input) {
  Player *p = &game->player;
  float ex = e->x + e->w / 2;
  float ey = e->y + e->h / 2;

  switch (e->type) {
  case ENT_COIN:
    e->alive = false;
    game->coins++;
    game->score += SCORE_COIN;
    emit(game, EVENT_COIN, ex, ey);
    break;
  case ENT_GEM:
    e->alive = false;
    game->gems |= 1u << e->index;
    game->score += SCORE_GEM;
    emit(game, EVENT_GEM, ex, ey);
    break;
  case ENT_HEART:
    if (p->hp < GAME_MAX_HP) {
      e->alive = false;
      p->hp++;
      emit(game, EVENT_HEART, ex, ey);
    }
    break;
  case ENT_KEY:
    e->alive = false;
    game->keys++;
    emit(game, EVENT_KEY, ex, ey);
    break;
  case ENT_FOOD:
    e->alive = false;
    game->score += SCORE_FOOD;
    emit(game, EVENT_FOOD, ex, ey);
    break;
  case ENT_SPRING:
    if (p->vy > 0 && prev_bottom <= e->y + 3) {
      p->y = e->y - PH;
      bounce(game, SPRING_SPEED, false);
      e->timer = 0.25f;
      emit(game, EVENT_SPRING, ex, e->y);
    }
    break;
  case ENT_CHECKPOINT:
    if (e->index == 0) {
      for (int i = 0; i < game->entity_count; i++) {
        if (game->entities[i].type == ENT_CHECKPOINT) {
          game->entities[i].index = 0;
        }
      }
      e->index = 1;
      game->respawn_x = ex - PW / 2;
      game->respawn_y = e->y + e->h - PH;
      emit(game, EVENT_CHECKPOINT, ex, e->y);
    }
    break;
  case ENT_DOOR:
  case ENT_SECRET_DOOR:
    game->status = GAME_WON;
    game->status_time = 0;
    p->vx = 0;
    if (e->type == ENT_SECRET_DOOR) {
      game->secret_exit = true;
      emit(game, EVENT_SECRET, ex, ey);
    }
    emit(game, EVENT_WIN, ex, ey);
    break;
  case ENT_BOSS:
    if (falling && prev_bottom <= e->y + 8) {
      p->y = e->y - PH;
      bool hit = e->index == BOSS_DAZED;
      stomp_boss(game, e);
      bounce(game, hit ? STOMP_BOUNCE_HELD * 1.1f : STOMP_BOUNCE, input->jump);
    } else if (e->index != BOSS_HURT && e->index != BOSS_ASLEEP) {
      hurt(game, ex);
    }
    break;
  case ENT_WAVE:
    e->alive = false;
    hurt(game, ex);
    break;
  case ENT_BIG_WALKER:
    if (falling && prev_bottom <= e->y + 6) {
      e->index--;
      p->y = e->y - PH;
      bounce(game, input->jump ? STOMP_BOUNCE_HELD : STOMP_BOUNCE, input->jump);
      if (e->index <= 0) {
        e->dying = true;
        e->timer = DYING_TIME;
        score_stomp(game, SCORE_BIG_STOMP, ex, e->y);
      } else {
        /* Squashed for a moment, then angrier. */
        e->timer = 0.3f;
        score_stomp(game, SCORE_STOMP, ex, e->y);
      }
    } else {
      hurt(game, ex);
    }
    break;
  case ENT_LEVER:
    e->timer = LEVER_TIME;
    emit(game, EVENT_SWITCH, ex, ey);
    if (game->has_switches) {
      /* A lever's swap lasts: it ends a button's countdown. */
      game->switch_timer = 0;
      swap_switches(game);
    } else {
      e->index = !e->index;
    }
    break;
  case ENT_BUTTON:
    emit(game, EVENT_SWITCH, ex, ey);
    if (game->has_switches) {
      /* Pressed again while counting down, it starts the count again. */
      if (game->switch_timer <= 0) {
        swap_switches(game);
      }
      game->switch_timer = GAME_BUTTON_TIME;
    }
    break;
  case ENT_CRUSHER:
    hurt(game, ex);
    break;
  case ENT_SHOT:
    /* A shot from above is stomped, popping it; from any side it hurts. */
    if (falling && prev_bottom <= e->y + 4) {
      e->alive = false;
      p->y = e->y - PH;
      bounce(game, input->jump ? STOMP_BOUNCE_HELD : STOMP_BOUNCE, input->jump);
      score_stomp(game, SCORE_SHOT, ex, e->y);
    } else {
      e->alive = false;
      hurt(game, ex);
    }
    break;
  case ENT_FLAME:
    /* Unlit, its box has no height, but a player crossing its base still
       overlaps it. */
    if (e->h > 0) {
      hurt(game, ex);
    }
    break;
  case ENT_ICICLE:
    /* Gone, it is only waiting to grow back. */
    if (e->index != ICICLE_GONE) {
      hurt(game, ex);
    }
    break;
  case ENT_SNOWBALL:
    if (falling && prev_bottom <= e->y + 6) {
      p->y = e->y - PH;
      bounce(game, input->jump ? STOMP_BOUNCE_HELD : STOMP_BOUNCE, input->jump);
      score_stomp(game, SCORE_STOMP, ex, e->y);
      if (e->w >= SNOW_BIG) {
        /* Knocked back down to a small one, squashed for a moment. */
        float bottom = e->y + e->h;
        e->x = ex - SNOW_MIN / 2;
        e->y = bottom - SNOW_MIN;
        e->w = SNOW_MIN;
        e->h = SNOW_MIN;
        e->timer = 0.3f;
      } else {
        e->dying = true;
        e->timer = DYING_TIME;
      }
    } else {
      hurt(game, ex);
    }
    break;
  case ENT_MIMIC:
    if (falling && prev_bottom <= e->y + 6) {
      e->dying = true;
      e->timer = DYING_TIME;
      p->y = e->y - PH;
      bounce(game, input->jump ? STOMP_BOUNCE_HELD : STOMP_BOUNCE, input->jump);
      score_stomp(game, SCORE_STOMP, ex, e->y);
      /* The coin it was hiding pops out above where it was beaten. */
      add_entity(game, ENT_COIN, tile_of(ex), tile_of(e->y) - 1);
    } else {
      if (e->index == MIMIC_HIDING) {
        e->index = MIMIC_AWAKE;
        e->timer = MIMIC_REST;
        e->dir = p->x + PW / 2 < ex ? -1 : 1;
        emit(game, EVENT_BITE, ex, ey);
      }
      hurt(game, ex);
    }
    break;
  case ENT_CRAWLER:
    hurt(game, ex);
    break;
  case ENT_WALKER:
  case ENT_HOPPER:
  case ENT_BAT:
  case ENT_TURRET:
  case ENT_RED_WALKER:
  case ENT_GHOST:
  case ENT_PUMPKIN:
  case ENT_DIVER:
  case ENT_FISH:
    if (falling && prev_bottom <= e->y + 6) {
      e->dying = true;
      e->timer = DYING_TIME;
      p->y = e->y - PH;
      bounce(game, input->jump ? STOMP_BOUNCE_HELD : STOMP_BOUNCE, input->jump);
      score_stomp(game, SCORE_STOMP, ex, e->y);
    } else {
      hurt(game, ex);
    }
    break;
  case ENT_SPIKY:
  case ENT_SAW:
    hurt(game, ex);
    break;
  case ENT_PLATFORM_H:
  case ENT_PLATFORM_V:
  case ENT_DECOR:
    break;
  }
}

static void check_spikes(Game *game) {
  Player *p = &game->player;
  for (int ty = tile_of(p->y); ty <= tile_of(p->y + PH - EDGE); ty++) {
    for (int tx = tile_of(p->x); tx <= tile_of(p->x + PW - EDGE); tx++) {
      if (game_tile(game, tx, ty) != TILE_SPIKES) {
        continue;
      }

      float sx = (float)tx * T;
      float sy = (float)ty * T;
      if (overlaps(p->x, p->y, PW, PH, sx + 2, sy + 9, T - 4, T - 9)) {
        hurt(game, sx + T / 2);
        return;
      }
    }
  }
}

static void step_playing(Game *game, const GameInput *input) {
  Player *p = &game->player;
  game->time += GAME_DT;

  update_switch_timer(game);
  update_entities(game);
  carry_player(game);

  float prev_bottom = p->y + PH;
  update_player(game, input);

  bool falling = p->vy > 0;
  for (int i = 0; i < game->entity_count && game->status == GAME_PLAYING; i++) {
    Entity *e = &game->entities[i];
    bool touching = e->alive && !e->dying &&
                    overlaps(p->x, p->y, PW, PH, e->x, e->y, e->w, e->h);
    /* Switches act once each time the player steps onto them. */
    bool once = e->type == ENT_LEVER || e->type == ENT_BUTTON;
    if (touching && !(once && e->touching)) {
      touch_entity(game, e, prev_bottom, falling, input);
    }
    e->touching = touching;
  }

  if (game->status == GAME_PLAYING) {
    check_spikes(game);
    check_fake_walls(game);
  }

  if (game->status == GAME_PLAYING &&
      p->y > (float)(game->level.height + 2) * T) {
    die(game, false);
  }
}

void game_step(Game *game, const GameInput *input) {
  game->event_count = 0;
  game->bump_time += GAME_DT;
  Player *p = &game->player;

  switch (game->status) {
  case GAME_PLAYING:
    step_playing(game, input);
    break;
  case GAME_DEAD:
    game->status_time += GAME_DT;
    update_entities(game);
    p->vy += GRAVITY * GAME_DT;
    p->y += p->vy * GAME_DT;
    p->jump_held = input->jump;
    if (game->status_time >= GAME_RESPAWN_DELAY && game->lives == 0) {
      game->status = GAME_OVER;
      game->status_time = 0;
      emit(game, EVENT_GAME_OVER, p->x + PW / 2, p->y + PH / 2);
    } else if (game->status_time >= GAME_RESPAWN_DELAY) {
      place_player(game);
      reset_bosses(game);
      p->invulnerable = RESPAWN_SAFE_TIME;
      game->status = GAME_PLAYING;
      emit(game, EVENT_RESPAWN, p->x + PW / 2, p->y + PH / 2);
    }
    break;
  case GAME_WON:
  case GAME_OVER:
    game->status_time += GAME_DT;
    update_entities(game);
    break;
  }
}
