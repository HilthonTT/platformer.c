#include "game.h"
#include "level.h"
#include "levels.h"
#include "test.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

/* A rough check that every built-in level can be finished: from the start,
   flood the cells the player could stand in, joined when one is within a
   jump of another, and expect the door and every gem to be in reach. A cell
   between two walls at most SHAFT_WIDTH apart counts as one to stand in,
   since wall jumps climb such a shaft. It ignores ceilings, so it catches
   gaps that are too wide or ledges that are too high, not every mistake. */

enum {
  JUMP_RISE = 3,
  SPRING_RISE = 8,
  JUMP_REACH = 4,
  SHAFT_WIDTH = 4,
};

static Level level;
static bool stand[LEVEL_MAX_HEIGHT][LEVEL_MAX_WIDTH];
static bool spring[LEVEL_MAX_HEIGHT][LEVEL_MAX_WIDTH];
static bool reached[LEVEL_MAX_HEIGHT][LEVEL_MAX_WIDTH];

/* Switch blocks are open one way or the other, so they never block the
   way, but either kind can be stood on. */
static bool is_switch(Tile tile) {
  return tile == TILE_RED_SOLID || tile == TILE_RED_OPEN ||
         tile == TILE_BLUE_SOLID || tile == TILE_BLUE_OPEN;
}

static bool blocked(int x, int y) {
  Tile tile = level_tile(&level, x, y);
  return tile != TILE_LOCK && !is_switch(tile) && tile_is_solid(tile);
}

static bool supports(int x, int y) {
  Tile tile = level_tile(&level, x, y);
  return blocked(x, y) || tile_is_one_way(tile) || tile == TILE_LADDER ||
         is_switch(tile);
}

static bool stops(int x, int y) {
  return blocked(x, y) || level_tile(&level, x, y) == TILE_STOP;
}

static void mark(int x, int y) {
  if (x >= 0 && x < level.width && y >= 0 && y < level.height) {
    stand[y][x] = true;
  }
}

static void mark_platform_paths(void) {
  for (int i = 0; i < level.spawn_count; i++) {
    const Spawn *s = &level.spawns[i];
    if (s->type == SPAWN_PLATFORM_H) {
      int left = s->x;
      while (left > 0 && !stops(left - 1, s->y)) {
        left--;
      }
      int right = s->x + 2;
      while (right < level.width - 1 && !stops(right + 1, s->y)) {
        right++;
      }
      for (int x = left; x <= right; x++) {
        mark(x, s->y - 1);
      }
    } else if (s->type == SPAWN_PLATFORM_V) {
      int top = s->y;
      while (top > 0 && !stops(s->x, top - 1) && !stops(s->x + 2, top - 1)) {
        top--;
      }
      int bottom = s->y;
      while (bottom < level.height - 1 && !stops(s->x, bottom + 1) &&
             !stops(s->x + 2, bottom + 1)) {
        bottom++;
      }
      for (int y = top; y <= bottom; y++) {
        for (int x = s->x; x <= s->x + 2; x++) {
          mark(x, y - 1);
        }
      }
    } else if (s->type == SPAWN_SPRING) {
      spring[s->y][s->x] = true;
    }
  }
}

/* Whether (x, y) is open and has walls on both sides no more than
   SHAFT_WIDTH cells apart, inside the map's height. */
static bool in_shaft(int x, int y) {
  if (blocked(x, y) || y < 0 || y >= level.height) {
    return false;
  }

  int left = x;
  while (!blocked(left - 1, y)) {
    left--;
  }
  int right = x;
  while (!blocked(right + 1, y)) {
    right++;
  }
  return right - left + 1 <= SHAFT_WIDTH;
}

static void find_standing_cells(void) {
  memset(stand, 0, sizeof(stand));
  memset(spring, 0, sizeof(spring));

  for (int y = 0; y < level.height; y++) {
    for (int x = 0; x < level.width; x++) {
      Tile tile = level_tile(&level, x, y);
      if (blocked(x, y) || tile == TILE_SPIKES) {
        continue;
      }
      if (supports(x, y + 1) || tile == TILE_LADDER || tile == TILE_WATER ||
          in_shaft(x, y)) {
        stand[y][x] = true;
      }
    }
  }

  mark_platform_paths();
}

/* Whether no wall stands in column x from row top down to row bottom. */
static bool column_clear(int x, int top, int bottom) {
  for (int y = top; y <= bottom; y++) {
    if (blocked(x, y)) {
      return false;
    }
  }
  return true;
}

