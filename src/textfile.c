#include "textfile.h"

#include <stdlib.h>
#include <string.h>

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
#if defined(_WIN32)
    remove(path);
#endif
    ok = rename(tmp, path) == 0;
  }

  if (!ok) {
    remove(tmp);
  }

  free(tmp);
  return ok;
}
