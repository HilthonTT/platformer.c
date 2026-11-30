#include "level.h"
#include "test.h"

#include <string.h>

static Level level;

static void test_parses_header_and_map(void) {
  const char *err = NULL;
  EXPECT(level_parse(&level,
                     "title: Test Run\n"
                     "theme: snow\n"
                     "---\n"
                     "      o $\n"
                     "P  =  w  D\n"
                     "##########\n",
                     &err));
  EXPECT(strcmp(level.title, "Test Run") == 0);
  EXPECT_EQ(level.theme, THEME_SNOW);
  EXPECT_EQ(level.width, 10);
  EXPECT_EQ(level.height, 3);
  EXPECT_EQ(level.start_x, 0);
  EXPECT_EQ(level.start_y, 1);
  EXPECT_EQ(level.gem_count, 1);
  EXPECT_EQ(level.coin_count, 1);
  EXPECT_EQ(level_tile(&level, 3, 1), TILE_PLATFORM);
  EXPECT_EQ(level_tile(&level, 0, 2), TILE_GROUND);
  EXPECT_EQ(level.spawn_count, 4);
}

static void test_outside_the_map(void) {
  EXPECT(level_parse(&level, "---\nP D\n###\n", NULL));
  EXPECT_EQ(level_tile(&level, -1, 0), TILE_GROUND);
  EXPECT_EQ(level_tile(&level, 3, 1), TILE_GROUND);
  EXPECT_EQ(level_tile(&level, 0, -1), TILE_EMPTY);
  EXPECT_EQ(level_tile(&level, 0, 2), TILE_EMPTY);
}

static void test_ragged_rows_and_crlf(void) {
  EXPECT(level_parse(&level, "---\r\n\r\nP     D\r\n###\r\n#######\r\n\r\n",
                     NULL));
  EXPECT_EQ(level.width, 7);
  EXPECT_EQ(level.height, 4);
  EXPECT_EQ(level_tile(&level, 5, 2), TILE_EMPTY);
  EXPECT_EQ(level_tile(&level, 5, 3), TILE_GROUND);
}

static void test_objects_in_water_stay_wet(void) {
  EXPECT(level_parse(&level, "---\nP   D\n#~$~#\n#####\n", NULL));
  EXPECT_EQ(level_tile(&level, 2, 1), TILE_WATER);
}

static void test_rejects_bad_levels(void) {
  const char *err = NULL;
  EXPECT(!level_parse(&level, "P D\n###\n", &err));
  EXPECT(err != NULL);
  EXPECT(!level_parse(&level, "---\n  D\n###\n", &err));
  EXPECT(!level_parse(&level, "---\nP  \n###\n", &err));
  EXPECT(!level_parse(&level, "---\nPP D\n####\n", &err));
  EXPECT(!level_parse(&level, "---\nP Z D\n#####\n", &err));
  EXPECT(!level_parse(&level, "theme: lava\n---\nP D\n###\n", &err));
  EXPECT(!level_parse(&level, "colour: red\n---\nP D\n###\n", &err));
  EXPECT(!level_parse(&level, "---\nP $$$$$$$$$ D\n", &err));
}

static void test_theme_names_round_trip(void) {
  for (int i = 0; i < THEME_COUNT; i++) {
    Theme theme;
    EXPECT(theme_from_name(theme_name((Theme)i), &theme));
    EXPECT_EQ(theme, (Theme)i);
  }
}

int main(void) {
  RUN_TEST(test_parses_header_and_map);
  RUN_TEST(test_outside_the_map);
  RUN_TEST(test_ragged_rows_and_crlf);
  RUN_TEST(test_objects_in_water_stay_wet);
  RUN_TEST(test_rejects_bad_levels);
  RUN_TEST(test_theme_names_round_trip);

  return TEST_REPORT();
}
