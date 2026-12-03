#include "input.h"

#include <math.h>
#include <raylib.h>
#include <stdio.h>

enum { MAX_GAMEPADS = 4 };

static const float STICK_DEADZONE = 0.5f;
static const float REPEAT_DELAY = 0.35f;
static const float REPEAT_RATE = 0.09f;

/* Stick directions held this frame and last frame, and how long each
   direction has been held on the stick or d-pad, so both repeat in menus. */
static bool stick_now[4];
static bool stick_before[4];
static float stick_held[4];
static bool stick_repeat[4];
static bool gamepad_active = false;
/* The controller that was used last; any connected one can play. */
static int pad = 0;

static Settings bindings;
static bool have_bindings = false;

void input_set_bindings(const Settings *settings) {
  bindings = *settings;
  have_bindings = true;
}

static const Settings *binds(void) {
  if (!have_bindings) {
    bindings = settings_default();
    have_bindings = true;
  }
  return &bindings;
}

bool input_gamepad_active(void) {
  return gamepad_active;
}

static bool any_key_down(const int *keys, int count) {
  for (int i = 0; i < count; i++) {
    if (keys[i] != BIND_NONE && IsKeyDown(keys[i])) {
      return true;
    }
  }
  return false;
}

static bool any_key_pressed(const int *keys, int count, bool repeat) {
  for (int i = 0; i < count; i++) {
    if (keys[i] != BIND_NONE &&
        (IsKeyPressed(keys[i]) || (repeat && IsKeyPressedRepeat(keys[i])))) {
      return true;
    }
  }
  return false;
}

#define KEYS(...)                                                              \
  (const int[]){__VA_ARGS__},                                                  \
      (int)sizeof((int[]){__VA_ARGS__}) / (int)sizeof(int)

/* Whether controller i did anything this frame. */
static bool pad_touched(int i) {
  if (!IsGamepadAvailable(i)) {
    return false;
  }
  for (int b = 1; b <= GAMEPAD_BUTTON_RIGHT_THUMB; b++) {
    if (IsGamepadButtonPressed(i, b)) {
      return true;
    }
  }
  return fabsf(GetGamepadAxisMovement(i, GAMEPAD_AXIS_LEFT_X)) >
             STICK_DEADZONE ||
         fabsf(GetGamepadAxisMovement(i, GAMEPAD_AXIS_LEFT_Y)) > STICK_DEADZONE;
}

void input_update(float dt) {
  bool touched = false;
  for (int i = 0; i < MAX_GAMEPADS; i++) {
    if (pad_touched(i)) {
      pad = i;
      touched = true;
      break;
    }
  }
  if (!IsGamepadAvailable(pad)) {
    for (int i = 0; i < MAX_GAMEPADS; i++) {
      if (IsGamepadAvailable(i)) {
        pad = i;
        break;
      }
    }
  }

  float x = 0;
  float y = 0;
  if (IsGamepadAvailable(pad)) {
    x = GetGamepadAxisMovement(pad, GAMEPAD_AXIS_LEFT_X);
    y = GetGamepadAxisMovement(pad, GAMEPAD_AXIS_LEFT_Y);
  }

  // clang-format off
  bool held[4] = {y < -STICK_DEADZONE, y > STICK_DEADZONE,
                  x < -STICK_DEADZONE, x > STICK_DEADZONE};
  // clang-format on

  /* The d-pad repeats in menus like the stick; raylib only reports its
     presses. */
  static const int DPAD[4] = {
      GAMEPAD_BUTTON_LEFT_FACE_UP, GAMEPAD_BUTTON_LEFT_FACE_DOWN,
      GAMEPAD_BUTTON_LEFT_FACE_LEFT, GAMEPAD_BUTTON_LEFT_FACE_RIGHT};

  if (touched) {
    gamepad_active = true;
  } else if (GetKeyPressed() != 0 || GetMouseDelta().x != 0 ||
             GetMouseDelta().y != 0) {
    gamepad_active = false;
  }

  for (int i = 0; i < 4; i++) {
    stick_before[i] = stick_now[i];
    stick_now[i] = held[i];
    stick_repeat[i] = false;
    if (held[i] ||
        (IsGamepadAvailable(pad) && IsGamepadButtonDown(pad, DPAD[i]))) {
      float before = stick_held[i];
      stick_held[i] += dt;
      if (before >= REPEAT_DELAY &&
          (int)((stick_held[i] - REPEAT_DELAY) / REPEAT_RATE) !=
              (int)((before - REPEAT_DELAY) / REPEAT_RATE)) {
        stick_repeat[i] = true;
      }
    } else {
      stick_held[i] = 0;
    }
  }
}

static bool pad_pressed(int button) {
  return button != BIND_NONE && IsGamepadAvailable(pad) &&
         IsGamepadButtonPressed(pad, button);
}

