#ifndef PLATFORMER_AUTOPLAY_H
#define PLATFORMER_AUTOPLAY_H

/* Plays a level the way a player would: by pressing buttons in the real
   game, so physics, collisions and enemies are exactly as in play. It
   looks for a run that reaches the door without the player being hurt.

   A map worked out from the level's tiles says how far each cell is from
   the door, keeping track of the switch blocks and the key. The bot picks
   the next hop along it, then searches the real game for button presses
   that get there: it plays a few steps at a time trying each input, keeps
   the most promising runs and drops any in which the player is hurt. A
   shaft is climbed in one go, the key is fetched and the boss fought the
   same way. When nothing works it waits a moment, and when still stuck it
   goes back a hop and tries another. The map only guides the search and
   never moves the player. The game is deterministic, so replaying the
   inputs found plays the same run again. */

#include "game.h"

#include <stdbool.h>

typedef struct {
  /* How many runs each search keeps at a time. More finds harder moves
     but takes longer. */
  int beam;
  /* The longest run looked for, in game steps. */
  int max_steps;
  /* If set, told now and then how the search is going: the step, the
     best score, the best run's game, and how many runs are kept. */
  void (*trace)(int step, float score, const Game *best, int runs);
} AutoplayOptions;

typedef struct {
  /* Game steps of the run found, 0 if none. */
  int steps;
  /* Search steps taken, for reporting. */
  int depth;
  /* Why there is no run, or NULL. Then the inputs are those of the run
     that got furthest, partial_steps of them. */
  const char *failure;
  int partial_steps;
} AutoplayResult;

AutoplayOptions autoplay_defaults(void);

/* Looks for a hitless run through level, writing up to max_steps inputs,
   one per game step, to inputs. */
AutoplayResult autoplay_plan(const Level *level, const AutoplayOptions *options,
                             GameInput *inputs);

#endif
