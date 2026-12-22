#include "app.h"
#include "editor_screen.h"
#include "input.h"
#include "levels.h"
#include "menus.h"
#include "play.h"
#include "progress.h"
#include "settings.h"
#include "textfile.h"
#include "ui.h"
#include "web.h"

#include <ctype.h>
#include <inttypes.h>
#include <math.h>
#include <raylib.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef PLATFORMER_CAPTURE
#include "capture.h"
#endif

#if WEB_BUILD
#include <emscripten.h>
#endif

enum {
  WINDOW_WIDTH = 1280,
  WINDOW_HEIGHT = 720,
  MIN_WIDTH = 640,
  MIN_HEIGHT = 360,
  PROGRESS_TEXT_MAX = PROGRESS_MAX * 64,
};

static const float MESSAGE_DURATION = 2.5f;

/* The program's state is large (two whole games), so it lives here rather
   than on the stack. */
static App app;

void app_message(App *a, const char *text) {
  snprintf(a->message, sizeof(a->message), "%s", text);
  a->message_time = MESSAGE_DURATION;
}

static void data_dir(char *out, size_t size) {
#if WEB_BUILD
  /* Mounted over the browser's storage by web_init. */
  snprintf(out, size, "/platformer");
#elif defined(_WIN32)
  const char *base = getenv("APPDATA");
  snprintf(out, size, "%s\\platformer", base != NULL ? base : ".");
#else
  const char *xdg = getenv("XDG_DATA_HOME");
  const char *home = getenv("HOME");

  if (xdg != NULL && xdg[0] != '\0') {
    snprintf(out, size, "%s/platformer", xdg);
  } else {
#if defined(__APPLE__)
    snprintf(out, size, "%s/Library/Application Support/platformer",
             home != NULL ? home : ".");
#else
    snprintf(out, size, "%s/.local/share/platformer",
             home != NULL ? home : ".");
#endif
  }
#endif
}

#if defined(_WIN32)
static const char SEP[] = "\\";
#else
static const char SEP[] = "/";
#endif

static void make_paths(App *a) {
  char dir[PATH_MAX_LEN - 32];
  data_dir(dir, sizeof(dir));
  snprintf(a->settings_path, sizeof(a->settings_path), "%s%ssettings.txt", dir,
           SEP);
  snprintf(a->progress_path, sizeof(a->progress_path), "%s%sprogress.txt", dir,
           SEP);
  snprintf(a->levels_dir, sizeof(a->levels_dir), "%s%slevels", dir, SEP);
  snprintf(a->ghosts_dir, sizeof(a->ghosts_dir), "%s%sghosts", dir, SEP);
}

static void make_data_dir(void) {
  char dir[PATH_MAX_LEN];
  data_dir(dir, sizeof(dir));
  MakeDirectory(dir);
}

void app_save_settings(App *a) {
  char text[2048];
  if (a->settings_path[0] == '\0') {
    return;
  }
  make_data_dir();
  if (!settings_format(&a->settings, text, sizeof(text)) ||
      !textfile_write(a->settings_path, text)) {
    app_message(a, "Could not save settings");
  }
  web_persist();
}

void app_apply_settings(App *a) {
  a->assets.volume = (float)a->settings.volume / (float)SETTINGS_VOLUME_MAX;
  input_set_bindings(&a->settings);
#if WEB_BUILD
  if (a->settings.fullscreen != web_is_fullscreen()) {
    web_set_fullscreen(a->settings.fullscreen);
  }
#else
  if (a->settings.fullscreen != IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE)) {
    ToggleBorderlessWindowed();
  }
#endif
}

/* ---- Custom levels ---- */

static void set_custom(App *a, char *text, const char *path) {
  free(a->custom_text);
  a->custom_text = text;
  snprintf(a->custom_path, sizeof(a->custom_path), "%s",
           path != NULL ? path : "");
}

