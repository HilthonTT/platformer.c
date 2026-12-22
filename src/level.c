#include "level.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *const THEME_NAMES[THEME_COUNT] = {
    "grass", "sand", "snow", "farm", "candy", "factory", "castle",
};

const char *theme_name(Theme theme) {
  if ((int)theme < 0 || theme >= THEME_COUNT) {
    return "grass";
  }

  return THEME_NAMES[theme];
}

bool theme_from_name(const char *name, Theme *out) {
  for (int i = 0; i < THEME_COUNT; i++) {
    if (strcmp(name, THEME_NAMES[i]) == 0) {
      *out = (Theme)i;
      return true;
    }
  }

  return false;
}

bool tile_is_solid(Tile tile) {
  return tile == TILE_GROUND || tile == TILE_BLOCK || tile == TILE_BOX ||
         tile == TILE_BOX_EMPTY || tile == TILE_LOCK ||
         tile == TILE_BOX_HEART || tile == TILE_BOX_HEART_EMPTY ||
         tile == TILE_RED_SOLID || tile == TILE_BLUE_SOLID;
}

bool tile_is_one_way(Tile tile) {
  return tile == TILE_PLATFORM || tile == TILE_MUSHROOM;
}

static const char BACK_CHARS[] = "#@%Ii-pZj<>nFX*,;tyrqev1234567890ABCDEG";

bool level_back_char_valid(char c) {
  return c != '\0' && strchr(BACK_CHARS, c) != NULL;
}

char level_back_char(const Level *level, int x, int y) {
  if (x < 0 || x >= level->width || y < 0 || y >= level->height ||
      level->back[y][x] == '\0') {
    return ' ';
  }

  return level->back[y][x];
}

Tile level_tile(const Level *level, int x, int y) {
  if (x < 0 || x >= level->width) {
    return TILE_GROUND;
  }

  if (y < 0 || y >= level->height) {
    return TILE_EMPTY;
  }

  return (Tile)level->tiles[y][x];
}

/* Copies the line starting at *p (without its line ending) into out and
   advances *p past it. Returns the line length, or -1 at the end of text. */
static int next_line(const char **p, char *out, int max) {
  if (**p == '\0') {
    return -1;
  }

  int len = 0;
  while (**p != '\0' && **p != '\n') {
    if (**p != '\r' && len < max - 1) {
      out[len++] = **p;
    }
    (*p)++;
  }

  if (**p == '\n') {
    (*p)++;
  }

  out[len] = '\0';
  return len;
}

static char *trim(char *s) {
  while (isspace((unsigned char)*s)) {
    s++;
  }

  size_t len = strlen(s);
  while (len > 0 && isspace((unsigned char)s[len - 1])) {
    s[--len] = '\0';
  }

  return s;
}

static bool parse_header_line(Level *level, char *line, const char **err) {
  char *colon = strchr(line, ':');
  if (colon == NULL) {
    *err = "header lines must look like 'key: value'";
    return false;
  }

  *colon = '\0';
  const char *key = trim(line);
  const char *value = trim(colon + 1);

  if (strcmp(key, "title") == 0) {
    snprintf(level->title, sizeof(level->title), "%s", value);
  } else if (strcmp(key, "theme") == 0) {
    if (!theme_from_name(value, &level->theme)) {
      *err = "unknown theme";
      return false;
    }
  } else if (strcmp(key, "par") == 0) {
    char *end;
    long par = strtol(value, &end, 10);
    if (end == value || *end != '\0' || par < 1 || par > LEVEL_MAX_PAR) {
      *err = "par must be a number of seconds, 1 to 3599";
      return false;
    }
    level->par = (int)par;
  } else if (strcmp(key, "secret") == 0) {
    size_t len = strlen(value);
    if (len == 0 || len >= sizeof(level->secret) ||
        strspn(value, "abcdefghijklmnopqrstuvwxyz0123456789-") != len) {
      *err = "secret must be a level's file name, without .txt";
      return false;
    }
    snprintf(level->secret, sizeof(level->secret), "%s", value);
  } else {
    *err = "unknown header key";
    return false;
  }

  return true;
}

static bool add_spawn(Level *level, SpawnType type, int x, int y,
                      const char **err) {
  if (level->spawn_count >= LEVEL_MAX_SPAWNS) {
    *err = "too many objects";
    return false;
  }

  level->spawns[level->spawn_count++] = (Spawn){.type = type, .x = x, .y = y};
  return true;
}

