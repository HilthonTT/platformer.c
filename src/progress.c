#include "progress.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

/* Followed by the version number. */
static const char HEADER_PREFIX[] = "platformer progress ";

static ProgressRecord records[PROGRESS_MAX];
static int record_count = 0;

/* FNV-1a over the level text. */
uint64_t progress_key(const char *level_text) {
  uint64_t hash = 0xcbf29ce484222325ULL;

  for (const unsigned char *c = (const unsigned char *)level_text; *c != '\0';
       c++) {
    if (*c == '\r') {
      continue;
    }
    hash ^= *c;
    hash *= 0x100000001b3ULL;
  }

  return hash;
}

static ProgressRecord *find(uint64_t key) {
  for (int i = 0; i < record_count; i++) {
    if (records[i].key == key) {
      return &records[i];
    }
  }

  return NULL;
}

const ProgressRecord *progress_find(uint64_t key) {
  return find(key);
}

int progress_record(uint64_t key, const ProgressRun *run) {
  ProgressRecord *record = find(key);

  if (record == NULL) {
    if (record_count >= PROGRESS_MAX) {
      return -1;
    }

    records[record_count++] = (ProgressRecord){
        .key = key,
        .best_time_ms = run->time_ms,
        .best_score = run->score,
        .gems = run->gems,
        .finishes = 1,
        .fewest_deaths = run->deaths,
        .most_coins = run->coins,
        .secret = run->secret,
    };
    return PROGRESS_FIRST | PROGRESS_BEST_TIME | PROGRESS_BEST_SCORE |
           PROGRESS_NEW_GEM | PROGRESS_FEWEST_DEATHS | PROGRESS_MOST_COINS |
           (run->secret ? PROGRESS_SECRET : 0);
  }

  int better = 0;
  record->finishes++;
  if (run->time_ms < record->best_time_ms) {
    record->best_time_ms = run->time_ms;
    better |= PROGRESS_BEST_TIME;
  }

  if (run->score > record->best_score) {
    record->best_score = run->score;
    better |= PROGRESS_BEST_SCORE;
  }

  if ((run->gems & ~record->gems) != 0) {
    record->gems |= run->gems;
    better |= PROGRESS_NEW_GEM;
  }

  if (record->fewest_deaths < 0 || run->deaths < record->fewest_deaths) {
    record->fewest_deaths = run->deaths;
    better |= PROGRESS_FEWEST_DEATHS;
  }

  if (run->coins > record->most_coins) {
    record->most_coins = run->coins;
    better |= PROGRESS_MOST_COINS;
  }

  if (run->secret && !record->secret) {
    record->secret = true;
    better |= PROGRESS_SECRET;
  }

  return better;
}

int progress_count(void) {
  return record_count;
}

void progress_clear(void) {
  record_count = 0;
}

bool progress_parse(const char *text) {
  progress_clear();

  int version = 0;
  size_t header_len = strlen(HEADER_PREFIX);
  if (strncmp(text, HEADER_PREFIX, header_len) == 0 &&
      text[header_len] >= '1' && text[header_len] <= '3' &&
      (text[header_len + 1] == '\n' || text[header_len + 1] == '\r' ||
       text[header_len + 1] == '\0')) {
    version = text[header_len] - '0';
  }
  if (version == 0) {
    return false;
  }

  const char *line = strchr(text, '\n');
  while (line != NULL && record_count < PROGRESS_MAX) {
    line++;
    /* One line at a time, so a short line cannot read into the next. */
    char buf[160];
    size_t len = strcspn(line, "\n");
    if (len >= sizeof(buf)) {
      len = sizeof(buf) - 1;
    }
    memcpy(buf, line, len);
    buf[len] = '\0';

    ProgressRecord r = {.finishes = 1, .fewest_deaths = -1, .most_coins = -1};
    bool ok;
    if (version == 1) {
      ok = sscanf(buf, "%" SCNx64 " %d %d %u", &r.key, &r.best_time_ms,
                  &r.best_score, &r.gems) == 4;
    } else {
      int secret = 0;
      int fields = sscanf(buf, "%" SCNx64 " %d %d %u %d %d %d %d", &r.key,
                          &r.best_time_ms, &r.best_score, &r.gems, &r.finishes,
                          &r.fewest_deaths, &r.most_coins, &secret);
      ok = fields == (version == 2 ? 7 : 8) && r.finishes >= 1 &&
           r.fewest_deaths >= -1 && r.most_coins >= -1 &&
           (secret == 0 || secret == 1);
      r.secret = secret == 1;
    }

    if (ok && r.best_time_ms >= 0 && r.best_score >= 0 && find(r.key) == NULL) {
      records[record_count++] = r;
    }

    line = strchr(line, '\n');
  }

  return true;
}

bool progress_format(char *out, int size) {
  int len = snprintf(out, (size_t)size, "%s3\n", HEADER_PREFIX);

  for (int i = 0; i < record_count && len >= 0 && len < size; i++) {
    const ProgressRecord *r = &records[i];
    len += snprintf(out + len, (size_t)(size - len),
                    "%016" PRIx64 " %d %d %u %d %d %d %d\n", r->key,
                    r->best_time_ms, r->best_score, r->gems, r->finishes,
                    r->fewest_deaths, r->most_coins, r->secret ? 1 : 0);
  }

  return len >= 0 && len < size;
}
