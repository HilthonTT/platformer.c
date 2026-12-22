#include "game.h"
#include "test.h"

#include <math.h>
#include <stdint.h>
#include <string.h>

static Level level;
static Game game;
/* One bit per EventType seen since the last load or run. */
static uint64_t seen;
_Static_assert(EVENT_BITE < 64, "too many event types for seen");

static const GameInput NONE = {0};
static const GameInput RIGHT = {.right = true};
static const GameInput LEFT = {.left = true};
static const GameInput JUMP = {.jump = true};
static const GameInput UP = {.up = true};

static void load(const char *map) {
  const char *err = "";
  if (!level_parse(&level, map, &err)) {
    fprintf(stderr, "bad test level: %s\n", err);
    exit(EXIT_FAILURE);
  }

  game_init(&game, &level);
  seen = 0;
}

static void run(GameInput input, int steps) {
  for (int i = 0; i < steps; i++) {
    game_step(&game, &input);
    for (int e = 0; e < game.event_count; e++) {
      seen |= (uint64_t)1 << game.events[e].type;
    }
  }
}

static bool saw(EventType type) {
  return (seen & ((uint64_t)1 << type)) != 0;
}

static float feet(void) {
  return game.player.y + (float)PLAYER_HEIGHT;
}

static void test_falls_and_lands(void) {
  load("---\n"
       "P   D\n"
       "     \n"
       "#####\n");
  run(NONE, 120);
  EXPECT(game.player.on_ground);
  EXPECT(fabsf(feet() - 2 * TILE_SIZE) < 0.01f);
  EXPECT(saw(EVENT_LAND));
}

static void test_walks_until_a_wall(void) {
  load("---\n"
       "P   #  D\n"
       "########\n");
  float start = game.player.x;
  run(RIGHT, 30);
  EXPECT(game.player.x > start + 10);
  EXPECT_EQ(game.player.facing, 1);
  run(RIGHT, 240);
  EXPECT(fabsf(game.player.x + (float)PLAYER_WIDTH - 4 * TILE_SIZE) < 0.01f);
  run(LEFT, 30);
  EXPECT_EQ(game.player.facing, -1);
}

static float jump_height(GameInput input, int hold_steps) {
  load("---\n"
       "\n\n\n\n\n\n"
       "P D\n"
       "###\n");
  run(NONE, 10);
  float ground = feet();
  float best = ground;
  for (int i = 0; i < 240; i++) {
    run(i < hold_steps ? input : NONE, 1);
    if (feet() < best) {
      best = feet();
    }
  }
  return (ground - best) / (float)TILE_SIZE;
}

static void test_jump_height_depends_on_hold(void) {
  float full = jump_height(JUMP, 240);
  float tap = jump_height(JUMP, 4);
  EXPECT(full > 3.0f && full < 3.6f);
  EXPECT(tap > 0.5f && tap < 1.5f);
  EXPECT(saw(EVENT_JUMP));
}

/* Jumps up beside a tile overhead that the player's head overlaps by
   overlap pixels. Returns how high the top of their head got. */
static float jump_past_corner(const char *map, float overlap) {
  load(map);
  game.player.x = (float)(3 * TILE_SIZE - PLAYER_WIDTH) + overlap;
  run(NONE, 10);
  float best = game.player.y;
  for (int i = 0; i < 60; i++) {
    run(JUMP, 1);
    best = fminf(best, game.player.y);
  }
  return best;
}

static void test_head_slips_round_a_corner(void) {
  const char *block = "---\n"
                      "\n\n\n"
                      "   B\n"
                      "\n"
                      "P    D\n"
                      "######\n";
  const char *box = "---\n"
                    "\n\n\n"
                    "   ?\n"
                    "\n"
                    "P    D\n"
                    "######\n";
  float underside = 4 * TILE_SIZE;
  EXPECT(jump_past_corner(block, 3) < underside - TILE_SIZE);
  EXPECT(fabsf(game.player.x + (float)PLAYER_WIDTH - 3 * TILE_SIZE) < 0.01f);
  /* More than a corner is a ceiling. */
  EXPECT(jump_past_corner(block, 8) >= underside);
  /* A box is there to be hit. */
  EXPECT(jump_past_corner(box, 3) >= underside);
  EXPECT(saw(EVENT_BOX));
}

static void test_coyote_time_and_buffer(void) {
  load("---\n"
       "\n\n\n\n"
       "P    D\n"
       "#     \n");
  run(NONE, 10);
  for (int i = 0; i < 120 && game.player.on_ground; i++) {
    run(RIGHT, 1);
  }
  /* Just walked off the ledge: a late jump still works. */
  run(RIGHT, 4);
  EXPECT(!game.player.on_ground);
  GameInput late = {.right = true, .jump = true};
  run(late, 1);
  EXPECT(game.player.vy < -300.0f);
}

static void test_collects_coins_and_gems(void) {
  load("---\n"
       "P o $ D\n"
       "#######\n");
  run(RIGHT, 300);
  EXPECT_EQ(game.coins, 1);
  EXPECT_EQ(game_gems_collected(&game), 1);
  EXPECT_EQ(game.score, SCORE_COIN + SCORE_GEM);
  EXPECT(saw(EVENT_COIN));
  EXPECT(saw(EVENT_GEM));
}

static void test_reaching_the_door_wins(void) {
  load("---\n"
       "P  D\n"
       "####\n");
  run(RIGHT, 120);
  EXPECT_EQ(game.status, GAME_WON);
  EXPECT(saw(EVENT_WIN));
  float time = game.time;
  run(RIGHT, 60);
  EXPECT(game.time == time);
}

static void test_spikes_hurt(void) {
  load("---\n"
       "P   D\n"
       "\n"
       "^    \n"
       "#####\n");
  run(NONE, 60);
  EXPECT_EQ(game.player.hp, GAME_MAX_HP - 1);
  EXPECT(saw(EVENT_HURT));
  EXPECT(game.player.invulnerable > 0);
}

static void test_falling_out_kills_and_respawns(void) {
  load("---\n"
       "P    D\n"
       "#  ###\n");
  run(RIGHT, 20);
  run(NONE, 200);
  EXPECT(saw(EVENT_DIE));
  EXPECT_EQ(game.deaths, 1);
  run(NONE, (int)(GAME_RESPAWN_DELAY / GAME_DT) + 5);
  EXPECT_EQ(game.status, GAME_PLAYING);
  EXPECT(saw(EVENT_RESPAWN));
  EXPECT_EQ(game.player.hp, GAME_MAX_HP);
  EXPECT(game.player.x < (float)TILE_SIZE);
}

