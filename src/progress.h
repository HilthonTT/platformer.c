#ifndef PLATFORMER_PROGRESS_H
#define PLATFORMER_PROGRESS_H

#include <stdbool.h>
#include <stdint.h>

/* Best results for every level the player has finished, kept across runs in
   a small text file. Levels are identified by a hash of their text, so a
   record follows a level whether it is built in or loaded from a file. */

enum { PROGRESS_MAX = 4096 };

typedef struct {
  uint64_t key;
  /* Fastest finish in milliseconds. */
  int best_time_ms;
  int best_score;
  /* Every gem ever collected in a finished run, one bit per gem. */
  unsigned gems;
} ProgressRecord;

uint64_t progress_key(const char *level_text);

/* The record for key, or NULL if the level has not been finished. */
const ProgressRecord *progress_find(uint64_t key);

/* Records a finished run. Returns true if it set a new best time or score,
   collected a new gem, or finished the level for the first time. */
bool progress_record(uint64_t key, int time_ms, int score, unsigned gems);

int progress_count(void);

void progress_clear(void);

/* Replaces the records with those in text. Malformed lines are skipped.
   Returns false, leaving the records empty, if text is not a progress file
   this version can read. */
bool progress_parse(const char *text);

/* Writes the records as text into out. Returns false if it does not fit. */
bool progress_format(char *out, int size);

#endif
