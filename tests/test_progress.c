#include "progress.h"
#include "test.h"

#include <string.h>

static void test_key_ignores_carriage_returns(void) {
  EXPECT(progress_key("a\nb") == progress_key("a\r\nb"));
  EXPECT(progress_key("a") != progress_key("b"));
}

static void test_records_keep_the_best(void) {
  progress_clear();
  EXPECT(progress_record(1, 5000, 300, 1u));
  EXPECT_EQ(progress_count(), 1);

  EXPECT(!progress_record(1, 6000, 200, 1u));
  EXPECT(progress_record(1, 4000, 100, 0u));
  EXPECT(progress_record(1, 9000, 900, 0u));
  EXPECT(progress_record(1, 9000, 100, 4u));

  const ProgressRecord *r = progress_find(1);
  EXPECT(r != NULL);
  EXPECT_EQ(r->best_time_ms, 4000);
  EXPECT_EQ(r->best_score, 900);
  EXPECT_EQ(r->gems, 5u);
  EXPECT(progress_find(2) == NULL);
}

static void test_round_trip(void) {
  progress_clear();
  progress_record(0xdeadbeefcafef00dULL, 12345, 678, 7u);
  progress_record(42, 1, 2, 0u);

  char text[512];
  EXPECT(progress_format(text, sizeof(text)));

  progress_clear();
  EXPECT(progress_parse(text));
  EXPECT_EQ(progress_count(), 2);
  const ProgressRecord *r = progress_find(0xdeadbeefcafef00dULL);
  EXPECT(r != NULL && r->best_time_ms == 12345 && r->best_score == 678 &&
         r->gems == 7u);
}

static void test_rejects_other_files(void) {
  progress_record(1, 1, 1, 0u);
  EXPECT(!progress_parse("something else\n1 2 3 4\n"));
  EXPECT_EQ(progress_count(), 0);
  EXPECT(progress_parse("platformer progress 1\ngarbage\n0a 10 20 1\n"));
  EXPECT_EQ(progress_count(), 1);
}

static void test_format_reports_overflow(void) {
  progress_clear();
  progress_record(1, 1, 1, 0u);
  char small[8];
  EXPECT(!progress_format(small, sizeof(small)));
}

int main(void) {
  RUN_TEST(test_key_ignores_carriage_returns);
  RUN_TEST(test_records_keep_the_best);
  RUN_TEST(test_round_trip);
  RUN_TEST(test_rejects_other_files);
  RUN_TEST(test_format_reports_overflow);

  return TEST_REPORT();
}