static char *copy_text(const char *text) {
  size_t len = strlen(text);
  char *copy = malloc(len + 1);
  if (copy != NULL) {
    memcpy(copy, text, len + 1);
  }
  return copy;
}

bool app_play_text(App *a, const char *text, const char *path) {
  static Level check;
  const char *err = "not a level";
  if (text == NULL || !level_parse(&check, text, &err)) {
    char message[96];
    snprintf(message, sizeof(message), "Not a level: %s", err);
    app_message(a, message);
    assets_play(&a->assets, SFX_ERROR);
    return false;
  }

  char *copy = copy_text(text);
  if (copy == NULL) {
    return false;
  }
  set_custom(a, copy, path);
  return play_start(a, -1);
}

/* Whether path is inside the levels folder. */
static bool in_levels_dir(const App *a, const char *path) {
  size_t n = strlen(a->levels_dir);
  return n > 0 && strncmp(path, a->levels_dir, n) == 0 &&
         (path[n] == '/' || path[n] == '\\' || path[n] == '\0');
}

bool app_write_level(App *a, const char *path, const char *text) {
  if (in_levels_dir(a, path)) {
    make_data_dir();
    MakeDirectory(a->levels_dir);
  }
  if (!textfile_write(path, text)) {
    app_message(a, "Could not save the level");
    return false;
  }
  web_persist();
  return true;
}

bool app_save_new_level(App *a, const char *text, const char *title, char *out,
                        int size) {
  if (a->levels_dir[0] == '\0') {
    app_message(a, "Levels cannot be saved here");
    return false;
  }

  /* A file name from the title: lower case letters, digits and dashes. */
  char slug[LEVEL_TITLE_MAX];
  int n = 0;
  for (const char *c = title; *c != '\0' && n < (int)sizeof(slug) - 1; c++) {
    if (isalnum((unsigned char)*c)) {
      slug[n++] = (char)tolower((unsigned char)*c);
    } else if (n > 0 && slug[n - 1] != '-') {
      slug[n++] = '-';
    }
  }
  while (n > 0 && slug[n - 1] == '-') {
    n--;
  }
  slug[n] = '\0';
  if (n == 0) {
    snprintf(slug, sizeof(slug), "level");
  }

  for (int i = 1; i < 1000; i++) {
    if (i == 1) {
      snprintf(out, (size_t)size, "%s%s%s.txt", a->levels_dir, SEP, slug);
    } else {
      snprintf(out, (size_t)size, "%s%s%s-%d.txt", a->levels_dir, SEP, slug, i);
    }
    if (!FileExists(out)) {
      return app_write_level(a, out, text);
    }
  }

  app_message(a, "Could not name the level file");
  return false;
}

/* Looks in the levels folder for a file holding text, ignoring line
   endings, and writes its path to out. */
static bool find_saved_level(const App *a, const char *text, char *out,
                             int size) {
  if (a->levels_dir[0] == '\0' || !DirectoryExists(a->levels_dir)) {
    return false;
  }

  uint64_t key = progress_key(text);
  bool found = false;
  FilePathList files = LoadDirectoryFilesEx(a->levels_dir, ".txt", false);
  for (unsigned i = 0; i < files.count && !found; i++) {
    char *saved = textfile_read(files.paths[i], TEXTFILE_MAX);
    if (saved != NULL && progress_key(saved) == key) {
      snprintf(out, (size_t)size, "%s", files.paths[i]);
      found = true;
    }
    free(saved);
  }
  UnloadDirectoryFiles(files);
  return found;
}

/* Keeps a level that came from outside under My levels, unless it is
   already there. Writes the path it is kept at to out and returns true,
   saying which in a message, or returns false if it could not be kept. */
static bool keep_level(App *a, const char *text, const char *title, char *out,
                       int size, const char *added) {
  if (find_saved_level(a, text, out, size)) {
    app_message(a, "Already in My levels");
    return true;
  }
  if (app_save_new_level(a, text, title, out, size)) {
    app_message(a, added);
    return true;
  }
  return false;
}

