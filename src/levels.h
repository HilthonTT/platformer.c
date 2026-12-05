#ifndef PLATFORMER_LEVELS_H
#define PLATFORMER_LEVELS_H

#include <stdbool.h>
#include <stdint.h>

/* The built-in levels, in play order. Their text comes from the .txt files in
   levels/, which the build embeds into the program. */

int levels_count(void);

/* The text of level index, or NULL if there is no such level. */
const char *levels_get(int index);

/* The file name of level index without .txt, such as "01-first-steps", or
   NULL if there is no such level. */
const char *levels_name(int index);

/* The key that saved progress and ghosts use for level index, or 0 if there
   is no such level. Unlike progress_key of the level's text, it stays the
   same when the level is edited, so records and unlocks survive updates. */
uint64_t levels_key(int index);

/* Bonus levels are built-in levels whose file name starts with "bonus-".
   They come after the others, out of the run of levels that unlock one
   another: each is unlocked by the secret exit of the level whose secret
   header names it. */
bool levels_is_bonus(int index);

/* The index of the built-in level with file name name, or -1. */
int levels_find(const char *name);

/* The level whose secret exit leads to bonus level index, or -1. */
int levels_secret_source(int index);

/* The level whose secret exit level index leads to, or -1. */
int levels_secret_target(int index);

/* Built-in levels that are not bonus levels, and the number shown for
   level index: 1 and up for those, 1 and up again for the bonus levels. */
int levels_main_count(void);
int levels_number(int index);

#endif