static void test_checkpoint_moves_respawn(void) {
  load("---\n"
       "P c   D\n"
       "####  #\n");
  for (int i = 0; i < 600 && !saw(EVENT_DIE); i++) {
    run(RIGHT, 1);
  }
  EXPECT(saw(EVENT_CHECKPOINT));
  EXPECT(saw(EVENT_DIE));
  run(NONE, (int)(GAME_RESPAWN_DELAY / GAME_DT) + 5);
  float x = game.player.x + (float)PLAYER_WIDTH / 2.0f;
  EXPECT(x > 2 * TILE_SIZE && x < 3 * TILE_SIZE);
}

static void test_stomping_an_enemy(void) {
  load("---\n"
       "P   \n"
       "    \n"
       "    \n"
       "w  D\n"
       "####\n");
  run(NONE, 120);
  EXPECT(saw(EVENT_STOMP));
  EXPECT_EQ(game.player.hp, GAME_MAX_HP);
  EXPECT_EQ(game.score, SCORE_STOMP);
  run(NONE, 120);
  EXPECT(!game.entities[0].alive);
}

static void test_spiky_enemies_cannot_be_stomped(void) {
  load("---\n"
       "P   \n"
       "    \n"
       "    \n"
       "x  D\n"
       "####\n");
  run(NONE, 120);
  EXPECT(!saw(EVENT_STOMP));
  EXPECT(saw(EVENT_HURT));
}

static void test_walkers_turn_at_ledges(void) {
  load("---\n"
       "P      D\n"
       "#      #\n"
       "   w    \n"
       "  ###   \n");
  const Entity *walker = NULL;
  for (int i = 0; i < game.entity_count; i++) {
    if (game.entities[i].type == ENT_WALKER) {
      walker = &game.entities[i];
    }
  }
  EXPECT(walker != NULL);
  for (int i = 0; walker != NULL && i < 1200; i++) {
    run(NONE, 1);
    EXPECT(walker->x >= 2 * TILE_SIZE &&
           walker->x + walker->w <= 5 * TILE_SIZE);
  }
  EXPECT(walker != NULL && walker->alive);
}

static void test_spring_launches(void) {
  load("---\n"
       "\n\n\n\n\n\n\n\n\n\n"
       "P \n"
       "  \n"
       "S D\n"
       "###\n");
  run(NONE, 60);
  EXPECT(saw(EVENT_SPRING));
  /* Higher than a jump could reach. */
  float lowest = feet();
  for (int i = 0; i < 120; i++) {
    run(NONE, 1);
    if (feet() < lowest) {
      lowest = feet();
    }
  }
  EXPECT(lowest < 6 * TILE_SIZE);
}

static void test_coin_box_from_below(void) {
  load("---\n"
       " ? \n"
       "   \n"
       " P D\n"
       "####\n");
  run(NONE, 30);
  run(JUMP, 40);
  EXPECT_EQ(game_tile(&game, 1, 0), TILE_BOX_EMPTY);
  EXPECT_EQ(game.coins, 1);
  EXPECT(saw(EVENT_BOX));
}

static void test_key_opens_lock(void) {
  load("---\n"
       "#####\n"
       "Pk L D\n"
       "######\n");
  run(RIGHT, 30);
  EXPECT_EQ(game.keys, 1);
  run(RIGHT, 120);
  EXPECT_EQ(game.keys, 0);
  EXPECT(saw(EVENT_UNLOCK));
  EXPECT_EQ(game.status, GAME_WON);
}

static void test_lock_blocks_without_key(void) {
  load("---\n"
       "#####\n"
       "P  LD\n"
       "#####\n");
  run(RIGHT, 240);
  EXPECT_EQ(game.status, GAME_PLAYING);
  EXPECT(game.player.x + (float)PLAYER_WIDTH <= 3 * TILE_SIZE + 0.01f);
}

static void test_one_way_platform(void) {
  load("---\n"
       "\n"
       " ===\n"
       "\n"
       " P D\n"
       "####\n");
  run(NONE, 30);
  run(JUMP, 60);
  run(NONE, 60);
  EXPECT(game.player.on_ground);
  EXPECT(fabsf(feet() - (float)TILE_SIZE) < 0.01f);
  /* Holding down drops back through. */
  GameInput down = {.down = true};
  run(down, 60);
  EXPECT(fabsf(feet() - 4 * TILE_SIZE) < 0.01f);
}

static void test_ladder_climb(void) {
  load("---\n"
       "  D \n"
       "#H##\n"
       " H  \n"
       " H  \n"
       "PH  \n"
       "####\n");
  run(RIGHT, 20);
  run(UP, 300);
  EXPECT(game.player.on_ground);
  EXPECT(fabsf(feet() - (float)TILE_SIZE) < 0.01f);
  EXPECT(!game.player.climbing);
}

/* Holding a direction while climbing through a hole in a floor must not
   pull the player off the ladder and under the floor. */
static void test_ladder_through_floor_while_holding_sideways(void) {
  load("---\n"
       "   D  \n"
       "##H###\n"
       "  H   \n"
       "  H   \n"
       "P H   \n"
       "######\n");
  run(RIGHT, 24);
  GameInput up_right = {.up = true, .right = true};
  run(up_right, 300);
  EXPECT(fabsf(feet() - (float)TILE_SIZE) < 0.01f);
}

/* Climbs partway up a ladder that has a wall right beside it. */
static void climb_ladder_by_wall(void) {
  load("---\n"
       "\n\n\n\n"
       "   H#\n"
       "   H#\n"
       "   H#\n"
       "   H#\n"
       "   H#\n"
       "   H#\n"
       "   H#\n"
       "   H#\n"
       " P H# D\n"
       "#######\n");
  run(NONE, 30);
  for (int i = 0; i < 200 && game.player.x < 3 * TILE_SIZE + 2; i++) {
    run(RIGHT, 1);
  }
  run(UP, 60);
  EXPECT(game.player.climbing);
  seen = 0;
}

/* Up still held must not grab the ladder again before the jump is over. */
static void test_ladder_jump_while_holding_up(void) {
  climb_ladder_by_wall();
  GameInput up_jump = {.up = true, .jump = true};
  run(up_jump, 20);
  EXPECT(saw(EVENT_JUMP));
  EXPECT(!game.player.climbing);
  /* At the top of the jump it does. */
  run(up_jump, 25);
  EXPECT(game.player.climbing);
}

/* One press is one jump: it must not also push off the wall. */
static void test_ladder_jump_toward_a_wall_is_one_jump(void) {
  climb_ladder_by_wall();
  GameInput right_jump = {.right = true, .jump = true};
  run(right_jump, 30);
  EXPECT(saw(EVENT_JUMP));
  EXPECT(!saw(EVENT_WALL_JUMP));
}

static void test_moving_platform_carries(void) {
  load("---\n"
       "  P      \n"
       "!M      !\n"
       "        D\n"
       "         \n"
       "        #\n");
  run(NONE, 30);
  EXPECT(game.player.on_ground);
  EXPECT(game.player.platform >= 0);
  float x = game.player.x;
  run(NONE, 60);
  EXPECT(game.player.x > x + 10);
  EXPECT(game.player.on_ground);
}

