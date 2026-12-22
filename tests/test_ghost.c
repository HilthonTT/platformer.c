#include "ghost.h"
#include "test.h"

#include <math.h>

static Level level;
static Game game;
static Ghost ghost;
static Ghost copy;
static char text[GHOST_TEXT_MAX];

static void start(void) {
  EXPECT(level_parse(&level,
                     "---\n"
                     "P          D\n"
                     "############\n",
                     NULL));
  game_init(&game, &level);
  ghost_clear(&ghost);
}

static void run(GameInput input, int steps) {
  for (int i = 0; i < steps; i++) {
    game_step(&game, &input);
    ghost_record(&ghost, &game);
  }
}

static void test_records_at_a_steady_rate(void) {
  start();
  ghost_record(&ghost, &game);
  EXPECT_EQ(ghost.count, 1);
  run((GameInput){.right = true}, 120);
  /* One second of game time at four steps a sample. */
  EXPECT(abs(ghost.count - 31) <= 1);
  EXPECT((ghost.frames[ghost.count - 1].flags & GHOST_WALKING) != 0);
}

static void test_playback_follows_the_path(void) {
  start();
  run((GameInput){.right = true}, 120);

  float x;
  float y;
  unsigned flags;
  EXPECT(ghost_at(&ghost, 0, &x, &y, &flags));
  EXPECT(fabsf(x - (float)ghost.frames[0].x) < 0.01f);
  EXPECT(ghost_at(&ghost, game.time - GHOST_INTERVAL, &x, &y, &flags));
  EXPECT(fabsf(x - game.player.x) < 8.0f);
  EXPECT(!ghost_at(&ghost, game.time + 1.0f, &x, &y, &flags));
  EXPECT(!ghost_at(&ghost, -1.0f, &x, &y, &flags));
}

static void test_pauses_while_dead(void) {
  EXPECT(level_parse(&level,
                     "---\n"
                     "P    D\n"
                     "#  ###\n",
                     NULL));
  game_init(&game, &level);
  ghost_clear(&ghost);
  run((GameInput){.right = true}, 20);
  for (int i = 0; i < 400 && game.status != GAME_DEAD; i++) {
    run((GameInput){0}, 1);
  }
  EXPECT_EQ(game.status, GAME_DEAD);
  int before = ghost.count;
  run((GameInput){0}, (int)(GAME_RESPAWN_DELAY / GAME_DT) - 2);
  EXPECT_EQ(game.status, GAME_DEAD);
  EXPECT_EQ(ghost.count, before);
}

static void test_round_trip(void) {
  start();
  run((GameInput){.right = true, .jump = true}, 90);
  EXPECT(ghost_format(&ghost, text, sizeof(text)));
  EXPECT(ghost_parse(&copy, text));
  EXPECT_EQ(copy.count, ghost.count);
  bool same = true;
  for (int i = 0; i < ghost.count; i++) {
    same = same && copy.frames[i].x == ghost.frames[i].x &&
           copy.frames[i].y == ghost.frames[i].y &&
           copy.frames[i].flags == ghost.frames[i].flags;
  }
  EXPECT(same);

  EXPECT(!ghost_parse(&copy, "something else\n1 2 3\n"));
  EXPECT_EQ(copy.count, 0);
  char small[16];
  EXPECT(!ghost_format(&ghost, small, sizeof(small)));
}

/* A damaged line is left out by itself, and does not take numbers from the
   next. */
static void test_skips_malformed_lines(void) {
  EXPECT(ghost_parse(&copy, "platformer ghost 1\r\n1 2 3\r\n5\n7 8 1\n"));
  EXPECT_EQ(copy.count, 2);
  EXPECT_EQ(copy.frames[1].x, 7);
  EXPECT_EQ(copy.frames[1].y, 8);
}

int main(void) {
  RUN_TEST(test_records_at_a_steady_rate);
  RUN_TEST(test_playback_follows_the_path);
  RUN_TEST(test_pauses_while_dead);
  RUN_TEST(test_round_trip);
  RUN_TEST(test_skips_malformed_lines);

  return TEST_REPORT();
}
