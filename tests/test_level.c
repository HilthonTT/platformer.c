#include "level.h"
#include "levels.h"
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

static void test_switches_secrets_and_the_boss(void) {
  const char *err = NULL;
  EXPECT(level_parse(&level,
                     "title: Secrets\n"
                     "secret: bonus-hidden\n"
                     "---\n"
                     "P [] %E K D\n"
                     "###########\n",
                     &err));
  EXPECT(strcmp(level.secret, "bonus-hidden") == 0);
  EXPECT_EQ(level_tile(&level, 2, 0), TILE_RED_SOLID);
  EXPECT_EQ(level_tile(&level, 3, 0), TILE_BLUE_OPEN);
  EXPECT_EQ(level_tile(&level, 5, 0), TILE_FAKE);
  EXPECT(tile_is_solid(TILE_RED_SOLID) && tile_is_solid(TILE_BLUE_SOLID));
  EXPECT(!tile_is_solid(TILE_RED_OPEN) && !tile_is_solid(TILE_BLUE_OPEN));
  EXPECT(!tile_is_solid(TILE_FAKE) && !tile_is_solid(TILE_FAKE_SEEN));
  EXPECT_EQ(level_cell_char(&level, 6, 0), 'E');
  EXPECT_EQ(level_cell_char(&level, 8, 0), 'K');
  EXPECT(level_char_is_object('E') && level_char_is_object('K'));

  /* It writes back the same. */
  static char text[4096];
  static Level again;
  EXPECT(level_format(&level, text, sizeof(text)));
  EXPECT(strstr(text, "secret: bonus-hidden\n") != NULL);
  EXPECT(strstr(text, "P [] %E K D") != NULL);
  EXPECT(level_parse(&again, text, NULL));
  EXPECT(strcmp(again.secret, level.secret) == 0);

  /* A secret exit is not the way out every level needs. */
  EXPECT(!level_parse(&level, "---\nP E\n###\n", &err));
  EXPECT(!level_parse(&level, "secret: Not A Name\n---\nP D\n###\n", &err));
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

static void test_objects_in_fake_walls_stay_hidden(void) {
  EXPECT(level_parse(&level, "---\nP  %o$k   D\n###########\n", NULL));
  EXPECT_EQ(level_tile(&level, 4, 0), TILE_FAKE);
  EXPECT_EQ(level_tile(&level, 5, 0), TILE_FAKE);
  EXPECT_EQ(level_tile(&level, 6, 0), TILE_FAKE);
  EXPECT_EQ(level_tile(&level, 7, 0), TILE_EMPTY);
  EXPECT_EQ(level_cell_char(&level, 5, 0), '$');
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
  EXPECT(!level_parse(&level, "par: 0\n---\nP D\n###\n", &err));
  EXPECT(!level_parse(&level, "par: soon\n---\nP D\n###\n", &err));
  EXPECT(!level_parse(&level, "par: 30s\n---\nP D\n###\n", &err));
  EXPECT(!level_parse(&level, "par: 3600\n---\nP D\n###\n", &err));
}

static void test_par_and_medals(void) {
  EXPECT(level_parse(&level, "par: 40\n---\nP D\n###\n", NULL));
  EXPECT_EQ(level.par, 40);
  EXPECT(level_parse(&level, "---\nP D\n###\n", NULL));
  EXPECT_EQ(level.par, 0);

  EXPECT_EQ(medal_for_time(40, 39000), MEDAL_GOLD);
  EXPECT_EQ(medal_for_time(40, 40000), MEDAL_GOLD);
  EXPECT_EQ(medal_for_time(40, 40001), MEDAL_SILVER);
  EXPECT_EQ(medal_for_time(40, 60000), MEDAL_SILVER);
  EXPECT_EQ(medal_for_time(40, 60001), MEDAL_BRONZE);
  EXPECT_EQ(medal_for_time(40, 80000), MEDAL_BRONZE);
  EXPECT_EQ(medal_for_time(40, 80001), MEDAL_NONE);
  /* No par, no medals. */
  EXPECT_EQ(medal_for_time(0, 1), MEDAL_NONE);
  EXPECT_EQ(medal_time_ms(0, MEDAL_GOLD), 0);
  EXPECT_EQ(medal_time_ms(40, MEDAL_NONE), 0);
  EXPECT_EQ(medal_time_ms(40, MEDAL_SILVER), 60000);
}

static void test_theme_names_round_trip(void) {
  for (int i = 0; i < THEME_COUNT; i++) {
    Theme theme;
    EXPECT(theme_from_name(theme_name((Theme)i), &theme));
    EXPECT_EQ(theme, (Theme)i);
  }
}

static bool same_level(const Level *a, const Level *b) {
  if (strcmp(a->title, b->title) != 0 || a->theme != b->theme ||
      a->par != b->par || a->width != b->width || a->height != b->height ||
      a->start_x != b->start_x || a->start_y != b->start_y ||
      a->spawn_count != b->spawn_count || a->gem_count != b->gem_count ||
      a->coin_count != b->coin_count) {
    return false;
  }
  for (int y = 0; y < a->height; y++) {
    if (memcmp(a->tiles[y], b->tiles[y], (size_t)a->width) != 0) {
      return false;
    }
  }
  for (int i = 0; i < a->spawn_count; i++) {
    if (a->spawns[i].type != b->spawns[i].type ||
        a->spawns[i].x != b->spawns[i].x || a->spawns[i].y != b->spawns[i].y) {
      return false;
    }
  }
  return true;
}

static void test_format_round_trips(void) {
  static Level original;
  static Level copy;
  static char text[LEVEL_MAX_WIDTH * LEVEL_MAX_HEIGHT * 2 + 256];

  EXPECT(level_parse(&original,
                     "title: Edges\npar: 12\n---\n"
                     "\n"
                     "P  o T \n"
                     "\n"
                     "## ~~ D\n"
                     "#######\n",
                     NULL));
  EXPECT(level_format(&original, text, sizeof(text)));
  EXPECT(level_parse(&copy, text, NULL));
  EXPECT(same_level(&original, &copy));

  for (int i = 0; i < levels_count(); i++) {
    EXPECT(level_parse(&original, levels_get(i), NULL));
    EXPECT(level_format(&original, text, sizeof(text)));
    EXPECT(level_parse(&copy, text, NULL));
    EXPECT(same_level(&original, &copy));
  }

  char small[8];
  EXPECT(!level_format(&original, small, sizeof(small)));
}

static void test_draft_accepts_unfinished_maps(void) {
  const char *map = "title: WIP\n---\n"
                    "  o\n"
                    "####\n"
                    "\n"
                    "\n";
  EXPECT(!level_parse(&level, map, NULL));
  EXPECT(level_parse_draft(&level, map, NULL));
  EXPECT_EQ(level.start_x, -1);
  EXPECT_EQ(level.start_y, -1);
  EXPECT_EQ(level.width, 4);
  /* Trailing blank rows stay, so an editor keeps the map's size. */
  EXPECT_EQ(level.height, 4);
  EXPECT_EQ(level.coin_count, 1);
  EXPECT_EQ(level_cell_char(&level, 2, 0), 'o');
  EXPECT_EQ(level_cell_char(&level, 0, 1), '#');
  EXPECT_EQ(level_cell_char(&level, 9, 9), ' ');

  /* Real errors still fail. */
  EXPECT(!level_parse_draft(&level, "---\nPZ\n", NULL));
  EXPECT(level_parse_draft(&level, "---\n", NULL));
}

static void test_full_height_map_with_trailing_blank_lines(void) {
  static char text[LEVEL_MAX_HEIGHT * 8 + 64];
  int n = snprintf(text, sizeof(text), "---\nP D\n");
  for (int y = 1; y < LEVEL_MAX_HEIGHT; y++) {
    n += snprintf(text + n, sizeof(text) - (size_t)n, "###\n");
  }
  snprintf(text + n, sizeof(text) - (size_t)n, "\n  \n");

  EXPECT(level_parse(&level, text, NULL));
  EXPECT_EQ(level.height, LEVEL_MAX_HEIGHT);

  /* A real row past the limit is still too tall. */
  snprintf(text + n, sizeof(text) - (size_t)n, "\n###\n");
  EXPECT(!level_parse(&level, text, NULL));
}

static void test_object_chars_match_the_parser(void) {
  /* Every object the map can hold, including the newest, and nothing
     else. */
  const char *objects = "o$+kfScDwxbgMV*ChWluTRGJFvEKdpasQ";
  for (const char *c = objects; *c != '\0'; c++) {
    EXPECT(level_char_is_object(*c));
  }
  const char *others = "P#B=H^~?L!m& .";
  for (const char *c = others; *c != '\0'; c++) {
    EXPECT(!level_char_is_object(*c));
  }
  EXPECT(!level_char_is_object('\0'));
}

/* Windows editors may put a byte order mark at the start of a file. */
static void test_skips_a_byte_order_mark(void) {
  const char *err = "";
  EXPECT(level_parse(&level,
                     "\xEF\xBB\xBF"
                     "title: Marked\n"
                     "---\n"
                     "P D\n"
                     "###\n",
                     &err));
  EXPECT(strcmp(level.title, "Marked") == 0);
}

int main(void) {
  RUN_TEST(test_objects_in_fake_walls_stay_hidden);
  RUN_TEST(test_switches_secrets_and_the_boss);
  RUN_TEST(test_parses_header_and_map);
  RUN_TEST(test_outside_the_map);
  RUN_TEST(test_ragged_rows_and_crlf);
  RUN_TEST(test_skips_a_byte_order_mark);
  RUN_TEST(test_objects_in_water_stay_wet);
  RUN_TEST(test_rejects_bad_levels);
  RUN_TEST(test_theme_names_round_trip);
  RUN_TEST(test_format_round_trips);
  RUN_TEST(test_par_and_medals);
  RUN_TEST(test_draft_accepts_unfinished_maps);
  RUN_TEST(test_full_height_map_with_trailing_blank_lines);
  RUN_TEST(test_object_chars_match_the_parser);

  return TEST_REPORT();
}