static bool pad_down(int button) {
  return button != BIND_NONE && IsGamepadAvailable(pad) &&
         IsGamepadButtonDown(pad, button);
}

bool input_button_pressed(int button) {
  return pad_pressed(button);
}

bool input_button_down(int button) {
  return pad_down(button);
}

static bool bind_down(Bind b) {
  return any_key_down(binds()->keys[b], BIND_KEYS) ||
         pad_down(binds()->buttons[b]);
}

static bool bind_pressed(Bind b, bool repeat) {
  return any_key_pressed(binds()->keys[b], BIND_KEYS, repeat) ||
         pad_pressed(binds()->buttons[b]);
}

static int first_key(Bind b) {
  for (int k = 0; k < BIND_KEYS; k++) {
    if (binds()->keys[b][k] != BIND_NONE) {
      return binds()->keys[b][k];
    }
  }
  return BIND_NONE;
}

static bool pause_unbound(void) {
  return first_key(BIND_PAUSE) == BIND_NONE;
}

/* Menu directions: the arrow keys and d-pad always, plus the bindings. */
static bool direction_pressed(int dir, Bind bind, int key, int button) {
  return any_key_pressed(KEYS(key), true) || bind_pressed(bind, true) ||
         pad_pressed(button) || (stick_now[dir] && !stick_before[dir]) ||
         stick_repeat[dir];
}

bool input_pressed(Action action) {
  switch (action) {
  case ACTION_UP:
    return direction_pressed(0, BIND_UP, KEY_UP, GAMEPAD_BUTTON_LEFT_FACE_UP);
  case ACTION_DOWN:
    return direction_pressed(1, BIND_DOWN, KEY_DOWN,
                             GAMEPAD_BUTTON_LEFT_FACE_DOWN);
  case ACTION_LEFT:
    return direction_pressed(2, BIND_LEFT, KEY_LEFT,
                             GAMEPAD_BUTTON_LEFT_FACE_LEFT);
  case ACTION_RIGHT:
    return direction_pressed(3, BIND_RIGHT, KEY_RIGHT,
                             GAMEPAD_BUTTON_LEFT_FACE_RIGHT);
  case ACTION_CONFIRM:
    /* Alt+Enter toggles fullscreen instead. */
    if (IsKeyDown(KEY_LEFT_ALT) || IsKeyDown(KEY_RIGHT_ALT)) {
      return any_key_pressed(KEYS(KEY_SPACE, KEY_Z), false) ||
             pad_pressed(GAMEPAD_BUTTON_RIGHT_FACE_DOWN);
    }
    return any_key_pressed(KEYS(KEY_ENTER, KEY_KP_ENTER, KEY_SPACE, KEY_Z),
                           false) ||
           pad_pressed(GAMEPAD_BUTTON_RIGHT_FACE_DOWN);
  case ACTION_BACK:
    return any_key_pressed(KEYS(KEY_ESCAPE, KEY_BACKSPACE, KEY_X), false) ||
           pad_pressed(GAMEPAD_BUTTON_RIGHT_FACE_RIGHT);
  case ACTION_PAUSE:
    /* Pause is the only way out of a level, so with no key bound to it Esc
       still pauses. */
    return bind_pressed(BIND_PAUSE, false) ||
           (pause_unbound() && IsKeyPressed(KEY_ESCAPE));
  case ACTION_RESTART:
    return bind_pressed(BIND_RESTART, false);
  case ACTION_EDIT:
    return any_key_pressed(KEYS(KEY_E), false) ||
           pad_pressed(GAMEPAD_BUTTON_RIGHT_FACE_UP);
  case ACTION_COUNT:
    break;
  }

  return false;
}

GameInput input_game(void) {
  return (GameInput){
      .left = bind_down(BIND_LEFT) || stick_now[2],
      .right = bind_down(BIND_RIGHT) || stick_now[3],
      .up = bind_down(BIND_UP) || stick_now[0],
      .down = bind_down(BIND_DOWN) || stick_now[1],
      .jump = bind_down(BIND_JUMP),
  };
}

int input_bound_key(Bind bind, int slot) {
  if ((int)bind < 0 || bind >= BIND_COUNT || slot < 0 || slot >= BIND_KEYS) {
    return BIND_NONE;
  }
  return binds()->keys[bind][slot];
}

int input_prompt_key(Bind bind) {
  if ((int)bind < 0 || bind >= BIND_COUNT) {
    return BIND_NONE;
  }
  if (bind == BIND_PAUSE && pause_unbound()) {
    return KEY_ESCAPE;
  }
  return first_key(bind);
}

int input_bound_button(Bind bind) {
  if ((int)bind < 0 || bind >= BIND_COUNT) {
    return BIND_NONE;
  }
  return binds()->buttons[bind];
}

