#ifndef PLATFORMER_LEVELS_H
#define PLATFORMER_LEVELS_H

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

#endif
