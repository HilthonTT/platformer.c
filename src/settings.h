#ifndef PLATFORMER_SETTINGS_H
#define PLATFORMER_SETTINGS_H

#include <stdbool.h>

enum {
  SETTINGS_VOLUME_MAX = 10,
  SETTINGS_SKIN_COUNT = 5,
  /* Lives per level when lives are on. */
  SETTINGS_LIVES = 3,
  /* Keys per bound action. */
  BIND_KEYS = 2,
  /* Key and button codes are raylib's; 0 means unbound. */
  BIND_NONE = 0,
};

/* The game controls a player can rebind. Menus always also take the arrow
   keys, Enter and Escape, so a bad binding cannot lock anyone out. */
typedef enum {
  BIND_LEFT,
  BIND_RIGHT,
  BIND_UP,
  BIND_DOWN,
  BIND_JUMP,
  BIND_PAUSE,
  BIND_RESTART,
  BIND_COUNT,
} Bind;

typedef struct {
  int volume;
  /* Which astronaut the player plays as. */
  int skin;
  bool fullscreen;
  bool show_timer;
  /* Shakes the screen on hits and stomps. */
  bool screen_shake;
  /* SETTINGS_LIVES lives per level, then game over. */
  bool lives;
  /* Shows the best run of a level as a ghost. */
  bool ghost;
  /* Plays the background music. */
  bool music;
  int keys[BIND_COUNT][BIND_KEYS];
  int buttons[BIND_COUNT];
} Settings;

Settings settings_default(void);

/* The name of bind, as used in the settings file and the controls screen. */
const char *settings_bind_name(Bind bind);

/* Reads key = value lines over the defaults. Unknown keys and bad values are
   ignored, so files from newer versions still load. */
Settings settings_parse(const char *text);

/* Writes settings as text into out. Returns false if it does not fit. */
bool settings_format(const Settings *settings, char *out, int size);

#endif
