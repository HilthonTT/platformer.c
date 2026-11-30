#ifndef PLATFORMER_INPUT_H
#define PLATFORMER_INPUT_H

#include "game.h"

#include <stdbool.h>

typedef enum {
  ACTION_UP,
  ACTION_DOWN,
  ACTION_LEFT,
  ACTION_RIGHT,
  ACTION_CONFIRM,
  ACTION_BACK,
  ACTION_PAUSE,
  ACTION_RESTART,
  ACTION_COUNT,
} Action;

/* Call once per frame, dt seconds after the last, before reading input. */
void input_update(float dt);

/* Whether action was pressed this frame, from the keyboard or a gamepad.
   Directions repeat while held, for menus. */
bool input_pressed(Action action);

/* Whether the gamepad was used more recently than the keyboard or mouse,
   so prompts can show the right buttons. */
bool input_gamepad_active(void);

/* The held controls for the game. */
GameInput input_game(void);

#endif