static void test_rising_platform_stops_below_the_ceiling(void) {
  load("---\n"
       "#########\n"
       "         \n"
       "   P     \n"
       "         \n"
       "         \n"
       "   V   D \n"
       "         \n"
       "#########\n");
  bool rode = false;
  float highest = game.player.y;
  for (int i = 0; i < 1200; i++) {
    run(NONE, 1);
    rode = rode || game.player.platform >= 0;
    highest = fminf(highest, game.player.y);
  }
  EXPECT(rode);
  /* Never pushed into the ceiling row. */
  EXPECT(highest >= (float)TILE_SIZE);
}

static void test_water_slows_falling(void) {
  load("---\n"
       "P D\n"
       "~~~\n"
       "~~~\n"
       "~~~\n"
       "###\n");
  run(NONE, 40);
  EXPECT(game.player.in_water);
  EXPECT(game.player.vy <= 70.0f);
  run(JUMP, 1);
  EXPECT(game.player.vy < 0);
}

static void test_heart_heals_only_when_hurt(void) {
  load("---\n"
       "P + D\n"
       "#####\n");
  run(RIGHT, 40);
  EXPECT(!saw(EVENT_HEART));
  game.player.hp = 1;
  load("---\n"
       "P + D\n"
       "#####\n");
  game.player.hp = 1;
  run(RIGHT, 40);
  EXPECT(saw(EVENT_HEART));
  EXPECT_EQ(game.player.hp, 2);
}

static void test_lives_run_out(void) {
  load("---\n"
       "P    D\n"
       "#  ###\n");
  game_set_lives(&game, 2);
  int respawn = (int)(GAME_RESPAWN_DELAY / GAME_DT) + 5;

  run(RIGHT, 20);
  run(NONE, 200);
  EXPECT_EQ(game.lives, 1);
  run(NONE, respawn);
  EXPECT_EQ(game.status, GAME_PLAYING);

  run(RIGHT, 20);
  run(NONE, 200);
  EXPECT_EQ(game.lives, 0);
  run(NONE, respawn);
  EXPECT_EQ(game.status, GAME_OVER);
  EXPECT(saw(EVENT_GAME_OVER));
  EXPECT_EQ(game.deaths, 2);

  /* Nothing brings the player back. */
  run(NONE, respawn);
  EXPECT_EQ(game.status, GAME_OVER);
}

static void test_unlimited_lives_by_default(void) {
  load("---\n"
       "P    D\n"
       "#  ###\n");
  EXPECT_EQ(game.lives, -1);
  for (int i = 0; i < 3; i++) {
    run(RIGHT, 20);
    run(NONE, 200 + (int)(GAME_RESPAWN_DELAY / GAME_DT));
  }
  EXPECT_EQ(game.deaths, 3);
  EXPECT_EQ(game.status, GAME_PLAYING);
  EXPECT(!saw(EVENT_GAME_OVER));
}

/* Wall-jumps back and forth for steps: jumps off the ground, then holds
   toward wall want and jumps whenever it can push off it. Returns the
   highest the player's feet reached, in pixels from the top. */
static float wall_climb(int want, int steps) {
  float best = feet();
  bool held = false;
  for (int i = 0; i < steps; i++) {
    const Player *p = &game.player;
    GameInput in = {.right = want > 0, .left = want < 0};
    bool can = p->on_ground || (p->wall_coyote > 0 && p->wall_side == want &&
                                p->wall_jumped != want);
    if (can && !held) {
      in.jump = true;
      if (!p->on_ground) {
        want = -want;
      }
    } else if (held && p->vy < 0) {
      in.jump = true;
    }
    held = in.jump;
    run(in, 1);
    if (feet() < best) {
      best = feet();
    }
  }
  return best;
}

static void test_wall_jumps_climb_a_shaft(void) {
  load("---\n"
       "#   #   D\n"
       "#   #####\n"
       "#   #\n"
       "#   #\n"
       "#   #\n"
       "#   #\n"
       "#   #\n"
       "#   #\n"
       "#   #\n"
       "#   #\n"
       "#   #\n"
       "#   #\n"
       "#  P#\n"
       "#####\n");
  float ground = feet();
  float best = wall_climb(1, 1200);
  EXPECT(saw(EVENT_WALL_JUMP));
  /* Well above a plain jump: near the top of the shaft. */
  EXPECT(ground - best > 9 * TILE_SIZE);
}

static void test_one_wall_cannot_be_climbed(void) {
  load("---\n"
       "#        D\n"
       "#\n"
       "#\n"
       "#\n"
       "#\n"
       "#\n"
       "#\n"
       "#\n"
       "#\n"
       "#\n"
       "#\n"
       "#\n"
       "# P\n"
       "##########\n");
  float ground = feet();
  float best = wall_climb(-1, 1200);
  EXPECT(saw(EVENT_WALL_JUMP));
  /* A jump and one wall jump, no more. */
  EXPECT(ground - best < 7 * TILE_SIZE);
}

static void test_wall_slide_slows_falling(void) {
  const char *map = "---\n"
                    "#P   \n"
                    "#    \n"
                    "#    \n"
                    "#    \n"
                    "#    \n"
                    "#    \n"
                    "#    \n"
                    "#    \n"
                    "#    \n"
                    "#    \n"
                    "#    \n"
                    "#    \n"
                    "#   D\n"
                    "#####\n";
  load(map);
  run(LEFT, 60);
  EXPECT(game.player.wall_slide == -1);
  EXPECT(game.player.vy < 80.0f);
  EXPECT(game.player.facing == 1);

  load(map);
  run(NONE, 60);
  EXPECT(game.player.wall_slide == 0);
  EXPECT(game.player.vy > 200.0f);
}

static void test_stomps_in_a_row_double(void) {
  load("---\n"
       "#P# D\n"
       "# #\n"
       "# #\n"
       "#b#\n"
       "# #\n"
       "# #\n"
       "# #\n"
       "#b#\n"
       "# #\n"
       "# #\n"
       "# #\n"
       "#b#\n"
       "# #\n"
       "# #\n"
       "###\n");
  run(NONE, 400);
  EXPECT_EQ(game.score, SCORE_STOMP + 2 * SCORE_STOMP + 4 * SCORE_STOMP);
  EXPECT(game.player.on_ground);
  EXPECT_EQ(game.player.combo, 0);
  EXPECT_EQ(game.player.hp, GAME_MAX_HP);
}

