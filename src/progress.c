#include "progress.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

static const char HEADER[] = "platformer progress 1";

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

bool progress_record(uint64_t key, int time_ms, int score, unsigned gems) {
  ProgressRecord *record = find(key);

  if (record == NULL) {
    if (record_count >= PROGRESS_MAX) {
      return false;
    }

    records[record_count++] = (ProgressRecord){
        .key = key,
        .best_time_ms = time_ms,
        .best_score = score,
        .gems = gems,
    };
    return true;
  }

  bool better = false;
  if (time_ms < record->best_time_ms) {
    record->best_time_ms = time_ms;
    better = true;
  }

  if (score > record->best_score) {
    record->best_score = score;
    better = true;
  }

  if ((gems & ~record->gems) != 0) {
    record->gems |= gems;
    better = true;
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

  size_t header_len = strlen(HEADER);
  if (strncmp(text, HEADER, header_len) != 0 ||
      (text[header_len] != '\n' && text[header_len] != '\r' &&
       text[header_len] != '\0')) {
    return false;
  }

  const char *line = strchr(text, '\n');
  while (line != NULL && record_count < PROGRESS_MAX) {
    line++;

    uint64_t key;
    int time_ms;
    int score;
    unsigned gems;
    if (sscanf(line, "%" SCNx64 " %d %d %u", &key, &time_ms, &score, &gems) ==
            4 &&
        time_ms >= 0 && score >= 0 && find(key) == NULL) {
      records[record_count++] = (ProgressRecord){key, time_ms, score, gems};
    }

    line = strchr(line, '\n');
  }

  return true;
}

bool progress_format(char *out, int size) {
  int len = snprintf(out, (size_t)size, "%s\n", HEADER);

  for (int i = 0; i < record_count && len >= 0 && len < size; i++) {
    const ProgressRecord *r = &records[i];
    len +=
        snprintf(out + len, (size_t)(size - len), "%016" PRIx64 " %d %d %u\n",
                 r->key, r->best_time_ms, r->best_score, r->gems);
  }

  return len >= 0 && len < size;
}
