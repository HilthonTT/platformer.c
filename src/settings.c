#include "settings.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

Settings settings_default(void) {
  return (Settings){
      .volume = 7,
      .skin = 0,
      .fullscreen = false,
      .show_timer = true,
      .screen_shake = true,
      .lives = false,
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
    if (sscanf(line, " %63[a-z_] = %63s", key, value) == 2) {
      apply(&settings, key, value);
    }
  }

  return settings;
}

bool settings_format(const Settings *settings, char *out, int size) {
  int len = snprintf(out, (size_t)size,
                     "volume = %d\n"
                     "skin = %d\n"
                     "fullscreen = %s\n"
                     "show_timer = %s\n"
                     "screen_shake = %s\n"
                     "lives = %s\n",
                     settings->volume, settings->skin,
                     settings->fullscreen ? "true" : "false",
                     settings->show_timer ? "true" : "false",
                     settings->screen_shake ? "true" : "false",
                     settings->lives ? "true" : "false");
  return len >= 0 && len < size;
}