bool app_play_file(App *a, const char *path) {
  char *text = textfile_read(path, TEXTFILE_MAX);
  if (text == NULL) {
    app_message(a, "Could not read that file");
    assets_play(&a->assets, SFX_ERROR);
    return false;
  }

  static Level check;
  const char *err = "not a level";
  if (!level_parse(&check, text, &err)) {
    char message[96];
    snprintf(message, sizeof(message), "Not a level: %s", err);
    app_message(a, message);
    assets_play(&a->assets, SFX_ERROR);
    free(text);
    return false;
  }

  /* Keep a copy in the levels folder, so it shows up under My levels. */
  char saved[PATH_MAX_LEN];
  const char *where = path;
  if (!in_levels_dir(a, path) && a->levels_dir[0] != '\0' &&
      keep_level(a, text, check.title, saved, sizeof(saved),
                 "Added to My levels")) {
    where = saved;
  }

  set_custom(a, text, where);
  return play_start(a, -1);
}

static int compare_paths(const void *x, const void *y) {
  return strcmp(*(char *const *)x, *(char *const *)y);
}

void app_scan_custom(App *a) {
  a->custom_count = 0;
  if (a->levels_dir[0] == '\0' || !DirectoryExists(a->levels_dir)) {
    return;
  }

  FilePathList files = LoadDirectoryFilesEx(a->levels_dir, ".txt", false);
  /* Sorted before any are left out, so which ones show does not depend on
     the order the system lists them in. */
  qsort(files.paths, files.count, sizeof(files.paths[0]), compare_paths);
  if (files.count > LEVELS_MAX) {
    app_message(a, "Too many levels: only the first ones are shown");
  }
  static Level level;
  for (unsigned i = 0; i < files.count && a->custom_count < LEVELS_MAX; i++) {
    CustomLevel *c = &a->custom_levels[a->custom_count];
    snprintf(c->path, sizeof(c->path), "%s", files.paths[i]);
    char *text = textfile_read(c->path, TEXTFILE_MAX);
    if (text != NULL && level_parse(&level, text, NULL)) {
      snprintf(c->title, sizeof(c->title), "%s", level.title);
    } else {
      snprintf(c->title, sizeof(c->title), "%s (broken)",
               GetFileNameWithoutExt(c->path));
    }
    free(text);
    a->custom_count++;
  }
  UnloadDirectoryFiles(files);

  /* Files may have gone since the list was last shown. */
  if (a->custom_cursor > a->custom_count) {
    a->custom_cursor = a->custom_count;
  }
}

/* ---- Ghosts ---- */

static void ghost_path(const App *a, char *out, int size) {
  snprintf(out, (size_t)size, "%s%s%016" PRIx64 ".txt", a->ghosts_dir, SEP,
           app_level_key(a));
}

void app_load_ghost(App *a) {
  ghost_clear(&a->ghost_best);
  if (a->ghosts_dir[0] == '\0' || app_level_text(a) == NULL) {
    return;
  }

  char path[PATH_MAX_LEN + 32];
  ghost_path(a, path, sizeof(path));
  char *text = textfile_read(path, GHOST_TEXT_MAX);
  if (text != NULL) {
    ghost_parse(&a->ghost_best, text);
  }
  free(text);
}

void app_save_ghost(App *a) {
  if (a->ghosts_dir[0] == '\0') {
    return;
  }

  static char text[GHOST_TEXT_MAX];
  char path[PATH_MAX_LEN + 32];
  ghost_path(a, path, sizeof(path));
  make_data_dir();
  MakeDirectory(a->ghosts_dir);
  if (!ghost_format(&a->ghost_run, text, sizeof(text)) ||
      !textfile_write(path, text)) {
    app_message(a, "Could not save the ghost");
    return;
  }
  web_persist();
  a->ghost_best = a->ghost_run;
}

