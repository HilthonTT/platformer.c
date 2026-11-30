#ifndef PLATFORMER_LEVELS_H
#define PLATFORMER_LEVELS_H

/* The built-in levels, in play order. Their text comes from the .txt files in
   levels/, which the build embeds into the program. */

int levels_count(void);

/* The text of level index, or NULL if there is no such level. */
const char *levels_get(int index);

#endif
