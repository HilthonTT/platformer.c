#include "menus.h"

#include "editor_screen.h"
#include "input.h"
#include "levels.h"
#include "play.h"
#include "progress.h"
#include "render.h"
#include "textfile.h"
#include "ui.h"
#include "web.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const float DEMO_SPEED = 22.0f;

/* Layout of the UI layer, in UI units (UI_HEIGHT tall). */
static const float BUTTON_WIDTH = 320.0f;
static const float BUTTON_HEIGHT = 58.0f;
static const float BUTTON_SPACING = 72.0f;
static const float FOOTER_Y = (float)UI_HEIGHT - 58.0f;
static const float HINT_SCALE = 2.0f;

static const float FOOTER_HEIGHT = 84.0f;
/* Screens with a footer lay out between a title at the top and this line. */
static const float CONTENT_TOP = 100.0f;
static const float CONTENT_BOTTOM = (float)UI_HEIGHT - 84.0f - 16.0f;

static float center_x(const App *app) {
  return floorf(ui_width(app) / 2);
}

static bool mouse_moved(void) {
  Vector2 d = GetMouseDelta();
  return d.x != 0 || d.y != 0;
}

static void move_cursor(App *app, int *cursor, int count) {
  if (input_pressed(ACTION_UP)) {
    *cursor = (*cursor + count - 1) % count;
    assets_play(&app->assets, SFX_MOVE);
  }
  if (input_pressed(ACTION_DOWN)) {
    *cursor = (*cursor + 1) % count;
    assets_play(&app->assets, SFX_MOVE);
  }
}

/* Lays hints out in a row centred at the bottom of the screen. */
static void draw_footer(const App *app, const Prompt *prompts,
                        const char *const *labels, int count) {
  const float gap = 36;
  float total = 0;
  for (int i = 0; i < count; i++) {
    total += ui_hint_width(prompts[i], labels[i], HINT_SCALE, 20) +
             (i > 0 ? gap : 0);
  }

  DrawRectangle(-2000, (int)((float)UI_HEIGHT - FOOTER_HEIGHT), 6000,
                (int)FOOTER_HEIGHT + 2000, (Color){20, 14, 30, 210});
  float x = center_x(app) - total / 2;
  for (int i = 0; i < count; i++) {
    x += ui_hint(&app->assets, prompts[i], labels[i], x, FOOTER_Y, HINT_SCALE,
                 20, UI_TEXT, false) +
         gap;
  }
}

/* ---- Title screen ---- */

static const char *const MENU_ITEMS[] = {"Play", "Levels", "My levels",
                                         "Settings", "Quit"};
/* A page cannot close its own tab, so the browser build has no Quit. */
enum { MENU_COUNT = WEB_BUILD ? 4 : 5 };

static Rectangle menu_button(const App *app, int i) {
  return (Rectangle){center_x(app) - BUTTON_WIDTH / 2,
                     276 + (float)i * (BUTTON_SPACING - 4), BUTTON_WIDTH,
                     BUTTON_HEIGHT};
}

void menus_init(App *app) {
  static Level demo_level;
  if (level_parse(&demo_level, levels_get(0), NULL)) {
    game_init(&app->demo, &demo_level);
  }
  app->demo_x = 0;
}

/* The first level not finished yet, or the last one, not counting bonus
   levels. */
static int next_level(void) {
  int last = 0;
  for (int i = 0; i < levels_count(); i++) {
    if (levels_is_bonus(i)) {
      continue;
    }
    if (progress_find(levels_key(i)) == NULL) {
      return i;
    }
    last = i;
  }
  return last;
}

static void menu_choose(App *app, int item) {
  assets_play(&app->assets, SFX_SELECT);
  switch (item) {
  case 0:
    play_start(app, next_level());
    break;
  case 1:
    app->levels_cursor = next_level();
    app->screen = SCREEN_LEVELS;
    break;
  case 2:
    app_scan_custom(app);
    app->custom_cursor = 0;
    app->custom_first = 0;
    app->screen = SCREEN_CUSTOM;
    break;
  case 3:
    app->settings_cursor = 0;
    app->reset_armed = false;
    app->screen = SCREEN_SETTINGS;
    break;
  default:
    app->quit = true;
    break;
  }
}

static void update_title(App *app) {
  move_cursor(app, &app->menu_cursor, MENU_COUNT);

  for (int i = 0; i < MENU_COUNT; i++) {
    Rectangle r = menu_button(app, i);
    if (CheckCollisionPointRec(ui_mouse(app), r)) {
      if (mouse_moved()) {
        app->menu_cursor = i;
      }
      if (ui_clicked(app, r)) {
        menu_choose(app, i);
        return;
      }
    }
  }

  if (input_pressed(ACTION_CONFIRM)) {
    menu_choose(app, app->menu_cursor);
  }
}