void app_reset_progress(App *a) {
  progress_clear();
  app_save_progress(a);
  ghost_clear(&a->ghost_best);

  if (a->ghosts_dir[0] != '\0' && DirectoryExists(a->ghosts_dir)) {
    FilePathList files = LoadDirectoryFilesEx(a->ghosts_dir, ".txt", false);
    for (unsigned i = 0; i < files.count; i++) {
      remove(files.paths[i]);
    }
    UnloadDirectoryFiles(files);
    web_persist();
  }
  app_message(a, "Progress reset");
}

const char *app_level_text(const App *a) {
  return a->level_index >= 0 ? levels_get(a->level_index) : a->custom_text;
}

uint64_t app_level_key(const App *a) {
  return a->level_index >= 0 ? levels_key(a->level_index)
                             : progress_key(a->custom_text);
}

bool app_level_unlocked(const App *a, int index) {
  (void)a;
  if (levels_is_bonus(index)) {
    const ProgressRecord *record =
        progress_find(levels_key(levels_secret_source(index)));
    return record != NULL && record->secret;
  }

  /* Otherwise the level before it, not counting bonus levels, has to be
     finished. */
  int before = index - 1;
  while (before >= 0 && levels_is_bonus(before)) {
    before--;
  }
  return before < 0 || progress_find(levels_key(before)) != NULL;
}

int app_record_run(App *a) {
  ProgressRun run = {
      .time_ms = (int)lroundf(a->game.time * 1000.0f),
      .score = a->game.score,
      .gems = a->game.gems,
      .deaths = a->game.deaths,
      .coins = a->game.coins,
      .secret = a->game.secret_exit,
  };
  int better = progress_record(app_level_key(a), &run);
  if (better < 0) {
    app_message(a, "Too many levels to remember");
    return 0;
  }

  /* The finish count changes on every run, so always save. */
  app_save_progress(a);
  return better;
}

void app_save_progress(App *a) {
  if (a->progress_path[0] == '\0') {
    return;
  }

  static char out[PROGRESS_TEXT_MAX];
  make_data_dir();
  if (!progress_format(out, sizeof(out)) ||
      !textfile_write(a->progress_path, out)) {
    app_message(a, "Could not save your progress");
  }
  web_persist();
}

static void load_saved(App *a) {
  char *text = textfile_read(a->settings_path, 64 * 1024);
  a->settings = text != NULL ? settings_parse(text) : settings_default();
  free(text);

  text = textfile_read(a->progress_path, PROGRESS_TEXT_MAX);
  if (text != NULL && !progress_parse(text)) {
    /* The next save would overwrite it, losing progress a newer version or
       a repair might still read: keep a copy. */
    char backup[PATH_MAX_LEN + 8];
    snprintf(backup, sizeof(backup), "%s.bak", a->progress_path);
    bool kept = textfile_write(backup, text);
    fprintf(stderr,
            "platformer: %s is not a progress file this version can read%s%s\n",
            a->progress_path, kept ? "; kept a copy as " : "",
            kept ? backup : "");
  }
  free(text);
}

/* Fits the canvas to the window: 270 pixels tall, as wide as the window's
   shape allows. */
static void layout_canvas(App *a) {
  float w = (float)GetScreenWidth();
  float h = (float)GetScreenHeight();
  float scale = h / (float)VIEW_HEIGHT;
  int view_width = (int)lroundf(w / scale);

  if (view_width < VIEW_MIN_WIDTH) {
    view_width = VIEW_MIN_WIDTH;
  } else if (view_width > VIEW_MAX_WIDTH) {
    view_width = VIEW_MAX_WIDTH;
  }
  scale = fminf(h / (float)VIEW_HEIGHT, w / (float)view_width);

  if (view_width != a->view_width || a->canvas.id == 0) {
    if (a->canvas.id != 0) {
      UnloadRenderTexture(a->canvas);
    }
    a->canvas = LoadRenderTexture(view_width, VIEW_HEIGHT);
    SetTextureFilter(a->canvas.texture, TEXTURE_FILTER_POINT);
    a->view_width = view_width;
  }

  a->scale = scale;
  a->offset = (Vector2){floorf((w - (float)view_width * scale) / 2),
                        floorf((h - (float)VIEW_HEIGHT * scale) / 2)};
}

