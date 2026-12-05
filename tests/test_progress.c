#include "progress.h"
#include "test.h"

#include <string.h>

static int record(uint64_t key, int time_ms, int score, unsigned gems,
                  int deaths, int coins) {
  ProgressRun run = {time_ms, score, gems, deaths, coins, false};
  return progress_record(key, &run);
}

static void test_key_ignores_carriage_returns(void) {
  EXPECT(progress_key("a\nb") == progress_key("a\r\nb"));
  EXPECT(progress_key("a") != progress_key("b"));
}

static void test_records_keep_the_best(void) {
  progress_clear();
  EXPECT((record(1, 5000, 300, 1u, 2, 10) & PROGRESS_FIRST) != 0);
  EXPECT_EQ(progress_count(), 1);

  EXPECT_EQ(record(1, 6000, 200, 1u, 3, 5), 0);
  EXPECT_EQ(record(1, 4000, 100, 0u, 2, 10), PROGRESS_BEST_TIME);
  EXPECT_EQ(record(1, 9000, 900, 0u, 5, 0), PROGRESS_BEST_SCORE);
  EXPECT_EQ(record(1, 9000, 100, 4u, 5, 0), PROGRESS_NEW_GEM);
  EXPECT_EQ(record(1, 9000, 100, 0u, 0, 12),
            PROGRESS_FEWEST_DEATHS | PROGRESS_MOST_COINS);

  const ProgressRecord *r = progress_find(1);
  EXPECT(r != NULL);
  EXPECT_EQ(r->best_time_ms, 4000);
  EXPECT_EQ(r->best_score, 900);
  EXPECT_EQ(r->gems, 5u);
  EXPECT_EQ(r->finishes, 6);
  EXPECT_EQ(r->fewest_deaths, 0);
  EXPECT_EQ(r->most_coins, 12);
  EXPECT(progress_find(2) == NULL);
}

static void test_round_trip(void) {
  progress_clear();
  record(0xdeadbeefcafef00dULL, 12345, 678, 7u, 3, 40);
  record(0xdeadbeefcafef00dULL, 22345, 78, 0u, 1, 4);
  record(42, 1, 2, 0u, 0, 0);

  char text[512];
  EXPECT(progress_format(text, sizeof(text)));

  progress_clear();
  EXPECT(progress_parse(text));
  EXPECT_EQ(progress_count(), 2);
  const ProgressRecord *r = progress_find(0xdeadbeefcafef00dULL);
  EXPECT(r != NULL && r->best_time_ms == 12345 && r->best_score == 678 &&
         r->gems == 7u && r->finishes == 2 && r->fewest_deaths == 1 &&
         r->most_coins == 40);
}

static void test_secret_exit_is_remembered(void) {
  progress_clear();
  EXPECT_EQ(record(5, 1000, 10, 0u, 0, 0) & PROGRESS_SECRET, 0);
  ProgressRun secret = {2000, 10, 0u, 0, 0, true};
  EXPECT_EQ(progress_record(5, &secret), PROGRESS_SECRET);
  EXPECT(progress_find(5)->secret);
  /* A later run by the main door does not forget it. */
  EXPECT_EQ(record(5, 3000, 10, 0u, 0, 0) & PROGRESS_SECRET, 0);
  EXPECT(progress_find(5)->secret);

  char text[256];
  EXPECT(progress_format(text, sizeof(text)));
  EXPECT(strncmp(text, "platformer progress 3\n", 22) == 0);
  progress_clear();
  EXPECT(progress_parse(text));
  EXPECT(progress_find(5) != NULL && progress_find(5)->secret);

  /* Version 2 files have no secret column; version 3 needs it. */
  EXPECT(progress_parse("platformer progress 2\n0a 10 20 1 1 0 0\n"));
  EXPECT(progress_find(10) != NULL && !progress_find(10)->secret);
  EXPECT(progress_parse("platformer progress 3\n0a 10 20 1 1 0 0\n"));
  EXPECT(progress_find(10) == NULL);
  EXPECT(progress_parse("platformer progress 3\n0a 10 20 1 1 0 0 1\n"));
  EXPECT(progress_find(10) != NULL && progress_find(10)->secret);
}

static void test_reads_version_1(void) {
  EXPECT(progress_parse("platformer progress 1\n0a 10 20 1\n"));
  const ProgressRecord *r = progress_find(10);
  EXPECT(r != NULL && r->best_time_ms == 10 && r->best_score == 20 &&
         r->gems == 1u && r->finishes == 1 && r->fewest_deaths == -1 &&
         r->most_coins == -1);

  /* Unknown stats are replaced by the first run that knows them. */
  EXPECT_EQ(record(10, 50, 0, 0u, 4, 0),
            PROGRESS_FEWEST_DEATHS | PROGRESS_MOST_COINS);
}

static void test_rejects_other_files(void) {
  record(1, 1, 1, 0u, 0, 0);
  EXPECT(!progress_parse("something else\n1 2 3 4\n"));
  EXPECT_EQ(progress_count(), 0);
  EXPECT(!progress_parse("platformer progress 4\n0a 10 20 1 1 0 0 0\n"));
  EXPECT(progress_parse("platformer progress 2\ngarbage\n0a 10 20 1 1 0 0\n"
                        "0b 10 20 1\n"));
  EXPECT_EQ(progress_count(), 1);
}

static void test_format_reports_overflow(void) {
  progress_clear();
  record(1, 1, 1, 0u, 0, 0);
  char small[8];
  EXPECT(!progress_format(small, sizeof(small)));
}

int main(void) {
  RUN_TEST(test_key_ignores_carriage_returns);
  RUN_TEST(test_records_keep_the_best);
  RUN_TEST(test_round_trip);
  RUN_TEST(test_reads_version_1);
  RUN_TEST(test_rejects_other_files);
  RUN_TEST(test_format_reports_overflow);
  RUN_TEST(test_secret_exit_is_remembered);

  return TEST_REPORT();
}