static void draw_title(App *app) {
  const Assets *a = &app->assets;
  float cx = center_x(app);
  float bob = floorf(sinf(app->time * 3.0f) * 6.0f);
  const char *title = "PLATFORMER";
  float half = (float)ui_text_width(title, 80) / 2;

  ui_text_centered(title, cx, 110, 80, UI_TEXT);
  char subtitle[64];
  snprintf(subtitle, sizeof(subtitle), "A little adventure in %d levels",
           levels_main_count());
  ui_text_centered(subtitle, cx, 208, 20, UI_TEXT);

  int sprite = render_skin_sprite(app->settings.skin);
  int walk = (int)(app->time * 4.0f) % 2;
  ui_sprite(a, SHEET_CHARACTERS, sprite + walk, cx - half - 120, 100 + bob, 4,
            WHITE);
  ui_sprite(a, SHEET_TILES, SPRITE_GEM, cx + half + 36, 110 - bob, 4, WHITE);

  Rectangle first = menu_button(app, 0);
  ui_panel(
      a,
      (Rectangle){first.x - 48, first.y - 30, BUTTON_WIDTH + 96,
                  (BUTTON_SPACING - 4) * (MENU_COUNT - 1) + BUTTON_HEIGHT + 60},
      UI_PANEL);
  for (int i = 0; i < MENU_COUNT; i++) {
    ui_button(app, MENU_ITEMS[i], menu_button(app, i), i == app->menu_cursor);
  }

  ui_text("Art by Kenney (kenney.nl)", 24, UI_HEIGHT - 40, 20, UI_TEXT);
}

/* ---- Level select ---- */

/* The level grid, sized so every card, the details panel and the footer
   fit on screen: more columns or shorter cards as the levels add up. */
typedef struct {
  int columns;
  float card_width;
  float card_height;
  float left;
} Grid;

static const float CARD_GAP = 16.0f;
static const float INFO_HEIGHT = 56.0f;
static const float INFO_GAP = 20.0f;
static const float PANEL_PAD = 30.0f;

static Grid level_grid(const App *app) {
  int count = levels_count();
  float avail_h =
      CONTENT_BOTTOM - CONTENT_TOP - INFO_GAP - INFO_HEIGHT - PANEL_PAD;
  float avail_w = ui_width(app) - 2 * (PANEL_PAD + 24);
  Grid g = {0};

  for (int columns = 4; columns <= 8; columns++) {
    int rows = (count + columns - 1) / columns;
    g.columns = columns;
    g.card_height = fminf(
        150.0f, floorf((avail_h - (float)(rows - 1) * CARD_GAP) / (float)rows));
    g.card_width =
        fminf(200.0f, floorf((avail_w - (float)(columns - 1) * CARD_GAP) /
                             (float)columns));
    if (g.card_height >= 120.0f || g.card_width < 150.0f) {
      break;
    }
  }

  float grid =
      (float)g.columns * g.card_width + (float)(g.columns - 1) * CARD_GAP;
  g.left = floorf(center_x(app) - grid / 2);
  return g;
}

static float grid_width(const Grid *g) {
  return (float)g->columns * g->card_width + (float)(g->columns - 1) * CARD_GAP;
}

static Rectangle card_rect(const App *app, int index) {
  Grid g = level_grid(app);
  int col = index % g.columns;
  int row = index / g.columns;
  return (Rectangle){g.left + (float)col * (g.card_width + CARD_GAP),
                     CONTENT_TOP + (float)row * (g.card_height + CARD_GAP),
                     g.card_width, g.card_height};
}

static void choose_level(App *app, int index) {
  if (!app_level_unlocked(app, index)) {
    /* The panel under the cards already says why. */
    assets_play(&app->assets, SFX_ERROR);
    return;
  }

  assets_play(&app->assets, SFX_SELECT);
  play_start(app, index);
}

static void update_levels(App *app) {
  int count = levels_count();
  int columns = level_grid(app).columns;
  int *cursor = &app->levels_cursor;
  int before = *cursor;

  if (input_pressed(ACTION_LEFT) && *cursor > 0) {
    (*cursor)--;
  }
  if (input_pressed(ACTION_RIGHT) && *cursor < count - 1) {
    (*cursor)++;
  }
  if (input_pressed(ACTION_UP) && *cursor >= columns) {
    *cursor -= columns;
  }
  if (input_pressed(ACTION_DOWN)) {
    if (*cursor + columns < count) {
      *cursor += columns;
    } else if (*cursor / columns < (count - 1) / columns) {
      /* The last row is short: go to its end. */
      *cursor = count - 1;
    }
  }
  if (*cursor != before) {
    assets_play(&app->assets, SFX_MOVE);
  }

  for (int i = 0; i < count; i++) {
    Rectangle r = card_rect(app, i);
    if (CheckCollisionPointRec(ui_mouse(app), r)) {
      if (mouse_moved()) {
        *cursor = i;
      }
      if (ui_clicked(app, r)) {
        choose_level(app, i);
        return;
      }
    }
  }

  if (input_pressed(ACTION_CONFIRM)) {
    choose_level(app, *cursor);
  } else if (input_pressed(ACTION_EDIT)) {
    /* A copy of a built-in level, saved under My levels. */
    if (app_level_unlocked(app, *cursor)) {
      assets_play(&app->assets, SFX_SELECT);
      editor_open_text(app, levels_get(*cursor), NULL);
    } else {
      assets_play(&app->assets, SFX_ERROR);
    }
  } else if (input_pressed(ACTION_BACK)) {
    assets_play(&app->assets, SFX_BACK);
    app->screen = SCREEN_MENU;
  }
}

