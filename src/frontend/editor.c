#include "editor_screen.h"

#include "input.h"
#include "play.h"
#include "render.h"
#include "ui.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

/* ---- Brushes ---- */

typedef struct {
  char c;
  const char *name;
  Sheet sheet;
  /* Sprite for the palette, or -1 to show the character itself. */
  int sprite;
} Brush;

static const Brush BRUSHES[] = {
    {'#', "Ground", SHEET_TILES, 2},
    {'B', "Block", SHEET_BLOCKS_ROCK, 3},
    {'=', "One-way platform", SHEET_TILES, 48},
    {'H', "Ladder", SHEET_TILES, 71},
    {'^', "Spikes", SHEET_TILES, 68},
    {'~', "Water", SHEET_TILES, 73},
    {'?', "Coin box", SHEET_TILES, 10},
    {'L', "Locked block", SHEET_TILES, SPRITE_LOCK},
    {'k', "Key", SHEET_TILES, SPRITE_KEY},
    {'P', "Player start", SHEET_CHARACTERS, 0},
    {'D', "Exit door", SHEET_TILES, 150},
    {'c', "Checkpoint", SHEET_TILES, SPRITE_FLAG},
    {'o', "Coin", SHEET_TILES, SPRITE_COIN},
    {'$', "Gem", SHEET_TILES, SPRITE_GEM},
    {'+', "Heart", SHEET_TILES, SPRITE_HEART_FULL},
    {'f', "Food", SHEET_FOOD, 13},
    {'S', "Spring", SHEET_TILES, 108},
    {'m', "Mushroom cap", SHEET_TILES, 13},
    {'&', "Heart box", SHEET_TILES, 11},
    {'w', "Walker", SHEET_CHARACTERS, 18},
    {'x', "Spiky walker", SHEET_CHARACTERS, 15},
    {'W', "Big walker (two stomps)", SHEET_CHARACTERS, 21},
    {'h', "Hopper", SHEET_CHARACTERS, 13},
    {'b', "Bat", SHEET_CHARACTERS, 24},
    {'g', "Spike ball", SHEET_CHARACTERS, 8},
    {'C', "Crusher", SHEET_CHARACTERS, 12},
    {'T', "Turret (shoots)", SHEET_CHARACTERS, -1},
    {'R', "Red walker (charges)", SHEET_CHARACTERS, -1},
    {'G', "Ghost (shy when watched)", SHEET_CHARACTERS, -1},
    {'J', "Pumpkin (rolls at you)", SHEET_CHARACTERS, -1},
    {'F', "Flame jet", SHEET_CHARACTERS, -1},
    {'v', "Icicle (falls)", SHEET_CHARACTERS, -1},
    {'l', "Lever (swaps switch blocks)", SHEET_TILES, 64},
    {'u', "Button (swaps them for 5 s)", SHEET_TILES, 148},
    {'[', "Red switch block (starts solid)", SHEET_CHARACTERS, -1},
    {']', "Blue switch block (starts open)", SHEET_CHARACTERS, -1},
    {'%', "Fake wall (walk through)", SHEET_CHARACTERS, -1},
    {'E', "Secret exit", SHEET_CHARACTERS, -1},
    {'K', "Boss: the Stone King", SHEET_CHARACTERS, -1},
    {'d', "Diver bird (swoops)", SHEET_CHARACTERS, -1},
    {'p', "Fish (leaps from water)", SHEET_CHARACTERS, -1},
    {'a', "Wall crawler", SHEET_CHARACTERS, -1},
    {'s', "Snowball (grows)", SHEET_CHARACTERS, -1},
    {'Q', "Mimic (fake coin box)", SHEET_CHARACTERS, -1},
    {'M', "Moving platform (sideways)", SHEET_TILES, 153},
    {'V', "Moving platform (up/down)", SHEET_TILES, 154},
    {'!', "Platform stop", SHEET_TILES, -1},
    {'*', "Decoration", SHEET_TILES, 124},
    {' ', "Eraser", SHEET_TILES, -1},
};

enum { FRONT_BRUSHES = (int)(sizeof(BRUSHES) / sizeof(BRUSHES[0])) };

/* The back layer's brushes. The theme's stamps come after these, and the
   eraser last. */
static const Brush BACK_BRUSHES[] = {
    {'#', "Back ground", SHEET_TILES, 122},
    {'@', "Leaves", SHEET_TILES, 18},
    {'I', "Tree trunk", SHEET_TILES, 137},
    {'i', "Thin trunk", SHEET_TILES, 116},
    {'-', "Branch", SHEET_TILES, 119},
    {'%', "Leaf clump", SHEET_TILES, 98},
    {'p', "Pipe", SHEET_TILES, 133},
    {'Z', "Waterfall", SHEET_TILES, 54},
    {'j', "Chain", SHEET_TILES, 8},
    {'<', "Sign (left)", SHEET_TILES, 87},
    {'>', "Sign (right)", SHEET_TILES, 88},
    {'n', "Notice board", SHEET_TILES, 86},
    {'F', "Fence", SHEET_TILES, 106},
    {'X', "Crate", SHEET_TILES, 26},
    {'*', "Decoration", SHEET_TILES, 124},
    {',', "Sprout", SHEET_TILES, 124},
    {';', "Tall grass", SHEET_TILES, 125},
    {'t', "Pine", SHEET_TILES, 126},
    {'y', "Cactus", SHEET_TILES, 127},
    {'r', "Red mushroom", SHEET_TILES, 128},
    {'q', "Tan mushroom", SHEET_TILES, 129},
    {'e', "Snowman", SHEET_TILES, 145},
    {'v', "Bones", SHEET_TILES, 144},
};

enum {
  BACK_BRUSHES_FIXED = (int)(sizeof(BACK_BRUSHES) / sizeof(BACK_BRUSHES[0]))
};

static const Brush ERASER = {' ', "Eraser", SHEET_TILES, -1};

static int brush_count(const Editor *e) {
  if (!e->on_back) {
    return FRONT_BRUSHES;
  }
  return BACK_BRUSHES_FIXED + render_stamp_count(e->theme) + 1;
}