static void draw_message(App *a) {
  if (a->message_time <= 0) {
    return;
  }

  float alpha = fminf(1.0f, a->message_time / 0.4f);
  float w = (float)ui_text_width(a->message, 20) + 64;
  Rectangle r = {floorf((ui_width(a) - w) / 2), UI_HEIGHT - 150, w, 60};
  ui_panel(&a->assets, r, UI_PANEL);
  ui_text(a->message, r.x + 32, r.y + 20, 20,
          (Color){255, 255, 255, (unsigned char)(255.0f * alpha)});
}

/* A level file dropped on the window plays, and is kept under My levels.
   Ctrl+V on a menu plays a level from the clipboard. */
static void handle_drops(App *a) {
  if (IsFileDropped()) {
    FilePathList files = LoadDroppedFiles();
    /* Not while editing or playtesting, which would lose the editor's work. */
    bool editing = a->screen == SCREEN_EDITOR ||
                   (a->screen == SCREEN_PLAY && a->from_editor);
    if (files.count > 0 && !editing) {
      app_play_file(a, files.paths[0]);
    }
    UnloadDroppedFiles(files);
  }

  bool menu = a->screen != SCREEN_PLAY && a->screen != SCREEN_EDITOR;
#if WEB_BUILD
  /* The browser hands over pasted text through an event, a frame or so
     after the keys. */
  char *pasted = web_take_paste();
  bool paste = pasted != NULL && menu;
  const char *text = pasted;
#else
  bool ctrl = IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL) ||
              IsKeyDown(KEY_LEFT_SUPER) || IsKeyDown(KEY_RIGHT_SUPER);
  bool paste = ctrl && IsKeyPressed(KEY_V) && menu;
  const char *text = paste ? GetClipboardText() : NULL;
#endif
  if (paste) {
    static Level check;
    if (text == NULL || !level_parse(&check, text, NULL)) {
      app_message(a, "The clipboard does not hold a level");
      assets_play(&a->assets, SFX_ERROR);
    } else {
      char saved[PATH_MAX_LEN];
      bool kept = keep_level(a, text, check.title, saved, sizeof(saved),
                             "Pasted level added to My levels");
      app_play_text(a, text, kept ? saved : NULL);
    }
  }
#if WEB_BUILD
  free(pasted);
#endif
}

/* Whether there is unsaved work in the editor, which closing would lose. */
static bool unsaved_work(const App *a) {
  bool editing = a->screen == SCREEN_EDITOR ||
                 (a->screen == SCREEN_PLAY && a->from_editor);
  return editing && a->editor.dirty;
}

/* Whether a level is being played with nothing over it, which is when the
   touch controls show and work. Menus and overlays are tapped instead. */
static bool touch_playing(const App *a) {
  return a->screen == SCREEN_PLAY && a->play.overlay == OVERLAY_NONE;
}

