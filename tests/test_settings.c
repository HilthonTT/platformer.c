#include "settings.h"
#include "test.h"

static void test_round_trip(void) {
  Settings s = settings_default();
  s.volume = 3;
  s.skin = 4;
  s.fullscreen = true;
  s.show_timer = false;
  s.screen_shake = false;
  s.lives = true;
  s.ghost = false;
  s.music = false;
  s.keys[BIND_JUMP][0] = 74;
  s.keys[BIND_JUMP][1] = BIND_NONE;
  s.buttons[BIND_PAUSE] = 6;

  char text[1024];
  EXPECT(settings_format(&s, text, sizeof(text)));
  Settings back = settings_parse(text);
  EXPECT_EQ(back.volume, 3);
  EXPECT_EQ(back.skin, 4);
  EXPECT(back.fullscreen);
  EXPECT(!back.show_timer);
  EXPECT(!back.screen_shake);
  EXPECT(back.lives);
  EXPECT(!back.ghost);
  EXPECT(!back.music);
  EXPECT_EQ(back.keys[BIND_JUMP][0], 74);
  EXPECT_EQ(back.keys[BIND_JUMP][1], BIND_NONE);
  EXPECT_EQ(back.buttons[BIND_PAUSE], 6);
  EXPECT_EQ(back.keys[BIND_LEFT][0], s.keys[BIND_LEFT][0]);
}

static void test_bad_bindings_keep_defaults(void) {
  Settings def = settings_default();
  Settings s = settings_parse("key_jump = 32\n"
                              "key_left = 1 2 3\n"
                              "key_right = -5 68\n"
                              "button_jump = 99\n"
                              "key_up = 87 265   \n");
  EXPECT_EQ(s.keys[BIND_JUMP][0], def.keys[BIND_JUMP][0]);
  EXPECT_EQ(s.keys[BIND_LEFT][0], def.keys[BIND_LEFT][0]);
  EXPECT_EQ(s.keys[BIND_RIGHT][0], def.keys[BIND_RIGHT][0]);
  EXPECT_EQ(s.buttons[BIND_JUMP], def.buttons[BIND_JUMP]);
  EXPECT_EQ(s.keys[BIND_UP][0], 87);
  EXPECT_EQ(s.keys[BIND_UP][1], 265);
}

static void test_bad_values_keep_defaults(void) {
  Settings def = settings_default();
  Settings s = settings_parse("volume = 99\r\n"
                              "skin = -1\n"
                              "fullscreen = maybe\n"
                              "future_option = 1\n"
                              "garbage line\n");
  EXPECT_EQ(s.volume, def.volume);
  EXPECT_EQ(s.skin, def.skin);
  EXPECT_EQ(s.fullscreen, def.fullscreen);
}

static void test_empty_text_is_default(void) {
  Settings s = settings_parse("");
  Settings def = settings_default();
  EXPECT_EQ(s.volume, def.volume);
  EXPECT_EQ(s.show_timer, def.show_timer);
}

int main(void) {
  RUN_TEST(test_round_trip);
  RUN_TEST(test_bad_values_keep_defaults);
  RUN_TEST(test_empty_text_is_default);
  RUN_TEST(test_bad_bindings_keep_defaults);

  return TEST_REPORT();
}