static bool tile_for_char(char c, Tile *out) {
  switch (c) {
  case '#':
    *out = TILE_GROUND;
    return true;
  case 'B':
    *out = TILE_BLOCK;
    return true;
  case '=':
    *out = TILE_PLATFORM;
    return true;
  case 'H':
    *out = TILE_LADDER;
    return true;
  case '^':
    *out = TILE_SPIKES;
    return true;
  case '~':
    *out = TILE_WATER;
    return true;
  case '?':
    *out = TILE_BOX;
    return true;
  case 'L':
    *out = TILE_LOCK;
    return true;
  case '!':
    *out = TILE_STOP;
    return true;
  case 'm':
    *out = TILE_MUSHROOM;
    return true;
  case '&':
    *out = TILE_BOX_HEART;
    return true;
  case '[':
    *out = TILE_RED_SOLID;
    return true;
  case ']':
    *out = TILE_BLUE_OPEN;
    return true;
  case '%':
    *out = TILE_FAKE;
    return true;
  default:
    return false;
  }
}

static bool spawn_for_char(char c, SpawnType *out) {
  static const struct {
    char c;
    SpawnType type;
  } MAP[] = {
      {'o', SPAWN_COIN},        {'$', SPAWN_GEM},
      {'+', SPAWN_HEART},       {'k', SPAWN_KEY},
      {'f', SPAWN_FOOD},        {'S', SPAWN_SPRING},
      {'c', SPAWN_CHECKPOINT},  {'D', SPAWN_DOOR},
      {'w', SPAWN_WALKER},      {'x', SPAWN_SPIKY},
      {'b', SPAWN_BAT},         {'g', SPAWN_SAW},
      {'M', SPAWN_PLATFORM_H},  {'V', SPAWN_PLATFORM_V},
      {'*', SPAWN_DECOR},       {'C', SPAWN_CRUSHER},
      {'h', SPAWN_HOPPER},      {'W', SPAWN_BIG_WALKER},
      {'l', SPAWN_LEVER},       {'u', SPAWN_BUTTON},
      {'T', SPAWN_TURRET},      {'R', SPAWN_RED_WALKER},
      {'G', SPAWN_GHOST},       {'J', SPAWN_PUMPKIN},
      {'F', SPAWN_FLAME},       {'v', SPAWN_ICICLE},
      {'E', SPAWN_SECRET_DOOR}, {'K', SPAWN_BOSS},
      {'d', SPAWN_DIVER},       {'p', SPAWN_FISH},
      {'a', SPAWN_CRAWLER},     {'s', SPAWN_SNOWBALL},
      {'Q', SPAWN_MIMIC},
  };

  for (size_t i = 0; i < sizeof(MAP) / sizeof(MAP[0]); i++) {
    if (MAP[i].c == c) {
      *out = MAP[i].type;
      return true;
    }
  }

  return false;
}

bool level_char_is_object(char c) {
  SpawnType type;
  return spawn_for_char(c, &type);
}

static bool parse_cell(Level *level, char c, int x, int y, bool *has_start,
                       bool *has_door, const char **err) {
  Tile tile;
  if (c == ' ' || c == '.') {
    return true;
  }

  if (tile_for_char(c, &tile)) {
    level->tiles[y][x] = (unsigned char)tile;
    return true;
  }

  if (c == 'P') {
    if (*has_start) {
      *err = "more than one player start";
      return false;
    }
    *has_start = true;
    level->start_x = x;
    level->start_y = y;
    return true;
  }

  SpawnType type;
  if (!spawn_for_char(c, &type)) {
    *err = "unknown character in map";
    return false;
  }

  if (type == SPAWN_DOOR) {
    *has_door = true;
  } else if (type == SPAWN_GEM) {
    if (level->gem_count >= LEVEL_MAX_GEMS) {
      *err = "too many gems";
      return false;
    }
    level->gem_count++;
  } else if (type == SPAWN_COIN) {
    level->coin_count++;
  }

  return add_spawn(level, type, x, y, err);
}