static void test_two_enemies_stomped_at_once(void) {
  load("---\n"
       "P   \n"
       "    \n"
       "    \n"
       "b  D\n"
       "    \n"
       "####\n");
  /* A second bat a pixel above the first, and the player falling so that
     one step brings their feet past both: the first stomp must not turn
     the second into a hit from the side. */
  game.entities[1] = game.entities[0];
  game.entities[1].home_y -= 1;
  game.entities[1].y -= 1;
  game.entity_count = 2;
  Entity *bat = &game.entities[0];
  game.player.x = bat->x + 1;
  game.player.y = bat->y - (float)PLAYER_HEIGHT - 1.5f;
  game.player.vy = 300;
  run(NONE, 1);
  EXPECT(game.entities[0].dying);
  EXPECT(game.entities[1].dying);
  EXPECT(!saw(EVENT_HURT));
  EXPECT_EQ(game.player.hp, GAME_MAX_HP);
  EXPECT_EQ(game.score, SCORE_STOMP + 2 * SCORE_STOMP);
}

static void test_landing_squashes_then_recovers(void) {
  load("---\n"
       "P   D\n"
       "     \n"
       "     \n"
       "     \n"
       "     \n"
       "#####\n");
  for (int i = 0; i < 200 && !game.player.on_ground; i++) {
    run(NONE, 1);
  }
  EXPECT(game.player.on_ground);
  EXPECT(game.player.squash > 0.3f);
  EXPECT(game.player.squash <= 1.0f);
  run(NONE, 60);
  EXPECT(game.player.squash == 0.0f);
}

static int shots_alive(void) {
  int n = 0;
  for (int i = 0; i < game.entity_count; i++) {
    n += game.entities[i].type == ENT_SHOT && game.entities[i].alive;
  }
  return n;
}

static void test_turret_warns_then_fires(void) {
  load("---\n"
       "P      T D\n"
       "##########\n");
  /* It glows first: no shot yet when the warning sounds. */
  bool warned_first = false;
  for (int i = 0; i < 240 && !saw(EVENT_SHOOT); i++) {
    run(NONE, 1);
    if (saw(EVENT_TURRET_WARN) && !saw(EVENT_SHOOT)) {
      warned_first = true;
    }
  }
  EXPECT(warned_first);
  EXPECT(saw(EVENT_SHOOT));
  EXPECT_EQ(shots_alive(), 1);
  /* Standing still, the player is hit. */
  run(NONE, 240);
  EXPECT(saw(EVENT_HURT));
  EXPECT(game.player.hp < GAME_MAX_HP);
}

static void test_turret_does_not_shoot_through_walls(void) {
  load("---\n"
       "P   #  T D\n"
       "##########\n");
  run(NONE, 600);
  EXPECT(!saw(EVENT_TURRET_WARN));
  EXPECT(!saw(EVENT_SHOOT));
}

static void test_turret_out_of_range_holds_fire(void) {
  load("---\n"
       "P                    T D\n"
       "########################\n");
  run(NONE, 600);
  EXPECT(!saw(EVENT_SHOOT));
}

static void test_shot_breaks_on_a_wall_and_slots_are_reused(void) {
  load("---\n"
       "#  T     P D\n"
       "############\n");
  /* The turret faces the player, so turn it to the wall behind it. */
  int count = game.entity_count;
  for (int i = 0; i < 2000; i++) {
    for (int k = 0; k < game.entity_count; k++) {
      if (game.entities[k].type == ENT_TURRET) {
        game.entities[k].dir = -1;
      }
    }
    game.player.invulnerable = 1;
    run(NONE, 1);
  }
  EXPECT(saw(EVENT_SHOOT));
  EXPECT(saw(EVENT_SHOT_BREAK));
  /* Many shots, but never more than one slot for them. */
  EXPECT(game.entity_count <= count + 1);
}

static void test_shot_can_be_stomped(void) {
  load("---\n"
       "P   \n"
       "    \n"
       "    \n"
       "   D\n"
       "####\n");
  /* A shot flying under the falling player. */
  Entity *shot = &game.entities[game.entity_count++];
  *shot = (Entity){.type = ENT_SHOT,
                   .alive = true,
                   .x = game.player.x + 2,
                   .y = 3 * TILE_SIZE + 4,
                   .w = 8,
                   .h = 8,
                   .home_x = game.player.x + 2,
                   .home_y = 3 * TILE_SIZE + 4,
                   .dir = 1};
  run(NONE, 60);
  EXPECT(saw(EVENT_STOMP));
  EXPECT(!saw(EVENT_HURT));
  EXPECT(!shot->alive);
  EXPECT_EQ(game.score, SCORE_SHOT);
}

static void test_turret_can_be_stomped(void) {
  load("---\n"
       "P   \n"
       "    \n"
       "    \n"
       "T  D\n"
       "####\n");
  run(NONE, 120);
  EXPECT(saw(EVENT_STOMP));
  EXPECT_EQ(game.player.hp, GAME_MAX_HP);
  run(NONE, 120);
  EXPECT(!game.entities[0].alive);
  EXPECT(!saw(EVENT_SHOOT));
}

static Entity *first_of(EntityType type) {
  for (int i = 0; i < game.entity_count; i++) {
    if (game.entities[i].type == type) {
      return &game.entities[i];
    }
  }
  /* Every caller's level has one, so this is a broken test. */
  fprintf(stderr, "test level has no entity of type %d\n", (int)type);
  exit(EXIT_FAILURE);
}

static void test_red_walker_charges_but_not_off_ledges(void) {
  load("---\n"
       "P     R  D\n"
       "##########\n");
  Entity *red = first_of(ENT_RED_WALKER);
  float start = red->x;
  run(NONE, 30);
  /* It saw the player and ran at them, faster than a walker walks. */
  EXPECT(red->index == 1);
  EXPECT(start - red->x > 30 * GAME_DT * 60.0f);

  load("---\n"
       "P   ##   R  D\n"
       "##  #########\n");
  red = first_of(ENT_RED_WALKER);
  run(NONE, 400);
  /* The wall hides the player: no charge. */
  EXPECT(red->index == 0);

  load("---\n"
       "P      R  D\n"
       "###  ######\n");
  red = first_of(ENT_RED_WALKER);
  run(NONE, 400);
  /* Charging, it stops at the ledge rather than falling. */
  EXPECT(red->alive);
  EXPECT(red->x >= 5 * TILE_SIZE - 1);
}

static void test_ghost_hides_while_watched(void) {
  load("---\n"
       "P      D\n"
       "        \n"
       "########\n");
  /* A ghost to the player's right, while they face right. */
  Entity *ghost = &game.entities[game.entity_count++];
  *ghost = (Entity){.type = ENT_GHOST,
                    .alive = true,
                    .w = 14,
                    .h = 10,
                    .x = 5 * TILE_SIZE,
                    .y = 0,
                    .home_x = 5 * TILE_SIZE};
  game.player.facing = 1;
  float x = ghost->x;
  run(NONE, 120);
  EXPECT(ghost->index == 1);
  EXPECT(fabsf(ghost->x - x) < 0.01f);

  /* Facing away, it comes closer. */
  run(LEFT, 1);
  run(NONE, 60);
  EXPECT(ghost->index == 0);
  EXPECT(ghost->x < x);
}

