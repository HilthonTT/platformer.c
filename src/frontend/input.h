#ifndef PLATFORMER_INPUT_H
#define PLATFORMER_INPUT_H

#include "game.h"
#include "settings.h"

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
  /* Opens a custom level in the editor. */
  ACTION_EDIT,
  ACTION_COUNT,
} Action;

/* Uses the key and button bindings in settings from now on. */
void input_set_bindings(const Settings *settings);

/* Call once per frame, dt seconds after the last, before reading input. */
void input_update(float dt);

/* Whether action was pressed this frame, from the keyboard or a gamepad.
   Directions repeat while held, for menus. Any connected gamepad works; the
   one used last is read. */
bool input_pressed(Action action);

/* Whether the gamepad was used more recently than the keyboard or mouse,
   so prompts can show the right buttons. */
bool input_gamepad_active(void);

/* The held controls for the game. */
GameInput input_game(void);

/* Gamepad button pressed this frame, or held, on the controller in use. */
bool input_button_pressed(int button);
bool input_button_down(int button);

/* The current bindings, BIND_NONE where unbound. */
int input_bound_key(Bind bind, int slot);
int input_bound_button(Bind bind);

/* The key to show in on-screen prompts for bind: its first bound key, or
   for Pause with no key, Esc, which then pauses. BIND_NONE if there is
   none. */
int input_prompt_key(Bind bind);

/* The key or gamepad button pressed this frame, or BIND_NONE, for
   rebinding. */
int input_key_pressed_any(void);
int input_button_pressed_any(void);

/* Short names for keys and buttons, such as "SPACE" or "START". */
void input_key_name(int key, char *out, int size);
void input_button_name(int button, char *out, int size);

#endif