/* Brush i of the layer being painted. A theme stamp's brush has the sheet
   SHEET_COUNT: its picture is the stamp's. */
static Brush brush_at(const Editor *e, int i) {
  if (!e->on_back) {
    return BRUSHES[i];
  }
  if (i < BACK_BRUSHES_FIXED) {
    return BACK_BRUSHES[i];
  }
  int stamp = i - BACK_BRUSHES_FIXED;
  if (stamp < render_stamp_count(e->theme)) {
    char c = render_stamp_key(stamp);
    return (Brush){c, render_stamp_name(e->theme, c), SHEET_COUNT, 0};
  }
  return ERASER;
}

static Brush current_brush(const Editor *e) {
  return brush_at(e, e->brush);
}

static const float T = (float)TILE_SIZE;
static const float PALETTE_HEIGHT = 112.0f;
static const float STATUS_HEIGHT = 44.0f;

/* ---- The level text ---- */

static void editor_text(const Editor *e, char *out, int size) {
  int len = snprintf(out, (size_t)size, "title: %s\ntheme: %s\n", e->title,
                     theme_name(e->theme));
  if (e->par > 0 && len >= 0 && len < size) {
    len += snprintf(out + len, (size_t)(size - len), "par: %d\n", e->par);
  }
  if (e->secret[0] != '\0' && len >= 0 && len < size) {
    len += snprintf(out + len, (size_t)(size - len), "secret: %s\n", e->secret);
  }
  if (len >= 0 && len < size) {
    len += snprintf(out + len, (size_t)(size - len), "---\n");
  }
  char row[LEVEL_MAX_WIDTH + 2];
  for (int y = 0; y < e->height && len >= 0 && len < size; y++) {
    memcpy(row, e->cells[y], (size_t)e->width);
    /* Keep the row's width: an editor might strip a trailing space. */
    if (row[e->width - 1] == ' ') {
      row[e->width - 1] = '.';
    }
    row[e->width] = '\0';
    len += snprintf(out + len, (size_t)(size - len), "%s\n", row);
  }

  /* The back layer, if it has anything, down to its last row in use. */
  int rows = 0;
  for (int y = 0; y < e->height; y++) {
    for (int x = 0; x < e->width; x++) {
      if (e->back[y][x] != ' ') {
        rows = y + 1;
      }
    }
  }
  if (rows > 0 && len >= 0 && len < size) {
    len += snprintf(out + len, (size_t)(size - len), "---\n");
  }
  for (int y = 0; y < rows && len >= 0 && len < size; y++) {
    int n = e->width;
    while (n > 0 && e->back[y][n - 1] == ' ') {
      n--;
    }
    memcpy(row, e->back[y], (size_t)n);
    row[n] = '\0';
    len += snprintf(out + len, (size_t)(size - len), "%s\n", row);
  }
}

enum { TEXT_MAX = LEVEL_MAX_WIDTH * LEVEL_MAX_HEIGHT * 2 + 256 };

static void refresh_preview(Editor *e) {
  static char text[TEXT_MAX];
  editor_text(e, text, sizeof(text));
  if (level_parse_draft(&e->preview_level, text, NULL)) {
    game_init(&e->preview, &e->preview_level);
    e->preview.show_secrets = true;
  }
  e->preview_stale = false;
}

static void load_level(Editor *e, const Level *level, const char *path) {
  memset(e->cells, ' ', sizeof(e->cells));
  memset(e->back, ' ', sizeof(e->back));
  e->on_back = false;
  e->other_brush = 0;
  snprintf(e->title, sizeof(e->title), "%s", level->title);
  e->theme = level->theme;
  e->par = level->par;
  snprintf(e->secret, sizeof(e->secret), "%s", level->secret);
  e->width = level->width < EDITOR_MIN_WIDTH ? EDITOR_MIN_WIDTH : level->width;
  e->height =
      level->height < EDITOR_MIN_HEIGHT ? EDITOR_MIN_HEIGHT : level->height;
  for (int y = 0; y < level->height; y++) {
    for (int x = 0; x < level->width; x++) {
      e->cells[y][x] = level_cell_char(level, x, y);
      e->back[y][x] = level_back_char(level, x, y);
    }
  }
  snprintf(e->path, sizeof(e->path), "%s", path != NULL ? path : "");
  e->dirty = false;
  e->menu_open = false;
  e->naming = false;
  e->quit_armed = false;
  e->painting = false;
  e->erasing = false;
  e->wait_release = true;
  e->brush = 0;
  e->undo_count = 0;
  e->redo_count = 0;
  e->stroke = false;
  e->cursor_x = level->start_x >= 0 ? level->start_x : 2;
  e->cursor_y = level->start_y >= 0 ? level->start_y : e->height - 3;
  /* Start at the left of the map with its bottom just above the palette;
     editor_update keeps the cursor in view from there. */
  e->cam_x = -2 * T;
  e->cam_y = (float)e->height * T + T - (float)VIEW_HEIGHT +
             PALETTE_HEIGHT * (float)VIEW_HEIGHT / (float)UI_HEIGHT;
  e->preview_stale = true;
  e->recenter = true;
}

void editor_open_new(App *app) {
  static Level level;
  static char text[TEXT_MAX];
  int width = 64;
  int height = 16;
  int len =
      snprintf(text, sizeof(text), "title: My Level\ntheme: grass\n---\n");
  for (int y = 0; y < height; y++) {
    char row[LEVEL_MAX_WIDTH + 1];
    for (int x = 0; x < width; x++) {
      row[x] = y >= height - 2 ? '#' : ' ';
    }
    if (y == height - 3) {
      row[2] = 'P';
      row[width - 4] = 'D';
    }
    row[width - 1] = row[width - 1] == ' ' ? '.' : row[width - 1];
    row[width] = '\0';
    len += snprintf(text + len, sizeof(text) - (size_t)len, "%s\n", row);
  }

  level_parse_draft(&level, text, NULL);
  load_level(&app->editor, &level, NULL);
  app->editor.dirty = true;
  app->screen = SCREEN_EDITOR;
}