static void test_pumpkin_wakes_and_rolls_off_ledges(void) {
  /* Far away it sleeps. */
  load("---\n"
       "P                J  D\n"
       "#####################\n");
  run(NONE, 120);
  EXPECT(first_of(ENT_PUMPKIN)->index == 0);
  EXPECT(!saw(EVENT_PUMPKIN_WAKE));

  load("---\n"
       "P    J      D\n"
       "###  ########\n"
       "             \n"
       "             \n"
       "#############\n");
  Entity *pumpkin = first_of(ENT_PUMPKIN);
  game.player.invulnerable = 10;
  run(NONE, 60);
  EXPECT(saw(EVENT_PUMPKIN_WAKE));
  EXPECT(pumpkin->index == 2);
  run(NONE, 120);
  /* It rolled into the gap and fell. */
  EXPECT(pumpkin->y > 2 * TILE_SIZE);
}

static void test_flame_jet_cycles(void) {
  load("---\n"
       "P   F   D\n"
       "#########\n");
  Entity *flame = first_of(ENT_FLAME);
  bool off_safe = false;
  bool lit = false;
  int steps =
      (int)((GAME_FLAME_OFF + GAME_FLAME_WARN + GAME_FLAME_ON) / GAME_DT) + 10;
  for (int i = 0; i < steps; i++) {
    run(NONE, 1);
    if (flame->index == 0 && flame->h == 0) {
      off_safe = true;
    }
    if (flame->index == 2 && flame->h > (float)TILE_SIZE) {
      lit = true;
    }
  }
  EXPECT(off_safe);
  EXPECT(lit);
  EXPECT(saw(EVENT_FLAME));

  /* Standing in it hurts. */
  load("---\n"
       "   PF   D\n"
       "#########\n");
  game.player.x = 4 * TILE_SIZE + 3;
  run(NONE, steps);
  EXPECT(saw(EVENT_HURT));
}

static void test_far_flame_jets_are_not_heard(void) {
  load("---\n"
       "P                             F   D\n"
       "###################################\n");
  Entity *flame = first_of(ENT_FLAME);
  bool lit = false;
  for (int i = 0; i < 600; i++) {
    run(NONE, 1);
    lit = lit || flame->index == 2;
  }
  EXPECT(lit);
  EXPECT(!saw(EVENT_FLAME));
}

static void test_icicle_falls_breaks_and_grows_back(void) {
  load("---\n"
       "#########\n"
       "    v   D\n"
       "         \n"
       "         \n"
       "P        \n"
       "#########\n");
  Entity *icicle = first_of(ENT_ICICLE);
  run(NONE, 60);
  /* Not below it yet. */
  EXPECT(icicle->index == 0);
  game.player.invulnerable = 10;
  game.player.x = 4 * TILE_SIZE + 3;
  run(NONE, 1);
  EXPECT(saw(EVENT_ICICLE_SHAKE));
  run(NONE, 120);
  EXPECT(saw(EVENT_ICICLE_BREAK));
  EXPECT(icicle->index == 3);
  game.player.x = 0;
  run(NONE, (int)(3.5f / GAME_DT));
  EXPECT(icicle->index == 0);
}

/* A jet's base is a line the player can cross, unlit, without harm. */
static void test_unlit_flame_jet_is_harmless(void) {
  load("---\n"
       "    P    \n"
       "         \n"
       "    F    \n"
       "         \n"
       "         \n"
       "#########\n"
       "#D      #\n");
  first_of(ENT_FLAME)->timer = 100;
  run(NONE, 120);
  EXPECT(game.player.on_ground);
  EXPECT(!saw(EVENT_HURT));
}

/* A crusher hung right under a ceiling, or in a shaft one tile wide, still
   falls to the floor. */
static void test_crusher_under_a_ceiling_falls(void) {
  load("---\n"
       "##########\n"
       "#   C    #\n"
       "#        #\n"
       "#        #\n"
       "#   P   D#\n"
       "##########\n");
  Entity *crusher = first_of(ENT_CRUSHER);
  game.player.invulnerable = 10;
  run(NONE, 60);
  EXPECT(saw(EVENT_CRUSH));
  EXPECT(fabsf(crusher->y + crusher->h - (float)(5 * TILE_SIZE)) < 0.01f);

  load("---\n"
       "####C#####\n"
       "####.#####\n"
       "####.#####\n"
       "#   P   D#\n"
       "##########\n");
  crusher = first_of(ENT_CRUSHER);
  game.player.invulnerable = 10;
  run(NONE, 60);
  EXPECT(saw(EVENT_CRUSH));
  EXPECT(fabsf(crusher->y + crusher->h - (float)(4 * TILE_SIZE)) < 0.01f);
}

static Entity *find_entity(EntityType type) {
  for (int i = 0; i < game.entity_count; i++) {
    if (game.entities[i].type == type) {
      return &game.entities[i];
    }
  }
  return NULL;
}

/* Like find_entity, for a test that cannot go on without the entity. */
static Entity *require_entity(EntityType type) {
  Entity *e = find_entity(type);
  if (e == NULL) {
    fprintf(stderr, "%s:%d: no entity of type %d\n", __FILE__, __LINE__,
            (int)type);
    exit(EXIT_FAILURE);
  }
  return e;
}

static void test_lever_swaps_switch_blocks_for_good(void) {
  load("---\n"
       "P l  [ ]  D\n"
       "###########\n");
  EXPECT(game.has_switches);
  EXPECT_EQ(game_tile(&game, 5, 0), TILE_RED_SOLID);
  EXPECT_EQ(game_tile(&game, 7, 0), TILE_BLUE_OPEN);
  /* Walking onto the lever swaps them, once per touch. */
  run(RIGHT, 50);
  EXPECT(game.swapped);
  EXPECT(saw(EVENT_SWAP));
  EXPECT_EQ(game_tile(&game, 5, 0), TILE_RED_OPEN);
  EXPECT_EQ(game_tile(&game, 7, 0), TILE_BLUE_SOLID);
  EXPECT_EQ(require_entity(ENT_LEVER)->index, 1);
  /* It lasts, and the blue block now stops the player. */
  run(RIGHT, 600);
  EXPECT(game.swapped);
  EXPECT(fabsf(game.player.x + (float)PLAYER_WIDTH - 7 * TILE_SIZE) < 0.01f);
}

static void test_button_swaps_switch_blocks_for_a_while(void) {
  load("---\n"
       "Pu  [  D\n"
       "########\n");
  run(RIGHT, 20);
  EXPECT(game.swapped);
  EXPECT(game.switch_timer > GAME_BUTTON_TIME - 0.5f);
  EXPECT_EQ(game_tile(&game, 4, 0), TILE_RED_OPEN);
  run(NONE, (int)(2.0f / GAME_DT));
  EXPECT(saw(EVENT_TICK));
  run(NONE, (int)(GAME_BUTTON_TIME / GAME_DT));
  EXPECT(!game.swapped);
  EXPECT_EQ(game.switch_timer, 0.0f);
  EXPECT_EQ(game_tile(&game, 4, 0), TILE_RED_SOLID);
}