static void frame(App *a, bool capturing) {
  (void)capturing;
  layout_canvas(a);
  input_enable_touch(touch_playing(a));
  input_update(a->dt);
  ui_track_press(a);
  assets_update_music(&a->assets, a->settings.music);
  a->time += a->dt;
  a->message_time -= a->dt;
  a->close_armed -= a->dt;

  if (IsKeyPressed(KEY_F11) ||
      (IsKeyPressed(KEY_ENTER) &&
       (IsKeyDown(KEY_LEFT_ALT) || IsKeyDown(KEY_RIGHT_ALT)))) {
    a->settings.fullscreen = !a->settings.fullscreen;
    app_apply_settings(a);
    app_save_settings(a);
  }

  handle_drops(a);

#ifndef PLATFORMER_CAPTURE
  /* Not in capture builds, whose scripts play on whatever has focus. */
  bool focused = IsWindowFocused();
  a->focus_lost = a->focused && !focused;
  a->focused = focused;
#endif

  if (a->screen == SCREEN_PLAY) {
    play_update(a);
  } else if (a->screen == SCREEN_EDITOR) {
    editor_update(a);
  } else {
    menus_update(a);
  }

  BeginTextureMode(a->canvas);
  ClearBackground((Color){222, 244, 246, 255});
  if (a->screen == SCREEN_PLAY) {
    play_draw(a);
  } else if (a->screen == SCREEN_EDITOR) {
    editor_draw(a);
  } else {
    menus_draw(a);
  }
  EndTextureMode();

  BeginDrawing();
  ClearBackground(BLACK);
  Texture2D canvas = a->canvas.texture;
  DrawTexturePro(
      canvas, (Rectangle){0, 0, (float)canvas.width, -(float)canvas.height},
      (Rectangle){a->offset.x, a->offset.y, (float)canvas.width * a->scale,
                  (float)canvas.height * a->scale},
      (Vector2){0, 0}, 0, WHITE);

  ui_begin(a);
  if (a->screen == SCREEN_PLAY) {
    play_draw_ui(a);
  } else if (a->screen == SCREEN_EDITOR) {
    editor_draw_ui(a);
  } else {
    menus_draw_ui(a);
  }
  draw_message(a);
  ui_end();
  if (touch_playing(a) && input_touch_shown()) {
    ui_touch_controls();
  }
  ui_begin(a);
  if (a->screen != SCREEN_PLAY || a->play.overlay != OVERLAY_NONE) {
#ifdef PLATFORMER_CAPTURE
    ui_cursor(a, capturing ? capture_cursor() : IsCursorOnScreen());
#elif WEB_BUILD
    ui_cursor(a, web_cursor_on_page());
#else
    ui_cursor(a, IsCursorOnScreen());
#endif
  }
  ui_end();
#ifdef PLATFORMER_CAPTURE
  if (capturing) {
    capture_frame();
  }
#endif
  EndDrawing();
}

#if !WEB_BUILD
static const float CLOSE_ARMED_TIME = 4.0f;

/* Whether the window may close. With unsaved work in the editor, the first
   request only warns; another within a few seconds closes. */
static bool may_close(App *a) {
  if (!unsaved_work(a) || a->close_armed > 0) {
    return true;
  }

  a->close_armed = CLOSE_ARMED_TIME;
  app_message(a, "Unsaved level: close again to quit without saving");
  assets_play(&a->assets, SFX_ERROR);
  return false;
}
#else
/* raylib fits the canvas to the browser window without telling Emscripten's
   GLFW, which goes on scaling mouse positions by the window size it last
   knew: the size the game opened with. Passing every new size on keeps the
   mouse under the pointer. */
static void sync_window_size(void) {
  static int synced_w = 0;
  static int synced_h = 0;
  int w = GetScreenWidth();
  int h = GetScreenHeight();

  if (w != synced_w || h != synced_h) {
    SetWindowSize(w, h);
    synced_w = w;
    synced_h = h;
  }
}

/* One frame of the browser build, which waits for the saved files to load
   from the browser's storage before it starts. */