bool editor_open_text(App *app, const char *text, const char *path) {
  static Level level;
  const char *err = "not a level";
  if (!level_parse_draft(&level, text, &err)) {
    char message[96];
    snprintf(message, sizeof(message), "Cannot edit: %s", err);
    app_message(app, message);
    return false;
  }

  load_level(&app->editor, &level, path);
  /* A copy of a built-in level has no file yet. */
  app->editor.dirty = path == NULL || path[0] == '\0';
  app->screen = SCREEN_EDITOR;
  return true;
}

void editor_resume(App *app) {
  app->from_editor = false;
  app->editor.wait_release = true;
  app->screen = SCREEN_EDITOR;
}

/* ---- Undo ---- */

static void take_snapshot(const Editor *e, EditorSnapshot *out) {
  out->theme = e->theme;
  out->width = e->width;
  out->height = e->height;
  memcpy(out->cells, e->cells, sizeof(out->cells));
  memcpy(out->back, e->back, sizeof(out->back));
}

static void swap_snapshot(Editor *e, EditorSnapshot *with) {
  static EditorSnapshot current;
  take_snapshot(e, &current);
  e->theme = with->theme;
  e->width = with->width;
  e->height = with->height;
  memcpy(e->cells, with->cells, sizeof(e->cells));
  memcpy(e->back, with->back, sizeof(e->back));
  *with = current;
}

/* Remembers the map as it is, before a change. */
static void push_undo(Editor *e) {
  e->redo_count = 0;
  if (e->undo_count == EDITOR_UNDO_MAX) {
    memmove(&e->history[0], &e->history[1],
            sizeof(e->history[0]) * (EDITOR_UNDO_MAX - 1));
    e->undo_count--;
  }
  take_snapshot(e, &e->history[e->undo_count++]);
}

static void after_history(App *app) {
  Editor *e = &app->editor;
  e->cursor_x = e->cursor_x >= e->width ? e->width - 1 : e->cursor_x;
  e->cursor_y = e->cursor_y >= e->height ? e->height - 1 : e->cursor_y;
  if (e->brush >= brush_count(e)) {
    e->brush = brush_count(e) - 1;
  }
  e->dirty = true;
  e->quit_armed = false;
  e->preview_stale = true;
  e->stroke = false;
}

static void undo(App *app) {
  Editor *e = &app->editor;
  if (e->undo_count == 0) {
    app_message(app, "Nothing to undo");
    assets_play(&app->assets, SFX_ERROR);
    return;
  }
  e->undo_count--;
  e->redo_count++;
  swap_snapshot(e, &e->history[e->undo_count]);
  after_history(app);
  assets_play(&app->assets, SFX_BACK);
}

static void redo(App *app) {
  Editor *e = &app->editor;
  if (e->redo_count == 0) {
    app_message(app, "Nothing to redo");
    assets_play(&app->assets, SFX_ERROR);
    return;
  }
  swap_snapshot(e, &e->history[e->undo_count]);
  e->undo_count++;
  e->redo_count--;
  after_history(app);
  assets_play(&app->assets, SFX_TOGGLE);
}

/* ---- Editing ---- */

static int count_of(const Editor *e, char c) {
  int n = 0;
  for (int y = 0; y < e->height; y++) {
    for (int x = 0; x < e->width; x++) {
      n += e->cells[y][x] == c;
    }
  }
  return n;
}

static bool is_object(char c) {
  return level_char_is_object(c);
}

static int object_count(const Editor *e) {
  int n = 0;
  for (int y = 0; y < e->height; y++) {
    for (int x = 0; x < e->width; x++) {
      n += is_object(e->cells[y][x]);
    }
  }
  return n;
}

static void paint(App *app, int x, int y, char c) {
  Editor *e = &app->editor;
  if (x < 0 || x >= e->width || y < 0 || y >= e->height) {
    return;
  }

  if (e->on_back) {
    if (e->back[y][x] == c) {
      return;
    }
    if (!e->stroke) {
      push_undo(e);
      e->stroke = true;
    }
    e->back[y][x] = c;
    e->dirty = true;
    e->quit_armed = false;
    e->preview_stale = true;
    return;
  }

  if (e->cells[y][x] == c) {
    return;
  }

  if (c == '$' && count_of(e, '$') >= LEVEL_MAX_GEMS) {
    app_message(app, "A level holds at most 8 gems");
    return;
  }
  if (is_object(c) && !is_object(e->cells[y][x]) &&
      object_count(e) >= LEVEL_MAX_SPAWNS) {
    app_message(app, "Too many objects");
    return;
  }

  /* A whole stroke is undone at once. Saved before the old start is
     cleared, so undo brings it back. */
  if (!e->stroke) {
    push_undo(e);
    e->stroke = true;
  }

  /* One start: painting it moves it. */
  if (c == 'P') {
    for (int yy = 0; yy < e->height; yy++) {
      for (int xx = 0; xx < e->width; xx++) {
        if (e->cells[yy][xx] == 'P') {
          e->cells[yy][xx] = ' ';
        }
      }
    }
  }

  e->cells[y][x] = c;
  e->dirty = true;
  e->quit_armed = false;
  e->preview_stale = true;
}