static void test_levers_and_buttons_are_scenery_without_switch_blocks(void) {
  load("---\n"
       "Pu l  D\n"
       "#######\n");
  EXPECT(!game.has_switches);
  run(RIGHT, 80);
  EXPECT(saw(EVENT_SWITCH));
  EXPECT(!saw(EVENT_SWAP));
  EXPECT_EQ(game.switch_timer, 0.0f);
}

static void test_a_block_closing_on_the_player_pushes_them_out(void) {
  load("---\n"
       "       \n"
       "P l]  D\n"
       "#######\n");
  run(NONE, 30);
  /* Stand half in the blue block's cell, touching the lever. */
  game.player.x = 3 * TILE_SIZE - 6;
  run(NONE, 1);
  EXPECT(game.swapped);
  EXPECT_EQ(game_tile(&game, 3, 1), TILE_BLUE_SOLID);
  run(NONE, 120);
  const Player *p = &game.player;
  bool inside = p->x < (float)(4 * TILE_SIZE) &&
                p->x + (float)PLAYER_WIDTH > (float)(3 * TILE_SIZE) &&
                p->y < (float)(2 * TILE_SIZE) &&
                p->y + (float)PLAYER_HEIGHT > (float)TILE_SIZE;
  EXPECT(!inside);
  EXPECT(p->on_ground);
  EXPECT_EQ(p->hp, GAME_MAX_HP);
}

static void test_fake_walls_are_walked_through_and_found(void) {
  load("---\n"
       "P  %%$  D\n"
       "#########\n");
  EXPECT_EQ(game.secrets, 0);
  run(RIGHT, 70);
  EXPECT_EQ(game_tile(&game, 3, 0), TILE_FAKE_SEEN);
  /* The whole wall shows at once, and counts as one secret. */
  EXPECT_EQ(game_tile(&game, 4, 0), TILE_FAKE_SEEN);
  EXPECT_EQ(game.secrets, 1);
  EXPECT(saw(EVENT_SECRET));
  run(RIGHT, 30);
  EXPECT(game_gems_collected(&game) == 1);
}

static void test_secret_exit_wins_and_says_so(void) {
  load("secret: bonus-test\n"
       "---\n"
       "P E   D\n"
       "#######\n");
  EXPECT(strcmp(level.secret, "bonus-test") == 0);
  run(RIGHT, 60);
  EXPECT_EQ(game.status, GAME_WON);
  EXPECT(game.secret_exit);
  EXPECT(saw(EVENT_SECRET));
}

static const char BOSS_ARENA[] = "---\n"
                                 "#                            #\n"
                                 "#                            #\n"
                                 "#                            #\n"
                                 "#                            #\n"
                                 "#                            #\n"
                                 "#                            #\n"
                                 "#                            #\n"
                                 "#P              K           D#\n"
                                 "##############################\n";

/* Runs until the boss is in state index, or gives up after steps. */
static bool run_until_boss(Entity *boss, int index, int steps) {
  for (int i = 0; i < steps && boss->index != index; i++) {
    run(NONE, 1);
  }
  return boss->index == index;
}

/* Drops the player onto the boss from just above it. */
static void drop_on_boss(const Entity *boss) {
  game.player.x = boss->x + boss->w / 2 - (float)PLAYER_WIDTH / 2;
  game.player.y = boss->y - (float)PLAYER_HEIGHT - 6;
  game.player.vy = 120;
  game.player.on_ground = false;
  game.player.invulnerable = 0;
}

static void test_boss_wakes_leaps_and_sends_shockwaves(void) {
  load(BOSS_ARENA);
  Entity *boss = require_entity(ENT_BOSS);
  EXPECT_EQ(boss->hp, GAME_BOSS_HP);
  run(NONE, 30);
  /* Too far away to notice the player. */
  EXPECT_EQ(boss->index, 0);
  EXPECT_EQ(game.boss, -1);
  game.player.x = 7 * TILE_SIZE;
  run(NONE, 2);
  EXPECT(saw(EVENT_BOSS_WAKE));
  EXPECT(game.boss >= 0);
  /* Keep the player out of the way, high above, while it fights. */
  game.player.invulnerable = 100;
  EXPECT(run_until_boss(boss, 3, 600));
  float start = boss->x;
  EXPECT(run_until_boss(boss, 4, 600));
  EXPECT(saw(EVENT_BOSS_SLAM));
  EXPECT(boss->x < start);
  EXPECT(find_entity(ENT_WAVE) != NULL);
}

static void test_shockwave_hurts_unless_jumped(void) {
  load(BOSS_ARENA);
  Entity *boss = require_entity(ENT_BOSS);
  game.player.x = 9 * TILE_SIZE;
  run(NONE, 2);
  EXPECT(run_until_boss(boss, 4, 900));
  /* Standing still on the floor, a wave reaches the player. */
  for (int i = 0;
       i < 600 && game.player.hp == GAME_MAX_HP && game.status == GAME_PLAYING;
       i++) {
    run(NONE, 1);
  }
  EXPECT(game.player.hp < GAME_MAX_HP || game.status != GAME_PLAYING);
}

static void test_boss_takes_stomps_only_while_dazed(void) {
  load(BOSS_ARENA);
  Entity *boss = require_entity(ENT_BOSS);
  game.player.x = 7 * TILE_SIZE;
  run(NONE, 2);
  EXPECT(run_until_boss(boss, 2, 600));

  /* Not dazed: the player bounces off, unhurt, and it is unharmed. */
  drop_on_boss(boss);
  run(NONE, 12);
  EXPECT(saw(EVENT_CLANK));
  EXPECT_EQ(boss->hp, GAME_BOSS_HP);
  EXPECT_EQ(game.player.hp, GAME_MAX_HP);
  EXPECT(game.player.vy < 0);

  for (int hit = GAME_BOSS_HP - 1; hit >= 0; hit--) {
    game.player.invulnerable = 100;
    game.player.x = TILE_SIZE;
    game.player.y = 8 * TILE_SIZE - 40;
    EXPECT(run_until_boss(boss, 4, 2000));
    drop_on_boss(boss);
    run(NONE, 12);
    EXPECT_EQ(boss->hp, hit);
  }
  EXPECT(boss->dying);
  EXPECT(saw(EVENT_BOSS_HIT));
  EXPECT(saw(EVENT_BOSS_DEFEAT));
  EXPECT(find_entity(ENT_KEY) != NULL);
  EXPECT(game.score >= SCORE_BOSS);
  run(NONE, (int)(GAME_BOSS_DEFEAT / GAME_DT) + 2);
  EXPECT(!boss->alive);
}