int input_key_pressed_any(void) {
  /* GetKeyPressed's queue is also read in input_update, so scan instead. */
  for (int key = KEY_SPACE; key <= KEY_KB_MENU; key++) {
    if (IsKeyPressed(key)) {
      return key;
    }
  }
  return BIND_NONE;
}

int input_button_pressed_any(void) {
  if (!IsGamepadAvailable(pad)) {
    return BIND_NONE;
  }
  for (int b = 1; b <= GAMEPAD_BUTTON_RIGHT_THUMB; b++) {
    if (IsGamepadButtonPressed(pad, b)) {
      return b;
    }
  }
  return BIND_NONE;
}

void input_key_name(int key, char *out, int size) {
  if ((key >= KEY_A && key <= KEY_Z) || (key >= KEY_ZERO && key <= KEY_NINE)) {
    snprintf(out, (size_t)size, "%c", (char)key);
    return;
  }
  if (key >= KEY_F1 && key <= KEY_F12) {
    snprintf(out, (size_t)size, "F%d", key - KEY_F1 + 1);
    return;
  }
  if (key >= KEY_KP_0 && key <= KEY_KP_9) {
    snprintf(out, (size_t)size, "NUM%d", key - KEY_KP_0);
    return;
  }

  static const struct {
    int key;
    const char *name;
  } NAMES[] = {
      {BIND_NONE, "-"},
      {KEY_SPACE, "SPACE"},
      {KEY_ESCAPE, "ESC"},
      {KEY_ENTER, "ENTER"},
      {KEY_TAB, "TAB"},
      {KEY_BACKSPACE, "BKSP"},
      {KEY_LEFT, "LEFT"},
      {KEY_RIGHT, "RIGHT"},
      {KEY_UP, "UP"},
      {KEY_DOWN, "DOWN"},
      {KEY_LEFT_SHIFT, "SHIFT"},
      {KEY_RIGHT_SHIFT, "SHIFT"},
      {KEY_LEFT_CONTROL, "CTRL"},
      {KEY_RIGHT_CONTROL, "CTRL"},
      {KEY_LEFT_ALT, "ALT"},
      {KEY_RIGHT_ALT, "ALT"},
      {KEY_COMMA, ","},
      {KEY_PERIOD, "."},
      {KEY_SLASH, "/"},
      {KEY_SEMICOLON, ";"},
      {KEY_APOSTROPHE, "'"},
      {KEY_MINUS, "-"},
      {KEY_EQUAL, "="},
      {KEY_LEFT_BRACKET, "["},
      {KEY_RIGHT_BRACKET, "]"},
  };

  for (size_t i = 0; i < sizeof(NAMES) / sizeof(NAMES[0]); i++) {
    if (NAMES[i].key == key) {
      snprintf(out, (size_t)size, "%s", NAMES[i].name);
      return;
    }
  }
  snprintf(out, (size_t)size, "KEY%d", key);
}

void input_button_name(int button, char *out, int size) {
  static const char *const NAMES[] = {
      [GAMEPAD_BUTTON_UNKNOWN] = "-",
      [GAMEPAD_BUTTON_LEFT_FACE_UP] = "UP",
      [GAMEPAD_BUTTON_LEFT_FACE_RIGHT] = "RIGHT",
      [GAMEPAD_BUTTON_LEFT_FACE_DOWN] = "DOWN",
      [GAMEPAD_BUTTON_LEFT_FACE_LEFT] = "LEFT",
      [GAMEPAD_BUTTON_RIGHT_FACE_UP] = "Y",
      [GAMEPAD_BUTTON_RIGHT_FACE_RIGHT] = "B",
      [GAMEPAD_BUTTON_RIGHT_FACE_DOWN] = "A",
      [GAMEPAD_BUTTON_RIGHT_FACE_LEFT] = "X",
      [GAMEPAD_BUTTON_LEFT_TRIGGER_1] = "LB",
      [GAMEPAD_BUTTON_LEFT_TRIGGER_2] = "LT",
      [GAMEPAD_BUTTON_RIGHT_TRIGGER_1] = "RB",
      [GAMEPAD_BUTTON_RIGHT_TRIGGER_2] = "RT",
      [GAMEPAD_BUTTON_MIDDLE_LEFT] = "SELECT",
      [GAMEPAD_BUTTON_MIDDLE] = "HOME",
      [GAMEPAD_BUTTON_MIDDLE_RIGHT] = "START",
      [GAMEPAD_BUTTON_LEFT_THUMB] = "L3",
      [GAMEPAD_BUTTON_RIGHT_THUMB] = "R3",
  };
  int count = (int)(sizeof(NAMES) / sizeof(NAMES[0]));
  snprintf(out, (size_t)size, "%s",
           button >= 0 && button < count ? NAMES[button] : "?");
}