static void resize(App *app, int dw, int dh) {
  Editor *e = &app->editor;
  /* Steps stop at the limits, so any width can reach them. */
  int w = e->width + dw;
  int h = e->height + dh;
  if (dw != 0 && e->width >= EDITOR_MIN_WIDTH && e->width <= LEVEL_MAX_WIDTH) {
    w = w < EDITOR_MIN_WIDTH  ? EDITOR_MIN_WIDTH
        : w > LEVEL_MAX_WIDTH ? LEVEL_MAX_WIDTH
                              : w;
  }
  if (w == e->width && h == e->height) {
    assets_play(&app->assets, SFX_ERROR);
    return;
  }
  if (w < EDITOR_MIN_WIDTH || w > LEVEL_MAX_WIDTH || h < EDITOR_MIN_HEIGHT ||
      h > LEVEL_MAX_HEIGHT) {
    assets_play(&app->assets, SFX_ERROR);
    return;
  }

  /* Shrinking clears what falls outside, so it can only come back by undo. */
  push_undo(e);

  /* Height changes at the top, so the ground stays at the bottom. */
  char(*layers[2])[LEVEL_MAX_WIDTH] = {e->cells, e->back};
  for (int l = 0; l < 2; l++) {
    char(*cells)[LEVEL_MAX_WIDTH] = layers[l];
    if (dh > 0) {
      memmove(cells[dh], cells[0], (size_t)e->height * LEVEL_MAX_WIDTH);
      memset(cells[0], ' ', (size_t)dh * LEVEL_MAX_WIDTH);
    } else if (dh < 0) {
      memmove(cells[0], cells[-dh], (size_t)h * LEVEL_MAX_WIDTH);
      memset(cells[h], ' ', (size_t)(-dh) * LEVEL_MAX_WIDTH);
    }
    for (int y = 0; y < LEVEL_MAX_HEIGHT; y++) {
      for (int x = w; x < LEVEL_MAX_WIDTH; x++) {
        cells[y][x] = ' ';
      }
    }
  }

  e->width = w;
  e->height = h;
  e->cursor_y += dh;
  e->cursor_x = e->cursor_x >= w ? w - 1 : e->cursor_x;
  e->cursor_y = e->cursor_y < 0 ? 0 : e->cursor_y >= h ? h - 1 : e->cursor_y;
  e->dirty = true;
  e->quit_armed = false;
  e->preview_stale = true;
  assets_play(&app->assets, SFX_TOGGLE);
}

static bool save(App *app) {
  Editor *e = &app->editor;
  static char text[TEXT_MAX];
  editor_text(e, text, sizeof(text));

  bool ok;
  if (e->path[0] == '\0') {
    ok = app_save_new_level(app, text, e->title, e->path, sizeof(e->path));
    if (!ok) {
      e->path[0] = '\0';
    }
  } else {
    ok = app_write_level(app, e->path, text);
  }

  if (ok) {
    e->dirty = false;
    app_message(app, "Level saved");
    assets_play(&app->assets, SFX_CHECKPOINT);
  } else {
    assets_play(&app->assets, SFX_ERROR);
  }
  return ok;
}

static void playtest(App *app) {
  Editor *e = &app->editor;
  static char text[TEXT_MAX];
  static Level check;
  editor_text(e, text, sizeof(text));

  const char *err = "not a level";
  if (!level_parse(&check, text, &err)) {
    char message[96];
    snprintf(message, sizeof(message), "Cannot play yet: %s", err);
    app_message(app, message);
    assets_play(&app->assets, SFX_ERROR);
    return;
  }

  e->menu_open = false;
  e->painting = false;
  e->erasing = false;
  app->from_editor = true;
  assets_play(&app->assets, SFX_SELECT);
  app_play_text(app, text, e->path[0] != '\0' ? e->path : NULL);
}

static void quit(App *app) {
  Editor *e = &app->editor;
  if (e->dirty && !e->quit_armed) {
    e->quit_armed = true;
    app_message(app, "Unsaved changes: choose Quit again to leave");
    assets_play(&app->assets, SFX_ERROR);
    return;
  }

  assets_play(&app->assets, SFX_BACK);
  e->menu_open = false;
  app_scan_custom(app);
  app->screen = SCREEN_CUSTOM;
}

/* ---- The menu ---- */

enum {
  ITEM_RESUME,
  ITEM_PLAYTEST,
  ITEM_SAVE,
  ITEM_TITLE,
  ITEM_THEME,
  ITEM_WIDTH,
  ITEM_HEIGHT,
  ITEM_QUIT,
  ITEM_COUNT,
};

static const float MENU_WIDTH = 520.0f;
static const float MENU_ROW = 52.0f;

static Rectangle menu_row(const App *app, int i) {
  float total = (float)ITEM_COUNT * MENU_ROW;
  float top = floorf(((float)UI_HEIGHT - total) / 2) + 20;
  return (Rectangle){floorf(ui_width(app) / 2 - MENU_WIDTH / 2),
                     top + (float)i * MENU_ROW, MENU_WIDTH, MENU_ROW - 8};
}

static void menu_change(App *app, int item, int step) {
  Editor *e = &app->editor;
  switch (item) {
  case ITEM_THEME:
    push_undo(e);
    e->theme = (Theme)(((int)e->theme + step + THEME_COUNT) % THEME_COUNT);
    if (e->brush >= brush_count(e)) {
      e->brush = brush_count(e) - 1;
    }
    e->dirty = true;
    e->quit_armed = false;
    e->preview_stale = true;
    assets_play(&app->assets, SFX_TOGGLE);
    break;
  case ITEM_WIDTH:
    resize(app, step * 4, 0);
    break;
  case ITEM_HEIGHT:
    resize(app, 0, step);
    break;
  default:
    break;
  }
}

static void menu_choose(App *app, int item) {
  Editor *e = &app->editor;
  switch (item) {
  case ITEM_RESUME:
    e->menu_open = false;
    assets_play(&app->assets, SFX_RESUME);
    break;
  case ITEM_PLAYTEST:
    playtest(app);
    break;
  case ITEM_SAVE:
    save(app);
    break;
  case ITEM_TITLE:
    e->naming = true;
    snprintf(e->old_title, sizeof(e->old_title), "%s", e->title);
    e->old_dirty = e->dirty;
    assets_play(&app->assets, SFX_SELECT);
    break;
  case ITEM_QUIT:
    quit(app);
    break;
  default:
    menu_change(app, item, 1);
    break;
  }
}