static bool parse(Level *level, const char *text, const char **err,
                  bool draft) {
  static char line[LEVEL_MAX_WIDTH * 4];
  static char back_line[LEVEL_MAX_WIDTH * 4];
  const char *dummy;
  if (err == NULL) {
    err = &dummy;
  }

  memset(level, 0, sizeof(*level));
  snprintf(level->title, sizeof(level->title), "Untitled");

  const char *p = text;
  /* Windows editors may start a file with a UTF-8 byte order mark. */
  if (strncmp(p, "\xEF\xBB\xBF", 3) == 0) {
    p += 3;
  }
  bool in_map = false;
  int len;

  while (!in_map && (len = next_line(&p, line, (int)sizeof(line))) >= 0) {
    char *trimmed = trim(line);
    if (trimmed[0] == '\0' || trimmed[0] == ';') {
      continue;
    }

    if (strcmp(trimmed, "---") == 0) {
      in_map = true;
    } else if (!parse_header_line(level, trimmed, err)) {
      return false;
    }
  }

  if (!in_map) {
    *err = "missing '---' line before the map";
    return false;
  }

  bool has_start = false;
  bool has_door = false;
  bool in_back = false;
  int y = 0;
  int front_rows = 0;

  while ((len = next_line(&p, line, (int)sizeof(line))) >= 0) {
    if (!in_back && strcmp(trim(strcpy(back_line, line)), "---") == 0) {
      in_back = true;
      level->has_back = true;
      front_rows = y;
      y = 0;
      continue;
    }

    if (len > LEVEL_MAX_WIDTH) {
      *err = "map is too wide";
      return false;
    }

    if (y >= LEVEL_MAX_HEIGHT) {
      /* Blank lines past the last row are dropped below anyway. */
      if (!draft && strspn(line, " .") == (size_t)len) {
        continue;
      }
      *err = "map is too tall";
      return false;
    }

    for (int x = 0; x < len; x++) {
      if (in_back) {
        if (line[x] == ' ' || line[x] == '.') {
          continue;
        }
        if (!level_back_char_valid(line[x])) {
          *err = "unknown character in back layer";
          return false;
        }
        level->back[y][x] = line[x];
      } else if (!parse_cell(level, line[x], x, y, &has_start, &has_door,
                             err)) {
        return false;
      }
    }

    if (len > level->width) {
      level->width = len;
    }
    y++;
  }

  /* Blank trailing lines add nothing. */
  level->height = in_back && front_rows > y ? front_rows : y;
  while (level->height > 0) {
    bool blank = true;
    for (int x = 0; x < level->width; x++) {
      if (level->tiles[level->height - 1][x] != TILE_EMPTY) {
        blank = false;
        break;
      }
    }

    for (int x = 0; blank && x < level->width; x++) {
      if (level->back[level->height - 1][x] != '\0') {
        blank = false;
      }
    }

    for (int i = 0; blank && i < level->spawn_count; i++) {
      if (level->spawns[i].y == level->height - 1) {
        blank = false;
      }
    }

    if (draft || !blank || (has_start && level->start_y == level->height - 1)) {
      break;
    }
    level->height--;
  }

  /* An object drawn inside a pool sits in water, not in a dry hole. */
  for (int i = 0; i < level->spawn_count; i++) {
    int sx = level->spawns[i].x;
    int sy = level->spawns[i].y;
    if (level->tiles[sy][sx] == TILE_EMPTY &&
        (level_tile(level, sx - 1, sy) == TILE_WATER ||
         level_tile(level, sx + 1, sy) == TILE_WATER ||
         level_tile(level, sx, sy - 1) == TILE_WATER)) {
      level->tiles[sy][sx] = TILE_WATER;
    }
  }

  /* One drawn inside a fake wall is hidden in it, and so are objects next
     to it, so a row of them can fill a hidden room. */
  for (bool changed = true; changed;) {
    changed = false;
    for (int i = 0; i < level->spawn_count; i++) {
      int sx = level->spawns[i].x;
      int sy = level->spawns[i].y;
      if (level->tiles[sy][sx] == TILE_EMPTY &&
          (level_tile(level, sx - 1, sy) == TILE_FAKE ||
           level_tile(level, sx + 1, sy) == TILE_FAKE ||
           level_tile(level, sx, sy - 1) == TILE_FAKE)) {
        level->tiles[sy][sx] = TILE_FAKE;
        changed = true;
      }
    }
  }

  if (draft) {
    if (!has_start) {
      level->start_x = -1;
      level->start_y = -1;
    }
    return true;
  }

  if (level->width == 0 || level->height == 0) {
    *err = "empty map";
    return false;
  }

  if (!has_start) {
    *err = "map has no player start 'P'";
    return false;
  }

  if (!has_door) {
    *err = "map has no exit door 'D'";
    return false;
  }

  return true;
}

bool level_parse(Level *level, const char *text, const char **err) {
  return parse(level, text, err, false);
}

bool level_parse_draft(Level *level, const char *text, const char **err) {
  return parse(level, text, err, true);
}