static void draw_card(App *app, int i) {
  static Level level;
  const Assets *a = &app->assets;
  Rectangle r = card_rect(app, i);
  bool selected = i == app->levels_cursor;
  float cx = r.x + r.width / 2;

  if (selected) {
    r.y -= 6;
    DrawRectangleRec((Rectangle){r.x - 6, r.y - 6, r.width + 12, r.height + 12},
                     UI_ACCENT);
  }

  bool bonus = levels_is_bonus(i);
  if (!app_level_unlocked(app, i)) {
    ui_panel(a, r, UI_PANEL);
    float mid = r.y + r.height / 2;
    ui_sprite(a, SHEET_TILES, SPRITE_LOCK, cx - 27, mid - 46, 3, WHITE);
    ui_text_centered(bonus ? "Secret" : "Locked", cx, mid + 16, 20, UI_TEXT);
    return;
  }

  ui_panel(a, r, UI_PANEL_INSET);
  const ProgressRecord *record = progress_find(levels_key(i));

  char number[16];
  snprintf(number, sizeof(number), bonus ? "B%d" : "%d", levels_number(i));
  ui_text_centered(number, cx, r.y + 12, 40, UI_INK);
  if (level_parse(&level, levels_get(i), NULL)) {
    ui_text_centered(level.title, cx, r.y + 58, 20, UI_INK);
  }

  int gems = level.gem_count;
  for (int g = 0; g < gems; g++) {
    bool have = record != NULL && (record->gems & (1u << g)) != 0;
    float gx = cx - (float)gems * 20 + (float)g * 40 + 2;
    ui_sprite(a, SHEET_TILES, SPRITE_GEM, gx, r.y + r.height - 46, 2,
              have ? WHITE : (Color){92, 62, 40, 90});
  }

  if (record != NULL) {
    ui_sprite(a, SHEET_TILES, SPRITE_FLAG, r.x + r.width - 46, r.y + 8, 2,
              WHITE);
  }
  /* A key under the flag once the secret exit that leads on is found. */
  if (record != NULL && record->secret && levels_secret_target(i) >= 0) {
    ui_sprite(a, SHEET_TILES, SPRITE_KEY, r.x + r.width - 48, r.y + 30, 1.5f,
              WHITE);
  }
  /* The medal for the best time, or an empty one still to win. */
  if (level.par > 0) {
    ui_medal(record != NULL ? medal_for_time(level.par, record->best_time_ms)
                            : MEDAL_NONE,
             r.x + 10, r.y + 8, 2);
  }
}

/* One line about a finished level's records; par is its gold time in
   seconds, or 0. */
static void record_summary(const ProgressRecord *record, int par, char *out,
                           int size) {
  char time[16];
  ui_format_time(time, sizeof(time), (float)record->best_time_ms / 1000.0f);
  int len = snprintf(out, (size_t)size, "Best %s", time);
  if (par > 0 && len >= 0 && len < size) {
    Medal medal = medal_for_time(par, record->best_time_ms);
    if (medal == MEDAL_GOLD) {
      len += snprintf(out + len, (size_t)(size - len), " (gold)");
    } else {
      char gold[16];
      ui_format_time(gold, sizeof(gold), (float)par);
      len += snprintf(out + len, (size_t)(size - len), " (gold %s)", gold);
    }
  }
  if (len >= 0 && len < size) {
    len +=
        snprintf(out + len, (size_t)(size - len), "   Score %d   Finished %dx",
                 record->best_score, record->finishes);
  }
  if (record->fewest_deaths >= 0 && len >= 0 && len < size) {
    snprintf(out + len, (size_t)(size - len), "   Fewest deaths %d",
             record->fewest_deaths);
  }
}

static void draw_levels(App *app) {
  const Assets *a = &app->assets;
  Grid g = level_grid(app);
  float cx = center_x(app);
  float grid = grid_width(&g);
  Rectangle last = card_rect(app, levels_count() - 1);
  Rectangle info = {g.left, last.y + g.card_height + INFO_GAP, grid,
                    INFO_HEIGHT};
  Rectangle panel = {
      g.left - PANEL_PAD, CONTENT_TOP - PANEL_PAD, grid + 2 * PANEL_PAD,
      info.y + info.height + PANEL_PAD - (CONTENT_TOP - PANEL_PAD)};

  ui_text_centered("SELECT LEVEL", cx, 22, 40, UI_TEXT);
  ui_panel(a, panel, UI_PANEL);
  for (int i = 0; i < levels_count(); i++) {
    draw_card(app, i);
  }

  /* Details of the selected level. */
  ui_panel(a, info, UI_PANEL_INSET);
  int sel = app->levels_cursor;
  const ProgressRecord *record = progress_find(levels_key(sel));
  char text[128];
  static Level level;
  int par = level_parse(&level, levels_get(sel), NULL) ? level.par : 0;
  if (!app_level_unlocked(app, sel) && levels_is_bonus(sel)) {
    int source = levels_secret_source(sel);
    if (source >= 0) {
      snprintf(text, sizeof(text),
               "Find the secret exit in level %d to unlock this one",
               levels_number(source));
    } else {
      snprintf(text, sizeof(text), "A secret level");
    }
  } else if (!app_level_unlocked(app, sel)) {
    snprintf(text, sizeof(text), "Finish level %d to unlock this one",
             levels_number(sel) - 1);
  } else if (record != NULL) {
    record_summary(record, par, text, sizeof(text));
  } else if (par > 0) {
    char gold[16];
    ui_format_time(gold, sizeof(gold), (float)par);
    snprintf(text, sizeof(text), "Not finished yet   Gold medal under %s",
             gold);
  } else {
    snprintf(text, sizeof(text), "Not finished yet");
  }
  ui_text_centered(text, cx, info.y + (info.height - 4 - 20) / 2, 20, UI_INK);

  static const Prompt PROMPTS[] = {PROMPT_MOVE, PROMPT_CONFIRM, PROMPT_EDIT,
                                   PROMPT_BACK};
  static const char *const LABELS[] = {"Choose", "Play", "Edit a copy", "Back"};
  draw_footer(app, PROMPTS, LABELS, 4);
}