static void web_frame(void *arg) {
  static bool started = false;
  static bool was_fullscreen = false;
  static bool was_unsaved = false;
  static bool was_typing = false;
  App *a = arg;

  sync_window_size();

  if (!started) {
    if (!web_storage_is_ready()) {
      BeginDrawing();
      ClearBackground(BLACK);
      EndDrawing();
      return;
    }

    load_saved(a);
    /* A page may only go fullscreen when the player asks. */
    a->settings.fullscreen = false;
    app_apply_settings(a);
    started = true;
  }

  /* Escape leaves fullscreen without the game seeing it. */
  bool fullscreen = web_is_fullscreen();
  if (was_fullscreen && !fullscreen && a->settings.fullscreen) {
    a->settings.fullscreen = false;
  }
  was_fullscreen = fullscreen;
  /* Nor does the setting stay on when the browser says no. */
  if (web_fullscreen_refused()) {
    a->settings.fullscreen = false;
  }

  bool typing = a->screen == SCREEN_EDITOR && a->editor.naming;
  if (typing != was_typing) {
    web_set_typing(typing);
    was_typing = typing;
  }

  bool unsaved = unsaved_work(a);
  if (unsaved != was_unsaved) {
    web_set_unsaved(unsaved);
    was_unsaved = unsaved;
  }

  a->dt = fminf(GetFrameTime(), 0.1f);
  frame(a, false);
}
#endif

static void usage(void) {
  fprintf(stderr, "usage: platformer [LEVEL_NUMBER | LEVEL_FILE]\n");
#ifdef PLATFORMER_CAPTURE
  fprintf(stderr, "       platformer [LEVEL] --capture SCRIPT\n");
#endif
}

typedef struct {
  int level;
  const char *level_file;
  const char *capture;
} Options;

static bool parse_args(int argc, char **argv, Options *o) {
  *o = (Options){.level = -1};

  for (int i = 1; i < argc; i++) {
    const char *arg = argv[i];
#ifdef PLATFORMER_CAPTURE
    if (strcmp(arg, "--capture") == 0 && i + 1 < argc) {
      o->capture = argv[++i];
      continue;
    }
#endif
    if (arg[0] != '-' && o->level < 0 && o->level_file == NULL) {
      char *end;
      long n = strtol(arg, &end, 10);
      if (*end == '\0') {
        if (n < 1 || n > levels_count()) {
          fprintf(stderr, "platformer: there are levels 1 to %d\n",
                  levels_count());
          return false;
        }
        o->level = (int)n - 1;
      } else {
        o->level_file = arg;
      }
    } else {
      return false;
    }
  }

  return true;
}

#ifdef PLATFORMER_CAPTURE
/* Commands for capture scripts that need the game:
     finish LEVEL SECONDS SCORE GEMS [secret]
                                       record a finished run (not saved),
                                       by the secret exit if asked
     screen menu|levels|settings|controls|custom|editor
                                       switch screen
     overlay pause|complete|gameover|lives
                                       show a play overlay, or give the
                                       player lives, for checking layouts */
static bool capture_command(const char *command, const char *args) {
  if (strcmp(command, "finish") == 0) {
    int level;
    float seconds;
    int score;
    unsigned gems;
    char secret[16] = "";
    if (sscanf(args, "%d %f %d %u %15s", &level, &seconds, &score, &gems,
               secret) < 4 ||
        levels_get(level - 1) == NULL) {
      return false;
    }
    ProgressRun run = {(int)lroundf(seconds * 1000.0f), score, gems, 0, 0,
                       strcmp(secret, "secret") == 0};
    progress_record(levels_key(level - 1), &run);
    return true;
  }

  if (strcmp(command, "overlay") == 0) {
    app.play.overlay = strcmp(args, "pause") == 0      ? OVERLAY_PAUSE
                       : strcmp(args, "complete") == 0 ? OVERLAY_COMPLETE
                       : strcmp(args, "gameover") == 0 ? OVERLAY_GAME_OVER
                                                       : OVERLAY_NONE;
    if (strcmp(args, "lives") == 0) {
      game_set_lives(&app.game, SETTINGS_LIVES);
    }
    return true;
  }

  if (strcmp(command, "screen") == 0) {
    if (strcmp(args, "levels") == 0) {
      app.screen = SCREEN_LEVELS;
    } else if (strcmp(args, "settings") == 0) {
      app.screen = SCREEN_SETTINGS;
    } else if (strcmp(args, "controls") == 0) {
      app.screen = SCREEN_CONTROLS;
    } else if (strcmp(args, "custom") == 0) {
      app_scan_custom(&app);
      app.screen = SCREEN_CUSTOM;
    } else if (strcmp(args, "editor") == 0) {
      editor_open_new(&app);
    } else {
      app.screen = SCREEN_MENU;
    }
    return true;
  }

  return false;
}
#endif