static void update_naming(App *app) {
  Editor *e = &app->editor;
  size_t len = strlen(e->title);
  int c;
  while ((c = GetCharPressed()) != 0) {
    if (c >= 32 && c < 127 && c != ':' && len < sizeof(e->title) - 1) {
      e->title[len++] = (char)c;
      e->title[len] = '\0';
      e->dirty = true;
      e->quit_armed = false;
    }
  }
  if ((IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE)) &&
      len > 0) {
    e->title[--len] = '\0';
    e->dirty = true;
    e->quit_armed = false;
  }
  if (IsKeyPressed(KEY_ESCAPE) ||
      input_button_pressed(GAMEPAD_BUTTON_RIGHT_FACE_RIGHT)) {
    snprintf(e->title, sizeof(e->title), "%s", e->old_title);
    e->dirty = e->old_dirty;
    e->naming = false;
    assets_play(&app->assets, SFX_BACK);
  } else if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER) ||
             input_button_pressed(GAMEPAD_BUTTON_RIGHT_FACE_DOWN)) {
    /* The level file drops spaces at either end, so do it here too. A
       title of only spaces keeps the old one. */
    size_t start = strspn(e->title, " ");
    len = strlen(e->title);
    while (len > start && e->title[len - 1] == ' ') {
      len--;
    }
    if (len == start) {
      snprintf(e->title, sizeof(e->title), "%s", e->old_title);
      e->dirty = e->old_dirty;
    } else {
      memmove(e->title, e->title + start, len - start);
      e->title[len - start] = '\0';
    }
    e->naming = false;
    assets_play(&app->assets, SFX_TOGGLE);
  }
}

static void update_menu(App *app) {
  Editor *e = &app->editor;
  if (e->naming) {
    update_naming(app);
    return;
  }

  if (input_pressed(ACTION_UP)) {
    e->menu_cursor = (e->menu_cursor + ITEM_COUNT - 1) % ITEM_COUNT;
    assets_play(&app->assets, SFX_MOVE);
  }
  if (input_pressed(ACTION_DOWN)) {
    e->menu_cursor = (e->menu_cursor + 1) % ITEM_COUNT;
    assets_play(&app->assets, SFX_MOVE);
  }
  if (input_pressed(ACTION_LEFT)) {
    menu_change(app, e->menu_cursor, -1);
  }
  if (input_pressed(ACTION_RIGHT)) {
    menu_change(app, e->menu_cursor, 1);
  }

  for (int i = 0; i < ITEM_COUNT; i++) {
    Rectangle r = menu_row(app, i);
    if (!CheckCollisionPointRec(ui_mouse(app), r)) {
      continue;
    }
    Vector2 d = GetMouseDelta();
    if (d.x != 0 || d.y != 0) {
      e->menu_cursor = i;
    }
    if (ui_clicked(app, r)) {
      bool left = ui_mouse(app).x < r.x + r.width / 2;
      if (i == ITEM_THEME || i == ITEM_WIDTH || i == ITEM_HEIGHT) {
        menu_change(app, i, left ? -1 : 1);
      } else {
        menu_choose(app, i);
      }
      return;
    }
  }

  if (input_pressed(ACTION_CONFIRM)) {
    menu_choose(app, e->menu_cursor);
  } else if (input_pressed(ACTION_BACK) || input_pressed(ACTION_PAUSE)) {
    e->menu_open = false;
    assets_play(&app->assets, SFX_RESUME);
  }
}

/* ---- The map ---- */

static float view_width(const App *app) {
  return (float)app->view_width;
}

/* The map area of the canvas, above the palette. */
static float map_height(const App *app) {
  float ui_per_pixel = (float)UI_HEIGHT / (float)VIEW_HEIGHT;
  (void)app;
  return (float)VIEW_HEIGHT - (PALETTE_HEIGHT + STATUS_HEIGHT) / ui_per_pixel;
}

/* The mouse in world pixels. */
static Vector2 mouse_world(const App *app) {
  Vector2 m = GetMousePosition();
  /* The map is drawn from the floored camera, so pick from it too. */
  return (Vector2){
      (m.x - app->offset.x) / app->scale + floorf(app->editor.cam_x),
      (m.y - app->offset.y) / app->scale + floorf(app->editor.cam_y)};
}

static bool mouse_on_map(const App *app) {
  Vector2 m = GetMousePosition();
  float y = (m.y - app->offset.y) / app->scale;
  float ui_per_pixel = (float)UI_HEIGHT / (float)VIEW_HEIGHT;
  return y >= STATUS_HEIGHT / ui_per_pixel &&
         y < map_height(app) + STATUS_HEIGHT / ui_per_pixel;
}

static void keep_cursor_in_view(App *app) {
  Editor *e = &app->editor;
  float ui_per_pixel = (float)UI_HEIGHT / (float)VIEW_HEIGHT;
  float top = STATUS_HEIGHT / ui_per_pixel;
  float cx = (float)e->cursor_x * T;
  float cy = (float)e->cursor_y * T;
  float vw = view_width(app);
  float vh = map_height(app);

  if (cx < e->cam_x + 2 * T) {
    e->cam_x = cx - 2 * T;
  } else if (cx + T > e->cam_x + vw - 2 * T) {
    e->cam_x = cx + 3 * T - vw;
  }
  if (cy < e->cam_y + top + T) {
    e->cam_y = cy - top - T;
  } else if (cy + T > e->cam_y + top + vh - T) {
    e->cam_y = cy + 2 * T - top - vh;
  }
}

static void clamp_camera(App *app) {
  Editor *e = &app->editor;
  float vw = view_width(app);
  float min_x = -4 * T;
  float max_x = (float)e->width * T + 4 * T - vw;
  e->cam_x = fmaxf(min_x, fminf(e->cam_x, fmaxf(min_x, max_x)));
  float min_y = -6 * T;
  float max_y = (float)e->height * T + 6 * T - (float)VIEW_HEIGHT;
  e->cam_y = fmaxf(min_y, fminf(e->cam_y, fmaxf(min_y, max_y)));
}

static void move_cursor_by(App *app, int dx, int dy) {
  Editor *e = &app->editor;
  int x = e->cursor_x + dx;
  int y = e->cursor_y + dy;
  e->cursor_x = x < 0 ? 0 : x >= e->width ? e->width - 1 : x;
  e->cursor_y = y < 0 ? 0 : y >= e->height ? e->height - 1 : y;
  keep_cursor_in_view(app);
}

static bool key_repeat(int key) {
  return IsKeyPressed(key) || IsKeyPressedRepeat(key);
}