/* ---- Rows: settings and controls ---- */

static const float ROW_WIDTH = 560.0f;

/* Row i of count, spread over the content area with the last one (Back)
   set a little apart. */
static Rectangle list_row(const App *app, int i, int count, float width) {
  float spacing =
      fminf(70.0f, floorf((CONTENT_BOTTOM - CONTENT_TOP - 12) / (float)count));
  float height = fminf(BUTTON_HEIGHT, spacing - 8);
  float y = CONTENT_TOP + (float)i * spacing + (i == count - 1 ? 12 : 0);
  float w = i == count - 1 ? BUTTON_WIDTH : width;
  return (Rectangle){center_x(app) - w / 2, y, w, height};
}

static void draw_list_panel(const App *app, int count, float width) {
  Rectangle first = list_row(app, 0, count, width);
  Rectangle last = list_row(app, count - 1, count, width);
  ui_panel(&app->assets,
           (Rectangle){first.x - 40, first.y - 24, width + 80,
                       last.y + last.height - first.y + 48},
           UI_PANEL);
}

/* ---- Settings ---- */

enum {
  SETTING_VOLUME,
  SETTING_MUSIC,
  SETTING_SKIN,
  SETTING_LIVES,
  SETTING_GHOST,
  SETTING_FULLSCREEN,
  SETTING_TIMER,
  SETTING_SHAKE,
  SETTING_CONTROLS,
  SETTING_RESET,
  SETTING_BACK,
  SETTING_COUNT,
};

static const char *const SETTING_NAMES[SETTING_COUNT] = {
    "Volume",     "Music",      "Character",    "Lives",    "Ghost of best run",
    "Fullscreen", "Show timer", "Screen shake", "Controls", "Reset progress",
    "Back",
};

static const char *const SKIN_NAMES[SETTINGS_SKIN_COUNT] = {
    "Green", "Blue", "Pink", "Yellow", "Beige",
};

static Rectangle setting_row(const App *app, int i) {
  return list_row(app, i, SETTING_COUNT, ROW_WIDTH);
}

static bool *setting_toggle(Settings *s, int item) {
  switch (item) {
  case SETTING_MUSIC:
    return &s->music;
  case SETTING_LIVES:
    return &s->lives;
  case SETTING_GHOST:
    return &s->ghost;
  case SETTING_FULLSCREEN:
    return &s->fullscreen;
  case SETTING_TIMER:
    return &s->show_timer;
  case SETTING_SHAKE:
    return &s->screen_shake;
  default:
    return NULL;
  }
}

/* Changes a setting by step (-1 or 1; 0 means confirm). */
static void change_setting(App *app, int item, int step) {
  Settings *s = &app->settings;
  int dir = step == 0 ? 1 : step;
  bool *toggle = setting_toggle(s, item);

  if (toggle != NULL) {
    *toggle = !*toggle;
  } else if (item == SETTING_VOLUME) {
    int v = s->volume + dir;
    if (step == 0) {
      v = s->volume == SETTINGS_VOLUME_MAX ? 0 : s->volume + 1;
    }
    if (v < 0 || v > SETTINGS_VOLUME_MAX) {
      return;
    }
    s->volume = v;
  } else if (item == SETTING_SKIN) {
    s->skin = (s->skin + dir + SETTINGS_SKIN_COUNT) % SETTINGS_SKIN_COUNT;
  } else {
    if (step != 0) {
      return;
    }
    if (item == SETTING_CONTROLS) {
      assets_play(&app->assets, SFX_SELECT);
      app->controls_cursor = 0;
      app->controls_column = 0;
      app->controls_waiting = false;
      app->screen = SCREEN_CONTROLS;
    } else if (item == SETTING_RESET) {
      if (!app->reset_armed) {
        app->reset_armed = true;
        assets_play(&app->assets, SFX_ERROR);
      } else {
        app->reset_armed = false;
        app_reset_progress(app);
        assets_play(&app->assets, SFX_TOGGLE);
      }
    } else {
      assets_play(&app->assets, SFX_BACK);
      app->screen = SCREEN_MENU;
    }
    return;
  }

  app_apply_settings(app);
  app_save_settings(app);
  assets_play(&app->assets, SFX_TOGGLE);
}

/* Where the value widgets sit in a settings row, as draw_setting_value
   draws them. */
static float value_right(Rectangle r) {
  return r.x + r.width - 28;
}

static Rectangle volume_bar(Rectangle r) {
  float mid = r.y + (r.height - 4) / 2;
  return (Rectangle){value_right(r) - 260, mid - 13, 200, 26};
}

/* A click on the volume bar sets the volume there; a click on the left half
   of the character picker steps back. Anything else acts like confirm. */
