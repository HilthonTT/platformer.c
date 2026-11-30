#ifndef PLATFORMER_TEXTFILE_H
#define PLATFORMER_TEXTFILE_H

#include <stdbool.h>
#include <stdio.h>

enum { TEXTFILE_MAX = 4 * 1024 * 1024 };

/* Reads a whole file as a NUL-terminated string the caller frees. Returns
   NULL if the file cannot be read or is larger than max bytes. */
char *textfile_read(const char *path, size_t max);

/* Writes text to path through a temporary file that replaces it, so a
   failed write leaves the old file in place. */
bool textfile_write(const char *path, const char *text);

#endif