/* Whether no wall stands in row y between columns a and b. */
static bool row_clear(int y, int a, int b) {
  for (int x = a < b ? a : b; x <= (a < b ? b : a); x++) {
    if (blocked(x, y)) {
      return false;
    }
  }
  return true;
}

/* Whether a jump or fall from (sx, sy) to (tx, ty) gets past the walls in
   between: the player rises in its own column to some row no higher than
   the jump allows, crosses along that row, and drops into the target. */
static bool path_clear(int sx, int sy, int tx, int ty, int max_rise) {
  int low = sy < ty ? sy : ty;
  for (int r = low; r >= sy - max_rise; r--) {
    if (column_clear(sx, r, sy) && row_clear(r, sx, tx) &&
        column_clear(tx, r, ty)) {
      return true;
    }
  }
  return false;
}

static bool can_move(int sx, int sy, int tx, int ty) {
  int dx = abs(tx - sx);
  int rise = sy - ty;
  int max_rise = spring[sy][sx] ? SPRING_RISE : JUMP_RISE;
  if (rise > 0) {
    return rise <= max_rise && dx <= JUMP_REACH &&
           path_clear(sx, sy, tx, ty, max_rise);
  }

  return dx <= JUMP_REACH - rise && path_clear(sx, sy, tx, ty, max_rise);
}

static void flood(void) {
  static int queue[LEVEL_MAX_WIDTH * LEVEL_MAX_HEIGHT][2];
  memset(reached, 0, sizeof(reached));

  int head = 0;
  int tail = 0;
  reached[level.start_y][level.start_x] = true;
  queue[tail][0] = level.start_x;
  queue[tail++][1] = level.start_y;
  stand[level.start_y][level.start_x] = true;

  while (head < tail) {
    int sx = queue[head][0];
    int sy = queue[head++][1];

    for (int ty = 0; ty < level.height; ty++) {
      for (int tx = 0; tx < level.width; tx++) {
        if (stand[ty][tx] && !reached[ty][tx] && can_move(sx, sy, tx, ty)) {
          reached[ty][tx] = true;
          queue[tail][0] = tx;
          queue[tail++][1] = ty;
        }
      }
    }
  }
}

/* Whether the player can touch the cell (x, y) from somewhere reachable. */
static bool touchable(int x, int y) {
  for (int sy = y; sy <= y + JUMP_RISE && sy < level.height; sy++) {
    for (int sx = x - JUMP_REACH; sx <= x + JUMP_REACH; sx++) {
      if (sx >= 0 && sx < level.width && reached[sy][sx]) {
        return true;
      }
    }
  }

  return false;
}

static void test_every_level_parses(void) {
  EXPECT(levels_count() >= 8);
  EXPECT(levels_get(-1) == NULL);
  EXPECT(levels_get(levels_count()) == NULL);

  for (int i = 0; i < levels_count(); i++) {
    const char *err = "";
    bool ok = level_parse(&level, levels_get(i), &err);
    if (!ok) {
      fprintf(stderr, "  level %d: %s\n", i + 1, err);
    }
    EXPECT(ok);
    EXPECT(strcmp(level.title, "Untitled") != 0);
    EXPECT_EQ(level.gem_count, 3);
    EXPECT(level.par > 0);
    EXPECT(level.height * TILE_SIZE >= 15 * TILE_SIZE);
  }
}

static void test_every_level_has_keys_for_its_locks(void) {
  for (int i = 0; i < levels_count(); i++) {
    EXPECT(level_parse(&level, levels_get(i), NULL));
    int keys = 0;
    int locks = 0;
    /* A boss drops a key when it is beaten. */
    for (int s = 0; s < level.spawn_count; s++) {
      keys += level.spawns[s].type == SPAWN_KEY ||
              level.spawns[s].type == SPAWN_BOSS;
    }
    for (int y = 0; y < level.height; y++) {
      for (int x = 0; x < level.width; x++) {
        locks += level.tiles[y][x] == TILE_LOCK;
      }
    }
    EXPECT(keys >= locks);
  }
}

static void test_every_level_looks_finishable(void) {
  for (int i = 0; i < levels_count(); i++) {
    EXPECT(level_parse(&level, levels_get(i), NULL));
    find_standing_cells();
    flood();

    for (int s = 0; s < level.spawn_count; s++) {
      const Spawn *spawn = &level.spawns[s];
      if (spawn->type != SPAWN_DOOR && spawn->type != SPAWN_GEM &&
          spawn->type != SPAWN_KEY && spawn->type != SPAWN_SECRET_DOOR) {
        continue;
      }

      bool ok = touchable(spawn->x, spawn->y);
      if (!ok) {
        fprintf(stderr, "  level %d: cannot reach (%d, %d)\n", i + 1, spawn->x,
                spawn->y);
      }
      EXPECT(ok);
    }
  }
}