static void click_setting(App *app, int i, Rectangle r) {
  Vector2 m = ui_mouse(app);

  if (i == SETTING_VOLUME) {
    Rectangle bar = volume_bar(r);
    if (m.x >= bar.x - 8 && m.x <= bar.x + bar.width + 8) {
      float f = fminf(1.0f, fmaxf(0.0f, (m.x - bar.x) / bar.width));
      int v = (int)lroundf(f * (float)SETTINGS_VOLUME_MAX);
      if (v != app->settings.volume) {
        app->settings.volume = v;
        app_apply_settings(app);
        app_save_settings(app);
        assets_play(&app->assets, SFX_TOGGLE);
      }
      return;
    }
  } else if (i == SETTING_SKIN) {
    float right = value_right(r);
    if (m.x >= right - 210 && m.x < right - 100) {
      change_setting(app, i, -1);
      return;
    }
  }

  change_setting(app, i, 0);
}

static void update_settings(App *app) {
  int before = app->settings_cursor;
  move_cursor(app, &app->settings_cursor, SETTING_COUNT);

  if (input_pressed(ACTION_LEFT)) {
    change_setting(app, app->settings_cursor, -1);
  } else if (input_pressed(ACTION_RIGHT)) {
    change_setting(app, app->settings_cursor, 1);
  }

  for (int i = 0; i < SETTING_COUNT; i++) {
    Rectangle r = setting_row(app, i);
    if (CheckCollisionPointRec(ui_mouse(app), r)) {
      if (mouse_moved()) {
        app->settings_cursor = i;
      }
      if (ui_clicked(app, r)) {
        app->settings_cursor = i;
        /* Clicking another row takes back the first press of Reset. */
        if (i != before) {
          app->reset_armed = false;
        }
        click_setting(app, i, r);
        return;
      }
    }
  }

  /* Moving off "Reset progress" takes back the first press. */
  if (app->settings_cursor != before) {
    app->reset_armed = false;
  }

  if (input_pressed(ACTION_CONFIRM)) {
    change_setting(app, app->settings_cursor, 0);
  } else if (input_pressed(ACTION_BACK)) {
    assets_play(&app->assets, SFX_BACK);
    app->screen = SCREEN_MENU;
  }
}

static void draw_setting_value(App *app, int i, Rectangle r, bool selected) {
  const Assets *a = &app->assets;
  const Settings *s = &app->settings;
  Color ink = selected ? UI_INK : UI_TEXT;
  float right = value_right(r);
  float mid = r.y + (r.height - 4) / 2;
  char text[48];

  switch (i) {
  case SETTING_VOLUME: {
    Rectangle bar = volume_bar(r);
    ui_bar(a, bar, (float)s->volume / (float)SETTINGS_VOLUME_MAX);
    snprintf(text, sizeof(text), "%d", s->volume);
    ui_text(text, right - (float)ui_text_width(text, 20), mid - 10, 20, ink);
    break;
  }
  case SETTING_SKIN: {
    float x = right - 200;
    ui_icon(a, UI_ARROW_LEFT, x, mid - 10, 1);
    ui_sprite(a, SHEET_CHARACTERS, render_skin_sprite(s->skin), x + 32,
              mid - 26, 2, WHITE);
    ui_text(SKIN_NAMES[s->skin], x + 90, mid - 10, 20, ink);
    ui_icon(a, UI_ARROW_RIGHT, right - 22, mid - 10, 1);
    break;
  }
  case SETTING_CONTROLS:
    ui_icon(a, UI_ARROW_RIGHT, right - 22, mid - 10, 1);
    break;
  case SETTING_RESET:
    if (app->reset_armed) {
      snprintf(text, sizeof(text), "Press again to erase");
      ui_text(text, right - (float)ui_text_width(text, 20), mid - 10, 20,
              selected ? (Color){180, 40, 40, 255} : UI_ACCENT);
    }
    break;
  default: {
    bool *toggle = setting_toggle(&app->settings, i);
    if (toggle == NULL) {
      break;
    }
    bool on = *toggle;
    if (i == SETTING_LIVES) {
      snprintf(text, sizeof(text), "%s", on ? "3 per level" : "Unlimited");
      ui_text(text, right - 40 - (float)ui_text_width(text, 20), mid - 10, 20,
              ink);
    } else {
      ui_text(on ? "On" : "Off", right - 90, mid - 10, 20, ink);
    }
    ui_icon(a, on ? UI_CHECK : UI_CROSS, right - 30, mid - 15, 2);
    break;
  }
  }
}

static void draw_settings(App *app) {
  float cx = center_x(app);
  ui_text_centered("SETTINGS", cx, 22, 40, UI_TEXT);
  draw_list_panel(app, SETTING_COUNT, ROW_WIDTH);

  for (int i = 0; i < SETTING_COUNT; i++) {
    Rectangle r = setting_row(app, i);
    bool selected = i == app->settings_cursor;
    if (i == SETTING_BACK) {
      ui_button(app, SETTING_NAMES[i], r, selected);
      continue;
    }

    ui_button(app, "", r, selected);
    ui_text(SETTING_NAMES[i], r.x + 28, r.y + (r.height - 4 - 20) / 2, 20,
            selected ? UI_INK : UI_TEXT);
    draw_setting_value(app, i, r, selected);
  }

  static const Prompt PROMPTS[] = {PROMPT_CLIMB, PROMPT_CHANGE, PROMPT_BACK};
  static const char *const LABELS[] = {"Choose", "Change", "Back"};
  draw_footer(app, PROMPTS, LABELS, 3);
}

/* ---- Controls ---- */

