#ifndef PLATFORMER_GHOST_H
#define PLATFORMER_GHOST_H

#include "game.h"

#include <stdbool.h>
#include <stdint.h>

/* A recording of the player's path through a level, played back as a ghost
   on later runs. The player is sampled every GHOST_INTERVAL seconds of game
   time, which stops while dead, so a ghost keeps pace with the run timer. */

#define GHOST_INTERVAL (4.0f * GAME_DT)

enum {
  /* Ten minutes. */
  GHOST_MAX_FRAMES = 18000,
  /* A generous upper bound on ghost_format's output. */
  GHOST_TEXT_MAX = GHOST_MAX_FRAMES * 20 + 64,
};

enum {
  GHOST_LEFT = 1 << 0,
  GHOST_WALKING = 1 << 1,
  GHOST_AIRBORNE = 1 << 2,
  GHOST_CLIMBING = 1 << 3,
};

typedef struct {
  int16_t x;
  int16_t y;
  uint8_t flags;
} GhostFrame;

typedef struct {
  int count;
  GhostFrame frames[GHOST_MAX_FRAMES];
} Ghost;

void ghost_clear(Ghost *ghost);

/* Records game's player if game time has reached the next sample. Call after
   every game_step. */
void ghost_record(Ghost *ghost, const Game *game);

/* The ghost at time seconds, between samples. Returns false once the
   recording has ended. */
bool ghost_at(const Ghost *ghost, float time, float *x, float *y,
              unsigned *flags);

/* Reads a recording written by ghost_format. Returns false, leaving the ghost
   empty, if text is not one. */
bool ghost_parse(Ghost *ghost, const char *text);

/* Writes the recording as text into out. Returns false if it does not fit. */
bool ghost_format(const Ghost *ghost, char *out, int size);

#endif