/* Plays each level for a while with no input: nothing should crash and the
   player should not die just standing at the start. */
static void test_every_level_is_safe_at_the_start(void) {
  static Game game;
  GameInput none = {0};

  for (int i = 0; i < levels_count(); i++) {
    EXPECT(level_parse(&level, levels_get(i), NULL));
    game_init(&game, &level);
    for (int step = 0; step < 600; step++) {
      game_step(&game, &none);
    }
    EXPECT_EQ(game.deaths, 0);
    EXPECT(game.player.on_ground);
  }
}

static bool is_stamp(char c) {
  return isdigit((unsigned char)c) || strchr("ABCDEG", c) != NULL;
}

/* Whether something on the map or the back layer closes off a pipe end or
   a waterfall's top at (x, y): ground, a block, back ground, a stamp (such
   as an outflow) or the edge of the map. */
static bool closes_off(int x, int y) {
  if (x < 0 || x >= level.width || y < 0 || y >= level.height) {
    return true;
  }
  char c = level_back_char(&level, x, y);
  return tile_is_solid(level.tiles[y][x]) || c == '#' || is_stamp(c);
}

/* Scenery on the back layer stands on something: a solid or one-way tile,
   back ground, a crate, or the rest of its own trunk. Nothing floats. */
static void test_no_scenery_floats(void) {
  for (int i = 0; i < levels_count(); i++) {
    EXPECT(level_parse(&level, levels_get(i), NULL));
    for (int y = 0; y < level.height; y++) {
      for (int x = 0; x < level.width; x++) {
        char c = level_back_char(&level, x, y);
        /* Leaves, branches, pipes, waterfalls and chains may hang; stamps
           are several tiles wide and checked when the levels are made. */
        if (c == 0 || strchr(" #@%-pZj", c) != NULL || is_stamp(c)) {
          continue;
        }
        char below = level_back_char(&level, x, y + 1);
        Tile under = y + 1 < level.height ? level.tiles[y + 1][x] : TILE_EMPTY;
        bool ok = tile_is_solid(under) || tile_is_one_way(under) ||
                  below == '#' || below == 'X' ||
                  ((c == 'I' || c == 'i') && (below == 'I' || below == 'i'));
        if (!ok) {
          fprintf(stderr, "  level %d: '%c' floats at (%d, %d)\n", i + 1, c, x,
                  y);
        }
        EXPECT(ok);
      }
    }
  }
}

/* A pipe ends in the ground, a wall, an outflow or past the edge of the
   map, not in mid-air. */