static void update_map(App *app) {
  Editor *e = &app->editor;
  bool ctrl = IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL) ||
              IsKeyDown(KEY_LEFT_SUPER) || IsKeyDown(KEY_RIGHT_SUPER);

  if (ctrl && IsKeyPressed(KEY_S)) {
    save(app);
    return;
  }
  /* raylib's keys are positions on a US keyboard: Z on an AZERTY keyboard
     is KEY_W, so both undo. */
  bool shift = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
  if (ctrl && (key_repeat(KEY_Z) || key_repeat(KEY_W))) {
    if (shift) {
      redo(app);
    } else {
      undo(app);
    }
    return;
  }
  if (ctrl && key_repeat(KEY_Y)) {
    redo(app);
    return;
  }
  if (IsKeyPressed(KEY_ESCAPE) ||
      input_button_pressed(GAMEPAD_BUTTON_MIDDLE_RIGHT) ||
      input_pressed(ACTION_PAUSE)) {
    e->menu_open = true;
    e->menu_cursor = ITEM_RESUME;
    e->quit_armed = false;
    assets_play(&app->assets, SFX_PAUSE);
    return;
  }
  /* Not P or E: P pauses by default (the menu, above) and E picks the next
     brush. */
  if (IsKeyPressed(KEY_F5) ||
      input_button_pressed(GAMEPAD_BUTTON_RIGHT_FACE_UP)) {
    playtest(app);
    return;
  }

  /* Cursor: arrow keys, WASD, the d-pad or stick. */
  if (key_repeat(KEY_LEFT) || key_repeat(KEY_A) ||
      (!ctrl && input_pressed(ACTION_LEFT))) {
    move_cursor_by(app, -1, 0);
  }
  if (key_repeat(KEY_RIGHT) || key_repeat(KEY_D) ||
      (!ctrl && input_pressed(ACTION_RIGHT))) {
    move_cursor_by(app, 1, 0);
  }
  if (key_repeat(KEY_UP) || key_repeat(KEY_W) ||
      (!ctrl && input_pressed(ACTION_UP))) {
    move_cursor_by(app, 0, -1);
  }
  if (key_repeat(KEY_DOWN) || (!ctrl && key_repeat(KEY_S)) ||
      (!ctrl && input_pressed(ACTION_DOWN))) {
    move_cursor_by(app, 0, 1);
  }

  /* Brushes: Q and E, the mouse wheel, or the shoulder buttons. */
  int step = 0;
  float wheel = GetMouseWheelMove();
  if (IsKeyPressed(KEY_Q) || wheel > 0 ||
      input_button_pressed(GAMEPAD_BUTTON_LEFT_TRIGGER_1)) {
    step = -1;
  } else if (IsKeyPressed(KEY_E) || wheel < 0 ||
             input_button_pressed(GAMEPAD_BUTTON_RIGHT_TRIGGER_1)) {
    step = 1;
  }
  if (step != 0) {
    int count = brush_count(e);
    e->brush = (e->brush + step + count) % count;
    assets_play(&app->assets, SFX_MOVE);
  }
  /* Tab or Select switches between the map and the back layer. */
  if (IsKeyPressed(KEY_TAB) ||
      input_button_pressed(GAMEPAD_BUTTON_MIDDLE_LEFT)) {
    int brush = e->brush;
    e->on_back = !e->on_back;
    e->brush = e->other_brush < brush_count(e) ? e->other_brush : 0;
    e->other_brush = brush;
    e->stroke = false;
    assets_play(&app->assets, SFX_TOGGLE);
  }
  if (IsKeyPressed(KEY_T)) {
    menu_change(app, ITEM_THEME, 1);
  }

  /* Keyboard and gamepad painting. Alt+Enter toggles fullscreen instead. */
  bool alt = IsKeyDown(KEY_LEFT_ALT) || IsKeyDown(KEY_RIGHT_ALT);
  bool paint_down = IsKeyDown(KEY_SPACE) || (!alt && IsKeyDown(KEY_ENTER)) ||
                    input_button_down(GAMEPAD_BUTTON_RIGHT_FACE_DOWN);
  bool erase_down = IsKeyDown(KEY_X) || IsKeyDown(KEY_DELETE) ||
                    IsKeyDown(KEY_BACKSPACE) ||
                    input_button_down(GAMEPAD_BUTTON_RIGHT_FACE_LEFT);
  if (e->wait_release) {
    e->wait_release = paint_down || erase_down || IsKeyDown(KEY_ENTER);
  } else {
    if (paint_down) {
      paint(app, e->cursor_x, e->cursor_y, current_brush(e).c);
    }
    if (erase_down) {
      paint(app, e->cursor_x, e->cursor_y, ' ');
    }
  }

  /* Mouse: left paints, right erases, middle drags the view. */
  Vector2 d = GetMouseDelta();
  if (IsMouseButtonDown(MOUSE_BUTTON_MIDDLE)) {
    e->cam_x -= d.x / app->scale;
    e->cam_y -= d.y / app->scale;
  }

  if (mouse_on_map(app)) {
    Vector2 w = mouse_world(app);
    int mx = (int)floorf(w.x / T);
    int my = (int)floorf(w.y / T);
    bool inside = mx >= 0 && mx < e->width && my >= 0 && my < e->height;
    if (inside && (d.x != 0 || d.y != 0)) {
      e->cursor_x = mx;
      e->cursor_y = my;
    }
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
      e->painting = true;
    }
    if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) {
      e->erasing = true;
    }
    if (inside && e->painting && IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
      paint(app, mx, my, current_brush(e).c);
    }
    if (inside && e->erasing && IsMouseButtonDown(MOUSE_BUTTON_RIGHT)) {
      paint(app, mx, my, ' ');
    }
  }
  if (!IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
    e->painting = false;
  }
  if (!IsMouseButtonDown(MOUSE_BUTTON_RIGHT)) {
    e->erasing = false;
  }

  /* Letting go of everything that paints ends the stroke. Moving the
     cursor while a key is held keeps painting the same stroke. */
  if (!paint_down && !erase_down && !e->painting && !e->erasing) {
    e->stroke = false;
  }
}

