#include "settings.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* raylib's key and gamepad button codes, which the frontend uses. */
enum {
  KEY_CODE_SPACE = 32,
  KEY_CODE_A = 65,
  KEY_CODE_D = 68,
  KEY_CODE_P = 80,
  KEY_CODE_R = 82,
  KEY_CODE_S = 83,
  KEY_CODE_W = 87,
  KEY_CODE_Z = 90,
  KEY_CODE_ESCAPE = 256,
  KEY_CODE_RIGHT = 262,
  KEY_CODE_LEFT = 263,
  KEY_CODE_DOWN = 264,
  KEY_CODE_UP = 265,
  KEY_CODE_MAX = 348,
  PAD_DPAD_UP = 1,
  PAD_DPAD_RIGHT = 2,
  PAD_DPAD_DOWN = 3,
  PAD_DPAD_LEFT = 4,
  PAD_FACE_DOWN = 7,
  PAD_SELECT = 13,
  PAD_START = 15,
  PAD_BUTTON_MAX = 17,
};

static const char *const BIND_NAMES[BIND_COUNT] = {
    "left", "right", "up", "down", "jump", "pause", "restart",
};

const char *settings_bind_name(Bind bind) {
  return (int)bind >= 0 && bind < BIND_COUNT ? BIND_NAMES[bind] : "";
}

Settings settings_default(void) {
  return (Settings){
      .volume = 7,
      .skin = 0,
      .fullscreen = false,
      .show_timer = true,
      .screen_shake = true,
      .lives = false,
      .ghost = true,
      .music = true,
      .keys =
          {
              [BIND_LEFT] = {KEY_CODE_LEFT, KEY_CODE_A},
              [BIND_RIGHT] = {KEY_CODE_RIGHT, KEY_CODE_D},
              [BIND_UP] = {KEY_CODE_UP, KEY_CODE_W},
              [BIND_DOWN] = {KEY_CODE_DOWN, KEY_CODE_S},
              [BIND_JUMP] = {KEY_CODE_SPACE, KEY_CODE_Z},
              [BIND_PAUSE] = {KEY_CODE_ESCAPE, KEY_CODE_P},
              [BIND_RESTART] = {KEY_CODE_R, BIND_NONE},
          },
      .buttons =
          {
              [BIND_LEFT] = PAD_DPAD_LEFT,
              [BIND_RIGHT] = PAD_DPAD_RIGHT,
              [BIND_UP] = PAD_DPAD_UP,
              [BIND_DOWN] = PAD_DPAD_DOWN,
              [BIND_JUMP] = PAD_FACE_DOWN,
              [BIND_PAUSE] = PAD_START,
              [BIND_RESTART] = PAD_SELECT,
          },
  };
}

static bool parse_int(const char *value, int min, int max, int *out) {
  char *end;
  long n = strtol(value, &end, 10);
  if (end == value || *end != '\0' || n < min || n > max) {
    return false;
  }

  *out = (int)n;
  return true;
}

static bool parse_bool(const char *value, bool *out) {
  if (strcmp(value, "true") == 0 || strcmp(value, "1") == 0) {
    *out = true;
    return true;
  }

  if (strcmp(value, "false") == 0 || strcmp(value, "0") == 0) {
    *out = false;
    return true;
  }

  return false;
}

/* "key_<bind> = A B" and "button_<bind> = N". */
static void apply_bind(Settings *s, const char *key, const char *value) {
  for (int b = 0; b < BIND_COUNT; b++) {
    char name[32];
    snprintf(name, sizeof(name), "key_%s", BIND_NAMES[b]);
    if (strcmp(key, name) == 0) {
      int k0;
      int k1;
      char extra;
      if (sscanf(value, "%d %d %c", &k0, &k1, &extra) == 2 && k0 >= 0 &&
          k0 <= KEY_CODE_MAX && k1 >= 0 && k1 <= KEY_CODE_MAX) {
        s->keys[b][0] = k0;
        s->keys[b][1] = k1;
      }
      return;
    }

    snprintf(name, sizeof(name), "button_%s", BIND_NAMES[b]);
    if (strcmp(key, name) == 0) {
      parse_int(value, 0, PAD_BUTTON_MAX, &s->buttons[b]);
      return;
    }
  }
}

static void apply(Settings *s, const char *key, const char *value) {
  if (strcmp(key, "volume") == 0) {
    parse_int(value, 0, SETTINGS_VOLUME_MAX, &s->volume);
  } else if (strcmp(key, "skin") == 0) {
    parse_int(value, 0, SETTINGS_SKIN_COUNT - 1, &s->skin);
  } else if (strcmp(key, "fullscreen") == 0) {
    parse_bool(value, &s->fullscreen);
  } else if (strcmp(key, "show_timer") == 0) {
    parse_bool(value, &s->show_timer);
  } else if (strcmp(key, "screen_shake") == 0) {
    parse_bool(value, &s->screen_shake);
  } else if (strcmp(key, "lives") == 0) {
    parse_bool(value, &s->lives);
  } else if (strcmp(key, "ghost") == 0) {
    parse_bool(value, &s->ghost);
  } else if (strcmp(key, "music") == 0) {
    parse_bool(value, &s->music);
  } else {
    apply_bind(s, key, value);
  }
}

Settings settings_parse(const char *text) {
  Settings settings = settings_default();
  const char *p = text;

  while (*p != '\0') {
    char line[128];
    size_t len = 0;
    while (*p != '\0' && *p != '\n') {
      if (*p != '\r' && len < sizeof(line) - 1) {
        line[len++] = *p;
      }
      p++;
    }
    if (*p == '\n') {
      p++;
    }
    line[len] = '\0';

    char key[64];
    char value[64];
    if (sscanf(line, " %63[a-z_] = %63[^\n]", key, value) == 2) {
      /* Values end at trailing spaces. */
      size_t n = strlen(value);
      while (n > 0 && value[n - 1] == ' ') {
        value[--n] = '\0';
      }
      apply(&settings, key, value);
    }
  }

  return settings;
}

bool settings_format(const Settings *settings, char *out, int size) {
  int len = snprintf(
      out, (size_t)size,
      "volume = %d\n"
      "skin = %d\n"
      "fullscreen = %s\n"
      "show_timer = %s\n"
      "screen_shake = %s\n"
      "lives = %s\n"
      "ghost = %s\n"
      "music = %s\n",
      settings->volume, settings->skin, settings->fullscreen ? "true" : "false",
      settings->show_timer ? "true" : "false",
      settings->screen_shake ? "true" : "false",
      settings->lives ? "true" : "false", settings->ghost ? "true" : "false",
      settings->music ? "true" : "false");

  for (int b = 0; b < BIND_COUNT && len >= 0 && len < size; b++) {
    len += snprintf(out + len, (size_t)(size - len),
                    "key_%s = %d %d\nbutton_%s = %d\n", BIND_NAMES[b],
                    settings->keys[b][0], settings->keys[b][1], BIND_NAMES[b],
                    settings->buttons[b]);
  }

  return len >= 0 && len < size;
}
