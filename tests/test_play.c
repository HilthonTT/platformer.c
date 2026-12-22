#include "game.h"
#include "levels.h"
#include "test.h"

#include <math.h>
#include <stdint.h>

/* Plays every built-in level with random buttons, from random places, and
   checks what must hold whatever the player does. */

enum {
  RUNS = 6,
  RUN_STEPS = 30 * 120,
};

static Level level;
static Game game;
static uint32_t seed;

/* The same numbers on every system, so a failure can be repeated. */
static int random_below(int n) {
  seed = seed * 1664525u + 1013904223u;
  return (int)((seed >> 16) % (uint32_t)n);
}

/* Stands the player on some ground picked at random. */
static void place_player(void) {
  for (int tries = 0; tries < 500; tries++) {
    int x = random_below(level.width);
    int y = random_below(level.height);
    if (level_tile(&level, x, y) == TILE_EMPTY &&
        level_tile(&level, x, y - 1) == TILE_EMPTY &&
        tile_is_solid(level_tile(&level, x, y + 1))) {
      game.player.x = (float)(x * TILE_SIZE + 3);
      game.player.y = (float)((y + 1) * TILE_SIZE - PLAYER_HEIGHT);
      return;
    }
  }
}

static GameInput random_input(void) {
  int way = random_below(8);
  return (GameInput){
      .left = way < 2,
      .right = way > 2,
      .up = random_below(4) == 0,
      .down = random_below(6) == 0,
      .jump = random_below(2) == 0,
  };
}

static bool inside_a_tile(void) {
  const Player *p = &game.player;
  const float in = 0.05f;
  const float size = (float)TILE_SIZE;
  int x1 = (int)floorf((p->x + (float)PLAYER_WIDTH - in) / size);
  int y1 = (int)floorf((p->y + (float)PLAYER_HEIGHT - in) / size);
  for (int y = (int)floorf((p->y + in) / size); y <= y1; y++) {
    for (int x = (int)floorf((p->x + in) / size); x <= x1; x++) {
      if (tile_is_solid(game_tile(&game, x, y))) {
        return true;
      }
    }
  }
  return false;
}

static bool state_is_sound(void) {
  const Player *p = &game.player;
  return isfinite(p->x) && isfinite(p->y) && p->hp >= 0 &&
         p->hp <= GAME_MAX_HP && game.keys >= 0 && game.entity_count >= 0 &&
         game.entity_count <= GAME_MAX_ENTITIES &&
         (game.status != GAME_PLAYING || !inside_a_tile());
}

static void test_random_play_keeps_the_game_sound(void) {
  for (int i = 0; i < levels_count(); i++) {
    EXPECT(level_parse(&level, levels_get(i), NULL));
    for (int run = 0; run < RUNS; run++) {
      seed = (uint32_t)(i * 1000 + run);
      game_init(&game, &level);
      place_player();
      GameInput input = {0};
      int hold = 0;
      int step = 0;
      while (step < RUN_STEPS && state_is_sound()) {
        if (--hold <= 0) {
          input = random_input();
          hold = 5 + random_below(60);
        }
        game_step(&game, &input);
        step++;
      }
      if (step < RUN_STEPS) {
        fprintf(stderr, "%s, run %d: wrong after step %d, at %.1f, %.1f\n",
                levels_name(i), run, step, (double)game.player.x,
                (double)game.player.y);
      }
      EXPECT_EQ(step, RUN_STEPS);
    }
  }
}

int main(void) {
  RUN_TEST(test_random_play_keeps_the_game_sound);

  return TEST_REPORT();
}