static void test_boss_starts_over_when_the_player_dies(void) {
  load(BOSS_ARENA);
  Entity *boss = require_entity(ENT_BOSS);
  game.player.x = 7 * TILE_SIZE;
  run(NONE, 2);
  EXPECT(run_until_boss(boss, 4, 900));
  drop_on_boss(boss);
  run(NONE, 12);
  EXPECT_EQ(boss->hp, GAME_BOSS_HP - 1);

  game.player.hp = 1;
  game.player.invulnerable = 0;
  game.player.x = 3 * TILE_SIZE;
  game.player.y = 8 * TILE_SIZE - (float)PLAYER_HEIGHT;
  for (int i = 0; i < 2000 && game.status == GAME_PLAYING; i++) {
    run(NONE, 1);
  }
  EXPECT_EQ(game.status, GAME_DEAD);
  run(NONE, (int)(GAME_RESPAWN_DELAY / GAME_DT) + 2);
  EXPECT_EQ(game.status, GAME_PLAYING);
  EXPECT_EQ(boss->hp, GAME_BOSS_HP);
  EXPECT_EQ(boss->index, 0);
  EXPECT_EQ(boss->x, boss->home_x);
  EXPECT_EQ(game.boss, -1);
}

/* Leaping at a player across a pit, the boss can fall out of the map. It
   has the key to the way on, so it must come back. */
static void test_boss_comes_back_from_a_pit(void) {
  load("---\n"
       "\n\n\n\n\n\n\n"
       "#   K         P  D #\n"
       "#######       ######\n");
  Entity *boss = require_entity(ENT_BOSS);
  float bottom = (float)(game.level.height * TILE_SIZE);
  for (int i = 0; i < 3000 && boss->y < bottom; i++) {
    run(NONE, 1);
  }
  EXPECT(boss->y >= bottom);
  run(NONE, 60);
  EXPECT(boss->alive);
  EXPECT_EQ(boss->x, boss->home_x);
  EXPECT_EQ(boss->hp, GAME_BOSS_HP);
}

/* In a level with as many objects as fit, the key takes the place of one
   that is spent. */
static void test_boss_drops_its_key_in_a_full_level(void) {
  load(BOSS_ARENA);
  Entity *boss = require_entity(ENT_BOSS);
  while (game.entity_count < GAME_MAX_ENTITIES) {
    game.entities[game.entity_count++] = (Entity){.type = ENT_COIN};
  }
  boss->hp = 1;
  game.player.x = 7 * TILE_SIZE;
  run(NONE, 2);
  EXPECT(run_until_boss(boss, 4, 900));
  drop_on_boss(boss);
  run(NONE, 12);
  EXPECT(boss->dying);
  EXPECT(find_entity(ENT_KEY) != NULL);
}

static void test_diver_swoops_at_the_player_below_and_flies_home(void) {
  /* Too far to the side, it only hovers. */
  load("---\n"
       "          d\n"
       "           \n"
       "           \n"
       "P         D\n"
       "###########\n");
  run(NONE, 120);
  EXPECT(!saw(EVENT_DIVE));

  load("---\n"
       "   d         \n"
       "             \n"
       "             \n"
       "P           D\n"
       "#############\n");
  Entity *diver = first_of(ENT_DIVER);
  float home_y = diver->home_y;
  run(NONE, 30);
  EXPECT(saw(EVENT_DIVE));
  EXPECT(game.player.hp == GAME_MAX_HP);
  for (int i = 0; i < 240 && game.player.hp == GAME_MAX_HP; i++) {
    run(NONE, 1);
  }
  EXPECT(game.player.hp < GAME_MAX_HP);
  /* Out of its sight, so it flies home rather than being come down on or
     swooping again. */
  game.player.x = 10 * TILE_SIZE;
  bool home = false;
  for (int i = 0; i < 600 && !home; i++) {
    run(NONE, 1);
    home = diver->index == 0 && fabsf(diver->y - home_y) < 3;
  }
  EXPECT(home);
}

static void test_fish_leaps_out_of_the_water_and_back(void) {
  load("---\n"
       "P      D\n"
       "###  ###\n"
       "###~p###\n"
       "########\n");
  EXPECT(game_tile(&game, 4, 2) == TILE_WATER);
  Entity *fish = first_of(ENT_FISH);
  float lowest_top = fish->y;
  bool came_back = false;
  for (int i = 0; i < 600; i++) {
    run(NONE, 1);
    lowest_top = fminf(lowest_top, fish->y);
    came_back =
        came_back || (lowest_top < (float)TILE_SIZE && fish->index == 0);
  }
  /* Up out of the pit, above the ground's top. */
  EXPECT(lowest_top < (float)TILE_SIZE);
  EXPECT(came_back);
  EXPECT(saw(EVENT_SPLASH));
}

static void test_crawler_goes_all_the_way_round_a_block(void) {
  load("---\n"
       "P         D\n"
       "           \n"
       "    a      \n"
       "    ##     \n"
       "    ##     \n"
       "           \n"
       "###########\n");
  Entity *crawler = first_of(ENT_CRAWLER);
  game.player.invulnerable = 1000;
  bool under = false;
  bool left = false;
  bool right = false;
  bool on_top_again = false;
  bool inside = false;
  for (int i = 0; i < 12 * 120; i++) {
    run(NONE, 1);
    float cx = crawler->x + crawler->w / 2;
    float cy = crawler->y + crawler->h / 2;
    int tx = (int)floorf(cx / (float)TILE_SIZE);
    int ty = (int)floorf(cy / (float)TILE_SIZE);
    inside = inside || tile_is_solid(game_tile(&game, tx, ty));
    under = under || ty == 5;
    left = left || tx == 3;
    right = right || tx == 6;
    on_top_again = on_top_again || (under && left && right && ty == 2);
    /* It clings all the way round, never dropping to the floor. */
    inside = inside || ty > 5 || tx < 3 || tx > 6;
  }
  EXPECT(crawler->alive);
  EXPECT(!inside);
  EXPECT(under && left && right);
  EXPECT(on_top_again);
}

static void test_crawler_cannot_be_stomped(void) {
  load("---\n"
       " P  \n"
       "    \n"
       " a D\n"
       "####\n");
  run(NONE, 60);
  EXPECT(game.player.hp < GAME_MAX_HP);
  EXPECT(!saw(EVENT_STOMP));
  EXPECT(first_of(ENT_CRAWLER)->alive);
}

/* Puts the player just above e, coming down onto it. */
static void drop_onto(const Entity *e) {
  game.player.x = e->x + e->w / 2 - (float)PLAYER_WIDTH / 2;
  game.player.y = e->y - (float)PLAYER_HEIGHT - 1;
  game.player.vy = 100;
  game.player.on_ground = false;
}