/* The palette in UI units: brush i's square. */
static Rectangle brush_cell(const App *app, int i, int first) {
  float size = 56;
  float gap = 8;
  float x = 24 + (float)(i - first) * (size + gap);
  (void)app;
  return (Rectangle){x, (float)UI_HEIGHT - PALETTE_HEIGHT + 34, size, size};
}

static int palette_first(const App *app) {
  int fit = (int)((ui_width(app) - 48) / 64.0f);
  int first = app->editor.brush - fit / 2;
  int max = brush_count(&app->editor) - fit;
  if (first > max) {
    first = max;
  }
  return first < 0 ? 0 : first;
}

static void update_palette_clicks(App *app) {
  int first = palette_first(app);
  for (int i = first; i < brush_count(&app->editor); i++) {
    Rectangle r = brush_cell(app, i, first);
    if (r.x + r.width > ui_width(app)) {
      break;
    }
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) &&
        CheckCollisionPointRec(ui_mouse(app), r)) {
      app->editor.brush = i;
      assets_play(&app->assets, SFX_MOVE);
    }
  }
}

void editor_update(App *app) {
  Editor *e = &app->editor;
  if (e->recenter) {
    /* The view width is known now: bring the cursor into view. */
    keep_cursor_in_view(app);
    e->recenter = false;
  }
  if (e->menu_open) {
    update_menu(app);
    /* The key that closes the menu is still down next frame. */
    e->wait_release = true;
  } else {
    update_palette_clicks(app);
    update_map(app);
  }
  clamp_camera(app);
  if (e->preview_stale) {
    refresh_preview(e);
  }
}

/* ---- Drawing ---- */

void editor_draw(App *app) {
  Editor *e = &app->editor;
  if (e->preview_stale) {
    refresh_preview(e);
  }

  float vw = view_width(app);
  View view = {floorf(e->cam_x), floorf(e->cam_y), vw, (float)VIEW_HEIGHT};
  float level_h = (float)e->height * T;
  render_background(&app->assets, e->theme, view, level_h);

  Camera2D camera = {.target = {view.x, view.y}, .zoom = 1.0f};
  BeginMode2D(camera);

  /* Outside the map: the side walls and the open top and bottom. */
  Color outside = {20, 14, 30, 120};
  DrawRectangle((int)view.x - 2, (int)view.y, (int)(-view.x + 2), VIEW_HEIGHT,
                outside);
  DrawRectangle(e->width * TILE_SIZE, (int)view.y, (int)vw, VIEW_HEIGHT,
                outside);

  render_world(&app->assets, &e->preview, view, app->settings.skin, app->time);

  /* A faint grid, and the cells the game does not draw. */
  Color line = {255, 255, 255, 28};
  int x0 = (int)floorf(view.x / T);
  int x1 = (int)floorf((view.x + vw) / T) + 1;
  int y0 = (int)floorf(view.y / T);
  int y1 = (int)floorf((view.y + (float)VIEW_HEIGHT) / T) + 1;
  for (int x = x0 < 0 ? 0 : x0; x <= x1 && x <= e->width; x++) {
    DrawLine(x * TILE_SIZE, 0, x * TILE_SIZE, e->height * TILE_SIZE, line);
  }
  for (int y = y0 < 0 ? 0 : y0; y <= y1 && y <= e->height; y++) {
    DrawLine(0, y * TILE_SIZE, e->width * TILE_SIZE, y * TILE_SIZE, line);
  }
  DrawRectangleLines(0, 0, e->width * TILE_SIZE, e->height * TILE_SIZE,
                     (Color){255, 214, 92, 160});

  /* On the back layer the map in front fades, so what is behind shows. */
  if (e->on_back) {
    for (int y = y0 < 0 ? 0 : y0; y < e->height && y <= y1; y++) {
      for (int x = x0 < 0 ? 0 : x0; x < e->width && x <= x1; x++) {
        if (e->cells[y][x] != ' ' && e->cells[y][x] != '.') {
          DrawRectangle(x * TILE_SIZE, y * TILE_SIZE, TILE_SIZE, TILE_SIZE,
                        (Color){20, 14, 30, 130});
        }
      }
    }
  }

  for (int y = y0 < 0 ? 0 : y0; y < e->height && y <= y1; y++) {
    for (int x = x0 < 0 ? 0 : x0; x < e->width && x <= x1; x++) {
      if (e->cells[y][x] == '!') {
        DrawRectangle(x * TILE_SIZE + 5, y * TILE_SIZE + 5, 8, 8,
                      (Color){255, 90, 90, 160});
        DrawText("!", x * TILE_SIZE + 8, y * TILE_SIZE + 4, 10, WHITE);
      }
    }
  }

  /* The cursor, with the brush under it. */
  if (!e->menu_open) {
    float cx = (float)e->cursor_x * T;
    float cy = (float)e->cursor_y * T;
    Brush brush = current_brush(e);
    const Brush *b = &brush;
    if (b->sheet == SHEET_COUNT) {
      render_stamp_icon(&app->assets, e->theme, b->c, cx, cy, T);
    } else if (!e->on_back && render_piece_icon(&app->assets, b->c, cx + T / 2,
                                                cy + T, 1, 140)) {
      /* Drawn. */
    } else if (b->sprite >= 0) {
      int sprite = b->sheet == SHEET_CHARACTERS && b->c == 'P'
                       ? render_skin_sprite(app->settings.skin)
                       : b->sprite;
      float size = (float)assets_tile_size(b->sheet);
      assets_draw(&app->assets, b->sheet, sprite, cx + (T - size) / 2,
                  cy + T - size, false, (Color){255, 255, 255, 140});
    }
    float pulse = 0.6f + 0.4f * sinf(app->time * 6.0f);
    DrawRectangleLinesEx((Rectangle){cx, cy, T, T}, 1,
                         (Color){255, 214, 92, (unsigned char)(255 * pulse)});
  }

  EndMode2D();
}