static void test_no_pipe_ends_in_the_air(void) {
  for (int i = 0; i < levels_count(); i++) {
    EXPECT(level_parse(&level, levels_get(i), NULL));
    for (int y = 0; y < level.height; y++) {
      for (int x = 0; x < level.width; x++) {
        if (level_back_char(&level, x, y) != 'p') {
          continue;
        }
        static const int DIRS[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
        int joins = 0;
        int dx = 0;
        int dy = 0;
        for (int d = 0; d < 4; d++) {
          if (level_back_char(&level, x + DIRS[d][0], y + DIRS[d][1]) == 'p') {
            joins++;
            dx = DIRS[d][0];
            dy = DIRS[d][1];
          }
        }
        if (joins != 1) {
          continue;
        }
        bool ok = closes_off(x - dx, y - dy);
        if (!ok) {
          fprintf(stderr, "  level %d: pipe ends in the air at (%d, %d)\n",
                  i + 1, x, y);
        }
        EXPECT(ok);
      }
    }
  }
}

/* A waterfall pours from something and lands in water or on ground. */
static void test_waterfalls_have_a_source(void) {
  for (int i = 0; i < levels_count(); i++) {
    EXPECT(level_parse(&level, levels_get(i), NULL));
    for (int y = 0; y < level.height; y++) {
      for (int x = 0; x < level.width; x++) {
        if (level_back_char(&level, x, y) != 'Z') {
          continue;
        }
        bool top = level_back_char(&level, x, y - 1) != 'Z';
        bool bottom = level_back_char(&level, x, y + 1) != 'Z';
        bool ok = (!top || closes_off(x, y - 1)) &&
                  (!bottom || closes_off(x, y + 1) ||
                   level_tile(&level, x, y + 1) == TILE_WATER);
        if (!ok) {
          fprintf(stderr,
                  "  level %d: waterfall hangs in the air at (%d, %d)\n", i + 1,
                  x, y);
        }
        EXPECT(ok);
      }
    }
  }
}

/* Small scenery is not put where the map or an object covers it. Trunks,
   pipes, chains and the like may pass behind things; stamps are checked
   when the levels are made. */
static void test_no_scenery_is_covered(void) {
  for (int i = 0; i < levels_count(); i++) {
    EXPECT(level_parse(&level, levels_get(i), NULL));
    for (int y = 0; y < level.height; y++) {
      for (int x = 0; x < level.width; x++) {
        char c = level_back_char(&level, x, y);
        if (c == ' ' || strchr("#@%-IipZj", c) != NULL || is_stamp(c)) {
          continue;
        }
        char over = level_cell_char(&level, x, y);
        bool ok = over == ' ' || over == '.';
        if (!ok) {
          fprintf(stderr, "  level %d: '%c' is behind '%c' at (%d, %d)\n",
                  i + 1, c, over, x, y);
        }
        EXPECT(ok);
      }
    }
  }
}

/* Water on the bottom row would let the player sink out of the map. */
static void test_every_pool_has_a_floor(void) {
  for (int i = 0; i < levels_count(); i++) {
    EXPECT(level_parse(&level, levels_get(i), NULL));
    for (int x = 0; x < level.width; x++) {
      bool ok = level_tile(&level, x, level.height - 1) != TILE_WATER;
      if (!ok) {
        fprintf(stderr, "  level %d: water without a floor at x %d\n", i + 1,
                x);
      }
      EXPECT(ok);
    }
  }
}

/* Saved progress and ghosts find built-in levels by levels_key, so it must
   never change: a changed key loses players' records and locks the levels
   after it. */
static void test_level_keys_are_stable(void) {
  EXPECT(levels_key(-1) == 0);
  EXPECT(levels_key(levels_count()) == 0);
  EXPECT(levels_name(levels_count()) == NULL);

  /* The keys version 1.0.0 saved progress under. */
  EXPECT(strcmp(levels_name(0), "01-first-steps") == 0);
  EXPECT(levels_key(0) == 0xeb1faaa74847c4d7ULL);
  EXPECT(strcmp(levels_name(11), "12-shadow-spire") == 0);
  EXPECT(levels_key(11) == 0xdc09597367bdfab4ULL);

  for (int i = 0; i < levels_count(); i++) {
    EXPECT(levels_key(i) != 0);
    for (int j = 0; j < i; j++) {
      EXPECT(levels_key(i) != levels_key(j));
    }
  }
}

/* Each bonus level is unlocked by exactly one level's secret exit, and
   every secret exit leads to a bonus level. */
static void test_secret_exits_lead_to_bonus_levels(void) {
  for (int i = 0; i < levels_count(); i++) {
    EXPECT(level_parse(&level, levels_get(i), NULL));
    int exits = 0;
    for (int s = 0; s < level.spawn_count; s++) {
      exits += level.spawns[s].type == SPAWN_SECRET_DOOR;
    }
    int target = levels_secret_target(i);
    bool ok = (exits > 0) == (level.secret[0] != '\0') &&
              (exits == 0 || (target >= 0 && levels_is_bonus(target)));
    if (!ok) {
      fprintf(stderr, "  level %d: secret exit and header do not match\n",
              i + 1);
    }
    EXPECT(ok);

    if (levels_is_bonus(i)) {
      int sources = 0;
      for (int j = 0; j < levels_count(); j++) {
        sources += levels_secret_target(j) == i;
      }
      EXPECT_EQ(sources, 1);
      EXPECT(!levels_is_bonus(levels_secret_source(i)));
    }
  }

  /* Bonus levels come after the rest, so level numbers stay put. */
  for (int i = 1; i < levels_count(); i++) {
    EXPECT(!levels_is_bonus(i - 1) || levels_is_bonus(i));
  }
}

int main(void) {
  RUN_TEST(test_every_level_parses);
  RUN_TEST(test_every_level_has_keys_for_its_locks);
  RUN_TEST(test_every_level_looks_finishable);
  RUN_TEST(test_every_level_is_safe_at_the_start);
  RUN_TEST(test_every_pool_has_a_floor);
  RUN_TEST(test_no_scenery_floats);
  RUN_TEST(test_no_scenery_is_covered);
  RUN_TEST(test_no_pipe_ends_in_the_air);
  RUN_TEST(test_waterfalls_have_a_source);
  RUN_TEST(test_level_keys_are_stable);
  RUN_TEST(test_secret_exits_lead_to_bonus_levels);

  return TEST_REPORT();
}
