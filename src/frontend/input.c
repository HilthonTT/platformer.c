#include "input.h"

#include <math.h>
#include <raylib.h>

enum { GAMEPAD = 0 };

static const float STICK_DEADZONE = 0.5f;
static const float REPEAT_DELAY = 0.35f;
static const float REPEAT_RATE = 0.09f;

/* Stick directions held this frame and last frame, and how long each has
   been held, so the stick works like a d-pad in menus. */
static bool stick_now[4];
static bool stick_before[4];
static float stick_held[4];
static bool stick_repeat[4];
static bool gamepad_active = false;

bool input_gamepad_active(void) {
  return gamepad_active;
}

static bool any_key_down(const int *keys, int count) {
  for (int i = 0; i < count; i++) {
    if (IsKeyDown(keys[i])) {
      return true;
    }
  }
  return false;
}

static bool any_key_pressed(const int *keys, int count, bool repeat) {
  for (int i = 0; i < count; i++) {
    if (IsKeyPressed(keys[i]) || (repeat && IsKeyPressedRepeat(keys[i]))) {
      return true;
    }
  }
  return false;
}

#define KEYS(...)                                                              \
  (const int[]){__VA_ARGS__},                                                  \
      (int)sizeof((int[]){__VA_ARGS__}) / (int)sizeof(int)

void input_update(float dt) {
  float x = 0;
  float y = 0;
  if (IsGamepadAvailable(GAMEPAD)) {
    x = GetGamepadAxisMovement(GAMEPAD, GAMEPAD_AXIS_LEFT_X);
    y = GetGamepadAxisMovement(GAMEPAD, GAMEPAD_AXIS_LEFT_Y);
  }

  bool held[4] = {
      y<-STICK_DEADZONE, y>
          STICK_DEADZONE,
      x<-STICK_DEADZONE, x>
          STICK_DEADZONE,
  };

  if (IsGamepadAvailable(GAMEPAD) &&
      (GetGamepadButtonPressed() != GAMEPAD_BUTTON_UNKNOWN ||
       fabsf(x) > STICK_DEADZONE || fabsf(y) > STICK_DEADZONE)) {
    gamepad_active = true;
  } else if (GetKeyPressed() != 0 || GetMouseDelta().x != 0 ||
             GetMouseDelta().y != 0) {
    gamepad_active = false;
  }

  for (int i = 0; i < 4; i++) {
    stick_before[i] = stick_now[i];
    stick_now[i] = held[i];
    stick_repeat[i] = false;
    if (held[i]) {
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
  return IsGamepadAvailable(GAMEPAD) && IsGamepadButtonPressed(GAMEPAD, button);
}

static bool pad_down(int button) {
  return IsGamepadAvailable(GAMEPAD) && IsGamepadButtonDown(GAMEPAD, button);
}

static bool direction_pressed(int dir, const int *keys, int count, int button) {
  return any_key_pressed(keys, count, true) || pad_pressed(button) ||
         (stick_now[dir] && !stick_before[dir]) || stick_repeat[dir];
}

bool input_pressed(Action action) {
  switch (action) {
  case ACTION_UP:
    return direction_pressed(0, KEYS(KEY_UP, KEY_W),
                             GAMEPAD_BUTTON_LEFT_FACE_UP);
  case ACTION_DOWN:
    return direction_pressed(1, KEYS(KEY_DOWN, KEY_S),
                             GAMEPAD_BUTTON_LEFT_FACE_DOWN);
  case ACTION_LEFT:
    return direction_pressed(2, KEYS(KEY_LEFT, KEY_A),
                             GAMEPAD_BUTTON_LEFT_FACE_LEFT);
  case ACTION_RIGHT:
    return direction_pressed(3, KEYS(KEY_RIGHT, KEY_D),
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
    return any_key_pressed(KEYS(KEY_ESCAPE, KEY_P), false) ||
           pad_pressed(GAMEPAD_BUTTON_MIDDLE_RIGHT);
  case ACTION_RESTART:
    return any_key_pressed(KEYS(KEY_R), false) ||
           pad_pressed(GAMEPAD_BUTTON_MIDDLE_LEFT);
  case ACTION_COUNT:
    break;
  }

  return false;
}

GameInput input_game(void) {
  return (GameInput){
      .left = any_key_down(KEYS(KEY_LEFT, KEY_A)) ||
              pad_down(GAMEPAD_BUTTON_LEFT_FACE_LEFT) || stick_now[2],
      .right = any_key_down(KEYS(KEY_RIGHT, KEY_D)) ||
               pad_down(GAMEPAD_BUTTON_LEFT_FACE_RIGHT) || stick_now[3],
      .up = any_key_down(KEYS(KEY_UP, KEY_W)) ||
            pad_down(GAMEPAD_BUTTON_LEFT_FACE_UP) || stick_now[0],
      .down = any_key_down(KEYS(KEY_DOWN, KEY_S)) ||
              pad_down(GAMEPAD_BUTTON_LEFT_FACE_DOWN) || stick_now[1],
      .jump = any_key_down(KEYS(KEY_SPACE, KEY_Z, KEY_K, KEY_J)) ||
              pad_down(GAMEPAD_BUTTON_RIGHT_FACE_DOWN),
  };
}