static void draw_brush_icon(const App *app, const Brush *b, Rectangle r) {
  if (b->sheet == SHEET_COUNT) {
    render_stamp_icon(&app->assets, app->editor.theme, b->c, r.x + 6, r.y + 4,
                      r.width - 12);
    return;
  }
  if (b->sheet == SHEET_CHARACTERS && b->sprite < 0 &&
      render_piece_icon(&app->assets, b->c, r.x + r.width / 2,
                        r.y + (r.height + 36) / 2, 2, 255)) {
    return;
  }
  if (b->sprite < 0) {
    const char *glyph = b->c == ' ' ? "X" : "!";
    ui_text_centered(glyph, r.x + r.width / 2, r.y + 14, 20, UI_INK);
    return;
  }
  float size = (float)assets_tile_size(b->sheet);
  float scale = size > 18 ? 2 : 2;
  int sprite = b->c == 'P' ? render_skin_sprite(app->settings.skin) : b->sprite;
  ui_sprite(&app->assets, b->sheet, sprite, r.x + (r.width - size * scale) / 2,
            r.y + (r.height - size * scale) / 2, scale, WHITE);
}

static void draw_status(App *app) {
  Editor *e = &app->editor;
  float w = ui_width(app);
  DrawRectangle(-2000, -2000, 6000, 2000 + (int)STATUS_HEIGHT,
                (Color){20, 14, 30, 220});

  char text[160];
  snprintf(text, sizeof(text), "%s%s   %s   %dx%d   (%d, %d)   %s", e->title,
           e->dirty ? " *" : "", theme_name(e->theme), e->width, e->height,
           e->cursor_x, e->cursor_y, e->on_back ? "BACK LAYER" : "map");
  ui_text(text, 20, 12, 20, UI_TEXT);

  const char *hint = "Esc menu   F5 playtest   Ctrl+Z undo   Ctrl+S save";
  ui_text(hint, w - 20 - (float)ui_text_width(hint, 20), 12, 20, UI_DIM);
}

static void draw_palette(App *app) {
  Editor *e = &app->editor;
  float w = ui_width(app);
  float top = (float)UI_HEIGHT - PALETTE_HEIGHT;
  DrawRectangle(-2000, (int)top, 6000, (int)PALETTE_HEIGHT + 2000,
                (Color){20, 14, 30, 220});

  Brush brush = current_brush(e);
  char text[96];
  snprintf(text, sizeof(text), "%s  '%c'", brush.name,
           brush.c == ' ' ? '.' : brush.c);
  ui_text(text, 24, top + 8, 20, UI_ACCENT);
  const char *hint = "Tab: map/back layer   Q/E or wheel: brush   Left click: "
                     "paint   Right: erase   Middle: pan";
  ui_text(hint, w - 24 - (float)ui_text_width(hint, 10), top + 14, 10, UI_DIM);

  int first = palette_first(app);
  for (int i = first; i < brush_count(e); i++) {
    Rectangle r = brush_cell(app, i, first);
    if (r.x + r.width > w) {
      break;
    }
    if (i == e->brush) {
      DrawRectangleRec((Rectangle){r.x - 4, r.y - 4, r.width + 8, r.height + 8},
                       UI_ACCENT);
    }
    /* Back-layer brushes sit on the darker squares. */
    ui_panel(&app->assets, r, e->on_back ? UI_SQUARE_DARK : UI_SQUARE);
    Brush b = brush_at(e, i);
    draw_brush_icon(app, &b, r);
  }
}

static void draw_menu(App *app) {
  Editor *e = &app->editor;
  const Assets *a = &app->assets;
  DrawRectangle(-2000, -2000, 6000, 6000, (Color){10, 8, 20, 150});

  Rectangle first = menu_row(app, 0);
  Rectangle last = menu_row(app, ITEM_COUNT - 1);
  ui_panel(a,
           (Rectangle){first.x - 40, first.y - 76, MENU_WIDTH + 80,
                       last.y + last.height - first.y + 110},
           UI_PANEL);
  ui_text_centered("EDITOR", first.x + MENU_WIDTH / 2, first.y - 56, 40,
                   UI_TEXT);

  for (int i = 0; i < ITEM_COUNT; i++) {
    Rectangle r = menu_row(app, i);
    bool selected = i == e->menu_cursor;
    char label[96];
    char value[64] = "";
    switch (i) {
    case ITEM_RESUME:
      snprintf(label, sizeof(label), "Keep editing");
      break;
    case ITEM_PLAYTEST:
      snprintf(label, sizeof(label), "Playtest");
      break;
    case ITEM_SAVE:
      snprintf(label, sizeof(label), "%s", e->dirty ? "Save" : "Saved");
      break;
    case ITEM_TITLE:
      snprintf(label, sizeof(label), "Title");
      snprintf(value, sizeof(value), "%s%s", e->title,
               e->naming && fmodf(app->time, 1.0f) < 0.5f ? "_" : "");
      break;
    case ITEM_THEME:
      snprintf(label, sizeof(label), "Theme");
      snprintf(value, sizeof(value), "< %s >", theme_name(e->theme));
      break;
    case ITEM_WIDTH:
      snprintf(label, sizeof(label), "Width");
      snprintf(value, sizeof(value), "< %d >", e->width);
      break;
    case ITEM_HEIGHT:
      snprintf(label, sizeof(label), "Height");
      snprintf(value, sizeof(value), "< %d >", e->height);
      break;
    default:
      snprintf(label, sizeof(label), "%s",
               e->quit_armed ? "Quit without saving" : "Quit editor");
      break;
    }

    ui_button(app, value[0] != '\0' ? "" : label, r, selected);
    if (value[0] != '\0') {
      Color ink = selected ? UI_INK : UI_TEXT;
      float ty = r.y + (r.height - 4 - 20) / 2;
      ui_text(label, r.x + 24, ty, 20, ink);
      ui_text(value, r.x + r.width - 24 - (float)ui_text_width(value, 20), ty,
              20, ink);
    }
  }

  if (e->naming) {
    ui_text_centered("Type a title: Enter keeps it, Esc cancels",
                     first.x + MENU_WIDTH / 2, last.y + last.height + 14, 20,
                     UI_ACCENT);
  }
}

void editor_draw_ui(App *app) {
  draw_status(app);
  draw_palette(app);
  if (app->editor.menu_open) {
    draw_menu(app);
  }
}
