#ifndef PLATFORMER_PROGRESS_H
#define PLATFORMER_PROGRESS_H

#include <stdbool.h>
#include <stdint.h>

/* Best results for every level the player has finished, kept across runs in
   a small text file. Custom levels are identified by progress_key, a hash of
   their text, so a record follows a file wherever it is. Built-in levels use
   levels_key, which stays the same when a level is edited. */

enum { PROGRESS_MAX = 4096 };

typedef struct {
  uint64_t key;
  /* Fastest finish in milliseconds. */
  int best_time_ms;
  int best_score;
  /* Every gem ever collected in a finished run, one bit per gem. */
  unsigned gems;
  /* How many times the level was finished. */
  int finishes;
  /* Fewest deaths and most coins in a finished run, or -1 if unknown (for
     records from version 1 files). */
  int fewest_deaths;
  int most_coins;
} ProgressRecord;

/* One finished run. */
typedef struct {
  int time_ms;
  int score;
  unsigned gems;
  int deaths;
  int coins;
} ProgressRun;

/* What a recorded run improved, as bits. */
enum {
  PROGRESS_FIRST = 1 << 0,
  PROGRESS_BEST_TIME = 1 << 1,
  PROGRESS_BEST_SCORE = 1 << 2,
  PROGRESS_NEW_GEM = 1 << 3,
  PROGRESS_FEWEST_DEATHS = 1 << 4,
  PROGRESS_MOST_COINS = 1 << 5,
};

uint64_t progress_key(const char *level_text);

/* The record for key, or NULL if the level has not been finished. */
const ProgressRecord *progress_find(uint64_t key);

/* Records a finished run. Returns the PROGRESS_ bits for what it improved;
   a first finish sets them all. The finish count always goes up, so the
   records change even when this returns 0. Returns -1 if there is no room
   for a new record. */
int progress_record(uint64_t key, const ProgressRun *run);

int progress_count(void);

void progress_clear(void);

/* Replaces the records with those in text. Malformed lines are skipped.
   Returns false, leaving the records empty, if text is not a progress file
   this version can read. Reads versions 1 and 2. */
bool progress_parse(const char *text);

/* Writes the records as text into out. Returns false if it does not fit. */
bool progress_format(char *out, int size);

#endif