enum {
  CONTROL_DEFAULTS = BIND_COUNT,
  CONTROL_BACK,
  CONTROL_COUNT,
  /* Two keys and a gamepad button per action. */
  CONTROL_COLUMNS = BIND_KEYS + 1,
};

static const float CONTROL_WIDTH = 720.0f;
static const float CELL_WIDTH = 150.0f;
/* Seconds a rebind waits for a key before giving up. */
static const float BIND_TIMEOUT = 5.0f;
static float bind_wait = 0;

static const char *const BIND_LABELS[BIND_COUNT] = {
    "Left", "Right", "Up / climb", "Down / drop", "Jump", "Pause", "Restart",
};

static Rectangle control_row(const App *app, int i) {
  return list_row(app, i, CONTROL_COUNT, CONTROL_WIDTH);
}

static Rectangle control_cell(Rectangle row, int column) {
  float right = row.x + row.width - 20;
  float x = right - (float)(CONTROL_COLUMNS - column) * (CELL_WIDTH + 8);
  return (Rectangle){x, row.y + 5, CELL_WIDTH, row.height - 14};
}

/* Binds key to action b's slot, taking it off any other action. */
static void bind_key(Settings *s, int b, int slot, int key) {
  for (int other = 0; other < BIND_COUNT; other++) {
    for (int k = 0; k < BIND_KEYS; k++) {
      if (s->keys[other][k] == key) {
        s->keys[other][k] = BIND_NONE;
      }
    }
  }
  s->keys[b][slot] = key;
}

static void bind_button(Settings *s, int b, int button) {
  for (int other = 0; other < BIND_COUNT; other++) {
    if (s->buttons[other] == button) {
      s->buttons[other] = BIND_NONE;
    }
  }
  s->buttons[b] = button;
}

static void controls_changed(App *app) {
  app_apply_settings(app);
  app_save_settings(app);
  assets_play(&app->assets, SFX_TOGGLE);
}

static void choose_control(App *app) {
  int row = app->controls_cursor;
  if (row < BIND_COUNT) {
    assets_play(&app->assets, SFX_SELECT);
    app->controls_waiting = true;
    bind_wait = 0;
  } else if (row == CONTROL_DEFAULTS) {
    Settings def = settings_default();
    memcpy(app->settings.keys, def.keys, sizeof(def.keys));
    memcpy(app->settings.buttons, def.buttons, sizeof(def.buttons));
    controls_changed(app);
    app_message(app, "Controls reset");
  } else {
    assets_play(&app->assets, SFX_BACK);
    app->screen = SCREEN_SETTINGS;
  }
}

/* Waits for the key or button to bind, on the frames after the choice. */
static void update_binding(App *app) {
  Settings *s = &app->settings;
  int row = app->controls_cursor;
  bool pad_column = app->controls_column == BIND_KEYS;
  bind_wait += app->dt;

  if (pad_column) {
    int button = input_button_pressed_any();
    if (button != BIND_NONE) {
      bind_button(s, row, button);
      app->controls_waiting = false;
      controls_changed(app);
      return;
    }
    if (input_key_pressed_any() != BIND_NONE) {
      app->controls_waiting = false;
      assets_play(&app->assets, SFX_BACK);
      return;
    }
  } else {
    int key = input_key_pressed_any();
    if (key == KEY_DELETE) {
      s->keys[row][app->controls_column] = BIND_NONE;
      app->controls_waiting = false;
      controls_changed(app);
      return;
    }
    if (key != BIND_NONE) {
      bind_key(s, row, app->controls_column, key);
      app->controls_waiting = false;
      controls_changed(app);
      return;
    }
    if (input_button_pressed_any() != BIND_NONE) {
      app->controls_waiting = false;
      assets_play(&app->assets, SFX_BACK);
      return;
    }
  }

  if (bind_wait > BIND_TIMEOUT || IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) {
    app->controls_waiting = false;
    assets_play(&app->assets, SFX_BACK);
  }
}

static void update_controls(App *app) {
  if (app->controls_waiting) {
    update_binding(app);
    return;
  }

  move_cursor(app, &app->controls_cursor, CONTROL_COUNT);
  if (input_pressed(ACTION_LEFT) && app->controls_column > 0) {
    app->controls_column--;
    assets_play(&app->assets, SFX_MOVE);
  }
  if (input_pressed(ACTION_RIGHT) &&
      app->controls_column < CONTROL_COLUMNS - 1) {
    app->controls_column++;
    assets_play(&app->assets, SFX_MOVE);
  }

  for (int i = 0; i < CONTROL_COUNT; i++) {
    Rectangle r = control_row(app, i);
    if (!CheckCollisionPointRec(ui_mouse(app), r)) {
      continue;
    }
    if (mouse_moved()) {
      app->controls_cursor = i;
      for (int c = 0; i < BIND_COUNT && c < CONTROL_COLUMNS; c++) {
        if (CheckCollisionPointRec(ui_mouse(app), control_cell(r, c))) {
          app->controls_column = c;
        }
      }
    }
    if (ui_clicked(app, r)) {
      app->controls_cursor = i;
      choose_control(app);
      return;
    }
  }

  if (input_pressed(ACTION_CONFIRM)) {
    choose_control(app);
  } else if (input_pressed(ACTION_BACK)) {
    assets_play(&app->assets, SFX_BACK);
    app->screen = SCREEN_SETTINGS;
  }
}

