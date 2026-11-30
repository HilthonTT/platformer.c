#include "test.h"
#include "textfile.h"

#include <string.h>

static void test_write_then_read(void) {
  const char *path = "build/test_textfile.tmp.txt";
  EXPECT(textfile_write(path, "hello\nworld\n"));

  char *text = textfile_read(path, TEXTFILE_MAX);
  EXPECT(text != NULL && strcmp(text, "hello\nworld\n") == 0);
  free(text);

  EXPECT(textfile_read(path, 4) == NULL);
  remove(path);
}

static void test_missing_file(void) {
  EXPECT(textfile_read("build/does/not/exist.txt", TEXTFILE_MAX) == NULL);
}

int main(void) {
  RUN_TEST(test_write_then_read);
  RUN_TEST(test_missing_file);

  return TEST_REPORT();
}
