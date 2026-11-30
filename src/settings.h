#ifndef PLATFORMER_SETTINGS_H
#define PLATFORMER_SETTINGS_H

#include <stdbool.h>

enum {
  SETTINGS_VOLUME_MAX = 10,
  SETTINGS_SKIN_COUNT = 5,
  /* Lives per level when lives are on. */
  SETTINGS_LIVES = 3,
};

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
} Settings;

Settings settings_default(void);

/* Reads key = value lines over the defaults. Unknown keys and bad values are
   ignored, so files from newer versions still load. */
Settings settings_parse(const char *text);

/* Writes settings as text into out. Returns false if it does not fit. */
bool settings_format(const Settings *settings, char *out, int size);

#endif