static void draw_controls(App *app) {
  const Assets *a = &app->assets;
  float cx = center_x(app);
  ui_text_centered("CONTROLS", cx, 22, 40, UI_TEXT);
  draw_list_panel(app, CONTROL_COUNT, CONTROL_WIDTH);

  /* Column headings over the first row. */
  Rectangle top = control_row(app, 0);
  static const char *const HEADINGS[CONTROL_COLUMNS] = {"Key", "Other key",
                                                        "Gamepad"};
  for (int c = 0; c < CONTROL_COLUMNS; c++) {
    Rectangle cell = control_cell(top, c);
    ui_text_centered(HEADINGS[c], cell.x + cell.width / 2, top.y - 22, 10,
                     UI_DIM);
  }

  for (int i = 0; i < CONTROL_COUNT; i++) {
    Rectangle r = control_row(app, i);
    bool selected = i == app->controls_cursor;
    if (i >= BIND_COUNT) {
      ui_button(app, i == CONTROL_DEFAULTS ? "Reset to defaults" : "Back", r,
                selected);
      continue;
    }

    ui_button(app, "", r, selected);
    Color ink = selected ? UI_INK : UI_TEXT;
    ui_text(BIND_LABELS[i], r.x + 24, r.y + (r.height - 4 - 20) / 2, 20, ink);

    for (int c = 0; c < CONTROL_COLUMNS; c++) {
      Rectangle cell = control_cell(r, c);
      bool here = selected && c == app->controls_column;
      char name[16];
      if (here && app->controls_waiting) {
        snprintf(name, sizeof(name), "%s",
                 c == BIND_KEYS ? "Press button" : "Press key");
      } else if (c < BIND_KEYS) {
        input_key_name(app->settings.keys[i][c], name, sizeof(name));
      } else {
        input_button_name(app->settings.buttons[i], name, sizeof(name));
      }
      ui_panel(a, cell, here ? UI_PANEL_INSET : UI_PANEL);
      ui_text_centered(name, cell.x + cell.width / 2,
                       cell.y + (cell.height - 20) / 2, 20,
                       here ? UI_INK : UI_TEXT);
    }
  }

  if (app->controls_waiting) {
    static const Prompt PROMPTS[] = {PROMPT_BACK};
    static const char *const LABELS[] = {
        "Press the new key  (Delete clears, wait to cancel)"};
    draw_footer(app, PROMPTS, LABELS, 0);
    ui_text_centered(LABELS[0], cx, FOOTER_Y, 20, UI_TEXT);
    return;
  }

  static const Prompt PROMPTS[] = {PROMPT_CLIMB, PROMPT_CHANGE, PROMPT_CONFIRM,
                                   PROMPT_BACK};
  static const char *const LABELS[] = {"Action", "Column", "Rebind", "Back"};
  draw_footer(app, PROMPTS, LABELS, 4);
}

/* ---- My levels ---- */

/* Row 0 makes a new level; the others are the files found. */
static int custom_rows(const App *app) {
  return app->custom_count + 1;
}

static int custom_visible(void) {
  return (int)((CONTENT_BOTTOM - CONTENT_TOP - 40) / 62.0f);
}

/* The first row shown: the scroll stays put until the cursor leaves the
   rows in view, so hovering a row does not move the list under the mouse. */
static int custom_scroll(const App *app) {
  int visible = custom_visible();
  int first = app->custom_first;
  if (app->custom_cursor < first) {
    first = app->custom_cursor;
  } else if (app->custom_cursor >= first + visible) {
    first = app->custom_cursor - visible + 1;
  }
  int max = custom_rows(app) - visible;
  if (first > max) {
    first = max;
  }
  return first < 0 ? 0 : first;
}

static Rectangle custom_row(const App *app, int i) {
  float y = CONTENT_TOP + 40 + (float)(i - custom_scroll(app)) * 62.0f;
  return (Rectangle){center_x(app) - ROW_WIDTH / 2, y, ROW_WIDTH,
                     BUTTON_HEIGHT};
}

static bool custom_row_shown(const App *app, int i) {
  int first = custom_scroll(app);
  return i >= first && i < first + custom_visible();
}

static void choose_custom(App *app, int i, bool edit) {
  if (i == 0) {
    assets_play(&app->assets, SFX_SELECT);
    editor_open_new(app);
    return;
  }

  const CustomLevel *c = &app->custom_levels[i - 1];
  assets_play(&app->assets, SFX_SELECT);
  if (!edit) {
    app_play_file(app, c->path);
    return;
  }

  char *text = textfile_read(c->path, TEXTFILE_MAX);
  if (text == NULL) {
    app_message(app, "Could not read that level");
    return;
  }
  editor_open_text(app, text, c->path);
  free(text);
}

static void update_custom(App *app) {
  move_cursor(app, &app->custom_cursor, custom_rows(app));
  app->custom_first = custom_scroll(app);

  for (int i = 0; i < custom_rows(app); i++) {
    Rectangle r = custom_row(app, i);
    if (!custom_row_shown(app, i) ||
        !CheckCollisionPointRec(ui_mouse(app), r)) {
      continue;
    }
    if (mouse_moved()) {
      app->custom_cursor = i;
    }
    if (ui_clicked(app, r)) {
      choose_custom(app, i, false);
      return;
    }
  }

  float wheel = GetMouseWheelMove();
  if (wheel != 0) {
    int c = app->custom_cursor - (int)(wheel > 0 ? 1 : -1);
    app->custom_cursor = c < 0                   ? 0
                         : c >= custom_rows(app) ? custom_rows(app) - 1
                                                 : c;
    app->custom_first = custom_scroll(app);
  }

  if (input_pressed(ACTION_CONFIRM)) {
    choose_custom(app, app->custom_cursor, false);
  } else if (input_pressed(ACTION_EDIT)) {
    choose_custom(app, app->custom_cursor, true);
  } else if (input_pressed(ACTION_BACK)) {
    assets_play(&app->assets, SFX_BACK);
    app->screen = SCREEN_MENU;
  }
}