static void test_snowball_grows_and_a_big_one_takes_two_stomps(void) {
  load("---\n"
       "              \n"
       "s       P    D\n"
       "##############\n");
  Entity *ball = first_of(ENT_SNOWBALL);
  game.player.invulnerable = 1000;
  float small = ball->w;
  run(NONE, 5 * 120);
  EXPECT(ball->w > small + 7);
  EXPECT(fabsf(ball->y + ball->h - 2 * TILE_SIZE) < 0.5f);

  drop_onto(ball);
  run(NONE, 3);
  EXPECT(saw(EVENT_STOMP));
  EXPECT(ball->alive && !ball->dying);
  EXPECT(ball->w == small);

  run(NONE, 40);
  drop_onto(ball);
  run(NONE, 3);
  EXPECT(ball->dying);
}

static void test_mimic_bites_from_below_then_hops_after_the_player(void) {
  load("---\n"
       "         \n"
       "   Q     \n"
       "         \n"
       "P       D\n"
       "#########\n");
  Entity *mimic = first_of(ENT_MIMIC);
  float x = mimic->x;
  float y = mimic->y;
  run(NONE, 120);
  /* Hiding, it hangs in the air like a box. */
  EXPECT(mimic->x == x && mimic->y == y);

  game.player.x = mimic->x + 2;
  run(JUMP, 40);
  EXPECT(saw(EVENT_BITE));
  EXPECT(game.player.hp < GAME_MAX_HP);
  EXPECT(mimic->index == 1);

  /* Awake, it comes down and hops toward the player at the far end. */
  game.player.invulnerable = 1000;
  game.player.x = 7 * TILE_SIZE;
  run(NONE, 4 * 120);
  EXPECT(mimic->y > y + (float)TILE_SIZE);
  EXPECT(mimic->x > x + (float)TILE_SIZE);
}

static void test_stomping_a_mimic_lets_out_its_coin(void) {
  load("---\n"
       "         \n"
       "   Q     \n"
       "         \n"
       "P       D\n"
       "#########\n");
  Entity *mimic = first_of(ENT_MIMIC);
  int before = game.entity_count;
  drop_onto(mimic);
  run(NONE, 3);
  EXPECT(mimic->dying);
  EXPECT(game.player.hp == GAME_MAX_HP);
  EXPECT(game.entity_count == before + 1);
  EXPECT(game.entities[before].type == ENT_COIN);
}

int main(void) {
  RUN_TEST(test_falls_and_lands);
  RUN_TEST(test_walks_until_a_wall);
  RUN_TEST(test_jump_height_depends_on_hold);
  RUN_TEST(test_head_slips_round_a_corner);
  RUN_TEST(test_coyote_time_and_buffer);
  RUN_TEST(test_collects_coins_and_gems);
  RUN_TEST(test_reaching_the_door_wins);
  RUN_TEST(test_spikes_hurt);
  RUN_TEST(test_falling_out_kills_and_respawns);
  RUN_TEST(test_checkpoint_moves_respawn);
  RUN_TEST(test_stomping_an_enemy);
  RUN_TEST(test_spiky_enemies_cannot_be_stomped);
  RUN_TEST(test_walkers_turn_at_ledges);
  RUN_TEST(test_spring_launches);
  RUN_TEST(test_coin_box_from_below);
  RUN_TEST(test_key_opens_lock);
  RUN_TEST(test_lock_blocks_without_key);
  RUN_TEST(test_one_way_platform);
  RUN_TEST(test_ladder_climb);
  RUN_TEST(test_ladder_through_floor_while_holding_sideways);
  RUN_TEST(test_ladder_jump_while_holding_up);
  RUN_TEST(test_ladder_jump_toward_a_wall_is_one_jump);
  RUN_TEST(test_moving_platform_carries);
  RUN_TEST(test_rising_platform_stops_below_the_ceiling);
  RUN_TEST(test_water_slows_falling);
  RUN_TEST(test_heart_heals_only_when_hurt);
  RUN_TEST(test_lives_run_out);
  RUN_TEST(test_unlimited_lives_by_default);
  RUN_TEST(test_wall_jumps_climb_a_shaft);
  RUN_TEST(test_one_wall_cannot_be_climbed);
  RUN_TEST(test_wall_slide_slows_falling);
  RUN_TEST(test_stomps_in_a_row_double);
  RUN_TEST(test_two_enemies_stomped_at_once);
  RUN_TEST(test_landing_squashes_then_recovers);
  RUN_TEST(test_turret_warns_then_fires);
  RUN_TEST(test_turret_does_not_shoot_through_walls);
  RUN_TEST(test_turret_out_of_range_holds_fire);
  RUN_TEST(test_shot_breaks_on_a_wall_and_slots_are_reused);
  RUN_TEST(test_shot_can_be_stomped);
  RUN_TEST(test_turret_can_be_stomped);
  RUN_TEST(test_red_walker_charges_but_not_off_ledges);
  RUN_TEST(test_ghost_hides_while_watched);
  RUN_TEST(test_pumpkin_wakes_and_rolls_off_ledges);
  RUN_TEST(test_flame_jet_cycles);
  RUN_TEST(test_far_flame_jets_are_not_heard);
  RUN_TEST(test_icicle_falls_breaks_and_grows_back);
  RUN_TEST(test_unlit_flame_jet_is_harmless);
  RUN_TEST(test_crusher_under_a_ceiling_falls);
  RUN_TEST(test_lever_swaps_switch_blocks_for_good);
  RUN_TEST(test_button_swaps_switch_blocks_for_a_while);
  RUN_TEST(test_levers_and_buttons_are_scenery_without_switch_blocks);
  RUN_TEST(test_a_block_closing_on_the_player_pushes_them_out);
  RUN_TEST(test_fake_walls_are_walked_through_and_found);
  RUN_TEST(test_secret_exit_wins_and_says_so);
  RUN_TEST(test_boss_wakes_leaps_and_sends_shockwaves);
  RUN_TEST(test_shockwave_hurts_unless_jumped);
  RUN_TEST(test_boss_takes_stomps_only_while_dazed);
  RUN_TEST(test_boss_starts_over_when_the_player_dies);
  RUN_TEST(test_boss_comes_back_from_a_pit);
  RUN_TEST(test_boss_drops_its_key_in_a_full_level);
  RUN_TEST(test_diver_swoops_at_the_player_below_and_flies_home);
  RUN_TEST(test_fish_leaps_out_of_the_water_and_back);
  RUN_TEST(test_crawler_goes_all_the_way_round_a_block);
  RUN_TEST(test_crawler_cannot_be_stomped);
  RUN_TEST(test_snowball_grows_and_a_big_one_takes_two_stomps);
  RUN_TEST(test_mimic_bites_from_below_then_hops_after_the_player);
  RUN_TEST(test_stomping_a_mimic_lets_out_its_coin);

  return TEST_REPORT();
}
