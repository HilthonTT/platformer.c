#include "textfile.h"

#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

char *textfile_read(const char *path, size_t max) {
  FILE *file = fopen(path, "rb");
  if (file == NULL) {
    return NULL;
  }

  size_t capacity = 4096;
  size_t len = 0;
  char *text = malloc(capacity);

  while (text != NULL) {
    if (len + 1 >= capacity) {
      if (capacity > max) {
        free(text);
        text = NULL;
        break;
      }

      char *grown = realloc(text, capacity * 2);
      if (grown == NULL) {
        free(text);
        text = NULL;
        break;
      }
      text = grown;
      capacity *= 2;
    }

    size_t got = fread(text + len, 1, capacity - len - 1, file);
    len += got;
    if (got == 0) {
      if (ferror(file) || len > max) {
        free(text);
        text = NULL;
      } else {
        text[len] = '\0';
      }
      break;
    }
  }

  fclose(file);
  return text;
}

bool textfile_write(const char *path, const char *text) {
  size_t path_len = strlen(path);
  char *tmp = malloc(path_len + 5);
  if (tmp == NULL) {
    return false;
  }
  memcpy(tmp, path, path_len);
  memcpy(tmp + path_len, ".tmp", 5);

  FILE *file = fopen(tmp, "wb");
  if (file == NULL) {
    free(tmp);
    return false;
  }

  size_t len = strlen(text);
  bool ok = fwrite(text, 1, len, file) == len;
  ok = fclose(file) == 0 && ok;

  if (ok) {
    /* Replaces the old file in one step, so a crash leaves either it or the
       new one. Windows' rename will not replace a file. */
#if defined(_WIN32)
    ok = MoveFileExA(tmp, path,
                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
    ok = rename(tmp, path) == 0;
#endif
  }

  if (!ok) {
    remove(tmp);
  }

  free(tmp);
  return ok;
}
