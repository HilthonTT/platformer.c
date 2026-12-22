#include "ghost.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static const char HEADER[] = "platformer ghost 1";

void ghost_clear(Ghost *ghost) {
  ghost->count = 0;
}

void ghost_record(Ghost *ghost, const Game *game) {
  if (game->status != GAME_PLAYING && game->status != GAME_WON) {
    return;
  }

  /* One sample per interval of game time, the first at time 0. */
  int due = (int)floorf(game->time / GHOST_INTERVAL) + 1;
  if (ghost->count >= due || ghost->count >= GHOST_MAX_FRAMES) {
    return;
  }

  const Player *p = &game->player;
  unsigned flags = 0;
  if (p->facing < 0) {
    flags |= GHOST_LEFT;
  }
  if (p->walk_time > 0) {
    flags |= GHOST_WALKING;
  }
  if (!p->on_ground && !p->climbing) {
    flags |= GHOST_AIRBORNE;
  }
  if (p->climbing) {
    flags |= GHOST_CLIMBING;
  }

  GhostFrame frame = {
      .x = (int16_t)lroundf(p->x),
      .y = (int16_t)lroundf(p->y),
      .flags = (uint8_t)flags,
  };

  /* After a stall, repeat the sample so frames stay one interval apart. */
  while (ghost->count < due && ghost->count < GHOST_MAX_FRAMES) {
    ghost->frames[ghost->count++] = frame;
  }
}

bool ghost_at(const Ghost *ghost, float time, float *x, float *y,
              unsigned *flags) {
  if (ghost->count == 0 || time < 0) {
    return false;
  }

  float pos = time / GHOST_INTERVAL;
  int i = (int)floorf(pos);
  if (i >= ghost->count) {
    return false;
  }

  const GhostFrame *a = &ghost->frames[i];
  const GhostFrame *b = i + 1 < ghost->count ? &ghost->frames[i + 1] : a;
  float k = pos - (float)i;
  *x = (float)a->x + (float)(b->x - a->x) * k;
  *y = (float)a->y + (float)(b->y - a->y) * k;
  *flags = a->flags;
  return true;
}

bool ghost_parse(Ghost *ghost, const char *text) {
  ghost_clear(ghost);

  size_t header_len = strlen(HEADER);
  if (strncmp(text, HEADER, header_len) != 0 ||
      (text[header_len] != '\n' && text[header_len] != '\r')) {
    return false;
  }

  const char *line = strchr(text, '\n');
  while (line != NULL && ghost->count < GHOST_MAX_FRAMES) {
    line++;
    /* One line at a time: a short line cannot read into the next, and
       sscanf does not measure the whole rest of the text for each. */
    char buf[64];
    size_t len = strcspn(line, "\n");
    if (len >= sizeof(buf)) {
      len = sizeof(buf) - 1;
    }
    memcpy(buf, line, len);
    buf[len] = '\0';

    int x;
    int y;
    unsigned flags;
    if (sscanf(buf, "%d %d %u", &x, &y, &flags) == 3 && x >= INT16_MIN &&
        x <= INT16_MAX && y >= INT16_MIN && y <= INT16_MAX && flags <= 0xff) {
      ghost->frames[ghost->count++] =
          (GhostFrame){(int16_t)x, (int16_t)y, (uint8_t)flags};
    }

    line = strchr(line, '\n');
  }

  return true;
}

bool ghost_format(const Ghost *ghost, char *out, int size) {
  int len = snprintf(out, (size_t)size, "%s\n", HEADER);

  for (int i = 0; i < ghost->count && len >= 0 && len < size; i++) {
    const GhostFrame *f = &ghost->frames[i];
    len += snprintf(out + len, (size_t)(size - len), "%d %d %u\n", f->x, f->y,
                    (unsigned)f->flags);
  }

  return len >= 0 && len < size;
}