static void draw_custom(App *app) {
  const Assets *a = &app->assets;
  float cx = center_x(app);
  ui_text_centered("MY LEVELS", cx, 22, 40, UI_TEXT);
  ui_text_centered("Drop a level file on the window, or press Ctrl+V to paste "
                   "one",
                   cx, 70, 20, UI_TEXT);

  int visible = custom_visible();
  int shown = custom_rows(app) < visible ? custom_rows(app) : visible;
  Rectangle first = custom_row(app, custom_scroll(app));
  ui_panel(a,
           (Rectangle){first.x - 40, first.y - 24, ROW_WIDTH + 80,
                       (float)(shown - 1) * 62.0f + BUTTON_HEIGHT + 48},
           UI_PANEL);

  for (int i = 0; i < custom_rows(app); i++) {
    if (!custom_row_shown(app, i)) {
      continue;
    }
    Rectangle r = custom_row(app, i);
    bool selected = i == app->custom_cursor;
    if (i == 0) {
      ui_button(app, "+ New level", r, selected);
      continue;
    }

    const CustomLevel *c = &app->custom_levels[i - 1];
    ui_button(app, "", r, selected);
    Color ink = selected ? UI_INK : UI_TEXT;
    ui_text(c->title, r.x + 28, r.y + (r.height - 4 - 20) / 2, 20, ink);
  }

  if (custom_scroll(app) > 0) {
    ui_text_centered("...", cx, first.y - 20, 20, UI_TEXT);
  }
  if (custom_scroll(app) + visible < custom_rows(app)) {
    Rectangle last = custom_row(app, custom_scroll(app) + visible - 1);
    ui_text_centered("...", cx, last.y + last.height + 2, 20, UI_TEXT);
  }
  if (app->custom_count == 0) {
    Rectangle r = custom_row(app, 0);
    ui_text_centered("No levels yet: make one, or drop a file here", cx,
                     r.y + r.height + 44, 20, UI_TEXT);
  }

  static const Prompt PROMPTS[] = {PROMPT_CLIMB, PROMPT_CONFIRM, PROMPT_EDIT,
                                   PROMPT_BACK};
  static const char *const LABELS[] = {"Choose", "Play", "Edit", "Back"};
  draw_footer(app, PROMPTS, LABELS, 4);
}

/* ---- Shared ---- */

static void update_demo(App *app) {
  static float accumulator = 0;
  GameInput none = {0};
  accumulator += app->dt;
  while (accumulator >= GAME_DT) {
    game_step(&app->demo, &none);
    accumulator -= GAME_DT;
  }

  app->demo_x += app->dt * DEMO_SPEED;
}

void menus_update(App *app) {
  update_demo(app);

  switch (app->screen) {
  case SCREEN_MENU:
    update_title(app);
    break;
  case SCREEN_LEVELS:
    update_levels(app);
    break;
  case SCREEN_SETTINGS:
    update_settings(app);
    break;
  case SCREEN_CONTROLS:
    update_controls(app);
    break;
  case SCREEN_CUSTOM:
    update_custom(app);
    break;
  case SCREEN_EDITOR:
  case SCREEN_PLAY:
    break;
  }
}

void menus_draw(App *app) {
  const Game *demo = &app->demo;
  float vw = (float)app->view_width;
  float level_w = (float)(demo->level.width * TILE_SIZE);
  float level_h = (float)(demo->level.height * TILE_SIZE);

  /* Sweep back and forth across the demo level. */
  float range = fmaxf(1, level_w - vw);
  float t = fmodf(app->demo_x, 2 * range);
  float x = floorf(t < range ? t : 2 * range - t);
  View view = {x, level_h - (float)VIEW_HEIGHT, vw, (float)VIEW_HEIGHT};

  render_background(&app->assets, demo->level.theme, view, level_h);
  Camera2D camera = {.target = {view.x, view.y}, .zoom = 1.0f};
  BeginMode2D(camera);
  render_world(&app->assets, demo, view, app->settings.skin, app->time);
  EndMode2D();
  /* The title screen shows the level off; elsewhere it is dimmed so the
     menus stand out. */
  unsigned char dim = app->screen == SCREEN_MENU ? 30 : 160;
  DrawRectangle(0, 0, (int)vw, VIEW_HEIGHT, (Color){20, 16, 40, dim});
}

void menus_draw_ui(App *app) {
  switch (app->screen) {
  case SCREEN_MENU:
    draw_title(app);
    break;
  case SCREEN_LEVELS:
    draw_levels(app);
    break;
  case SCREEN_SETTINGS:
    draw_settings(app);
    break;
  case SCREEN_CONTROLS:
    draw_controls(app);
    break;
  case SCREEN_CUSTOM:
    draw_custom(app);
    break;
  case SCREEN_EDITOR:
  case SCREEN_PLAY:
    break;
  }
}