int main(int argc, char **argv) {
  Options options;
  if (!parse_args(argc, argv, &options)) {
    usage();
    return EXIT_FAILURE;
  }

  if (options.level_file != NULL) {
    app.custom_text = textfile_read(options.level_file, TEXTFILE_MAX);
    Level check;
    const char *err = "could not read the file";
    if (app.custom_text == NULL ||
        !level_parse(&check, app.custom_text, &err)) {
      fprintf(stderr, "platformer: %s: %s\n", options.level_file, err);
      return EXIT_FAILURE;
    }
    snprintf(app.custom_path, sizeof(app.custom_path), "%s",
             options.level_file);
  }

  /* Recordings start from a fresh game and save nothing. */
  if (options.capture == NULL) {
    make_paths(&app);
#if WEB_BUILD
    /* The saved files load from the browser's storage once the game runs;
       see web_frame. */
    app.settings = settings_default();
#else
    load_saved(&app);
#endif
  } else {
    app.settings = settings_default();
  }

  SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT);
  SetTraceLogLevel(LOG_WARNING);
  InitWindow(WINDOW_WIDTH, WINDOW_HEIGHT, "Platformer");
  /* In the browser the canvas fills the page, and raylib would keep it at
     least this size, so on a phone it would run off the screen. The game
     fits any size, with bars at the sides or top and bottom. */
#if !WEB_BUILD
  SetWindowMinSize(MIN_WIDTH, MIN_HEIGHT);
#endif
  SetExitKey(KEY_NULL);
  /* The game draws its own cursor. In the browser, HideCursor locks the
     pointer and freezes the mouse position, so the page hides it instead. */
#if !WEB_BUILD
  HideCursor();
#endif
#if !WEB_BUILD
  /* In the browser, frames follow the display's own rate. */
  SetTargetFPS(GetMonitorRefreshRate(GetCurrentMonitor()) > 0
                   ? GetMonitorRefreshRate(GetCurrentMonitor())
                   : 60);
#endif

  assets_load(&app.assets);
  app_apply_settings(&app);
  menus_init(&app);
  app.screen = SCREEN_MENU;

  if (options.level_file != NULL) {
    play_start(&app, -1);
  } else if (options.level >= 0) {
    play_start(&app, options.level);
  }

#ifdef PLATFORMER_CAPTURE
  if (options.capture != NULL &&
      !capture_start(options.capture, capture_command)) {
    return EXIT_FAILURE;
  }
#endif

#if WEB_BUILD
  /* The browser runs the frames; main returns, and the game keeps going. */
  web_init();
  emscripten_set_main_loop_arg(web_frame, &app, 0, true);
  return EXIT_SUCCESS;
#else
  /* raylib clears the close request every frame, so one that is refused
     is simply forgotten. */
  while (!app.quit && !(WindowShouldClose() && may_close(&app))) {
    app.dt = fminf(GetFrameTime(), 0.1f);
#ifdef PLATFORMER_CAPTURE
    if (options.capture != NULL && !capture_step(&app.dt)) {
      break;
    }
#endif
    frame(&app, options.capture != NULL);
  }

  UnloadRenderTexture(app.canvas);
  assets_unload(&app.assets);
  CloseWindow();
  free(app.custom_text);
  return EXIT_SUCCESS;
#endif
}