static char tile_char(Tile tile) {
  switch (tile) {
  case TILE_GROUND:
    return '#';
  case TILE_BLOCK:
    return 'B';
  case TILE_PLATFORM:
    return '=';
  case TILE_LADDER:
    return 'H';
  case TILE_SPIKES:
    return '^';
  case TILE_WATER:
    return '~';
  case TILE_BOX:
  case TILE_BOX_EMPTY:
    return '?';
  case TILE_LOCK:
    return 'L';
  case TILE_STOP:
    return '!';
  case TILE_MUSHROOM:
    return 'm';
  case TILE_BOX_HEART:
  case TILE_BOX_HEART_EMPTY:
    return '&';
  case TILE_RED_SOLID:
  case TILE_RED_OPEN:
    return '[';
  case TILE_BLUE_SOLID:
  case TILE_BLUE_OPEN:
    return ']';
  case TILE_FAKE:
  case TILE_FAKE_SEEN:
    return '%';
  case TILE_EMPTY:
    break;
  }
  return ' ';
}

static char spawn_char(SpawnType type) {
  static const char CHARS[] = "o$+kfScDwxbgMV*ChWluTRGJFvEKdpasQ";
  _Static_assert(sizeof(CHARS) - 1 == (size_t)SPAWN_MIMIC + 1,
                 "every spawn type needs its map character here");
  return (int)type >= 0 && (size_t)type < sizeof(CHARS) - 1 ? CHARS[type] : ' ';
}

char level_cell_char(const Level *level, int x, int y) {
  if (x < 0 || x >= level->width || y < 0 || y >= level->height) {
    return ' ';
  }

  if (x == level->start_x && y == level->start_y) {
    return 'P';
  }

  for (int i = 0; i < level->spawn_count; i++) {
    if (level->spawns[i].x == x && level->spawns[i].y == y) {
      return spawn_char(level->spawns[i].type);
    }
  }

  return tile_char((Tile)level->tiles[y][x]);
}

int medal_time_ms(int par, Medal medal) {
  switch (par > 0 ? medal : MEDAL_NONE) {
  case MEDAL_GOLD:
    return par * 1000;
  case MEDAL_SILVER:
    return par * 1500;
  case MEDAL_BRONZE:
    return par * 2000;
  case MEDAL_NONE:
    break;
  }

  return 0;
}

Medal medal_for_time(int par, int time_ms) {
  for (Medal m = MEDAL_GOLD; m > MEDAL_NONE; m--) {
    if (par > 0 && time_ms <= medal_time_ms(par, m)) {
      return m;
    }
  }

  return MEDAL_NONE;
}

bool level_format(const Level *level, char *out, int size) {
  int len = snprintf(out, (size_t)size, "title: %s\ntheme: %s\n", level->title,
                     theme_name(level->theme));
  if (level->par > 0 && len >= 0 && len < size) {
    len += snprintf(out + len, (size_t)(size - len), "par: %d\n", level->par);
  }
  if (level->secret[0] != '\0' && len >= 0 && len < size) {
    len += snprintf(out + len, (size_t)(size - len), "secret: %s\n",
                    level->secret);
  }
  if (len >= 0 && len < size) {
    len += snprintf(out + len, (size_t)(size - len), "---\n");
  }

  static char row[LEVEL_MAX_WIDTH + 2];
  for (int y = 0; y < level->height && len >= 0 && len < size; y++) {
    int n = 0;
    for (int x = 0; x < level->width; x++) {
      row[n++] = level_cell_char(level, x, y);
    }
    /* Every row is written full width, ending in '.' rather than a space
       an editor might strip, so the map keeps its width and blank rows. */
    if (n > 0 && row[n - 1] == ' ') {
      row[n - 1] = '.';
    }
    row[n] = '\0';
    len += snprintf(out + len, (size_t)(size - len), "%s\n", row);
  }

  if (!level->has_back) {
    return len >= 0 && len < size;
  }

  /* The back layer, cut after its last row with anything in it. */
  int rows = 0;
  for (int y = 0; y < level->height; y++) {
    for (int x = 0; x < level->width; x++) {
      if (level->back[y][x] != '\0') {
        rows = y + 1;
      }
    }
  }
  if (len >= 0 && len < size) {
    len += snprintf(out + len, (size_t)(size - len), "---\n");
  }
  for (int y = 0; y < rows && len >= 0 && len < size; y++) {
    int n = 0;
    for (int x = 0; x < level->width; x++) {
      row[n++] = level_back_char(level, x, y);
    }
    while (n > 0 && row[n - 1] == ' ') {
      n--;
    }
    row[n] = '\0';
    len += snprintf(out + len, (size_t)(size - len), "%s\n", row);
  }

  return len >= 0 && len < size;
}
