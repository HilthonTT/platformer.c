#include "app.h"
#include "input.h"
#include "levels.h"
#include "menus.h"
#include "play.h"
#include "progress.h"
#include "settings.h"
#include "textfile.h"
#include "ui.h"

#include <inttypes.h>
#include <math.h>
#include <raylib.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef PLATFORMER_CAPTURE
#include "capture.h"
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
#if defined(_WIN32)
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

static void make_paths(App *a) {
  char dir[PATH_MAX_LEN - 32];
  data_dir(dir, sizeof(dir));
#if defined(_WIN32)
  const char *sep = "\\";
#else
  const char *sep = "/";
#endif
  snprintf(a->settings_path, sizeof(a->settings_path), "%s%ssettings.txt", dir,
           sep);
  snprintf(a->progress_path, sizeof(a->progress_path), "%s%sprogress.txt", dir,
           sep);
  snprintf(a->ghosts_dir, sizeof(a->ghosts_dir), "%s%sghosts", dir, sep);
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
}

void app_apply_settings(App *a) {
  a->assets.volume = (float)a->settings.volume / (float)SETTINGS_VOLUME_MAX;
  input_set_bindings(&a->settings);
  if (a->settings.fullscreen != IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE)) {
    ToggleBorderlessWindowed();
  }
}

const char *app_level_text(const App *a) {
  return a->level_index >= 0 ? levels_get(a->level_index) : a->custom_text;
}

bool app_level_unlocked(const App *a, int index) {
  (void)a;
  return index == 0 ||
         progress_find(progress_key(levels_get(index - 1))) != NULL;
}

int app_record_run(App *a) {
  const char *text = app_level_text(a);
  ProgressRun run = {
      .time_ms = (int)lroundf(a->game.time * 1000.0f),
      .score = a->game.score,
      .gems = a->game.gems,
      .deaths = a->game.deaths,
      .coins = a->game.coins,
  };
  int better = progress_record(progress_key(text), &run);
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
}

/* ---- Ghosts ---- */

static void ghost_path(const App *a, char *out, int size) {
#if defined(_WIN32)
  const char *sep = "\\";
#else
  const char *sep = "/";
#endif
  snprintf(out, (size_t)size, "%s%s%016" PRIx64 ".txt", a->ghosts_dir, sep,
           progress_key(app_level_text(a)));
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
  }
  app_message(a, "Progress reset");
}

static void load_saved(App *a) {
  char *text = textfile_read(a->settings_path, 64 * 1024);
  a->settings = text != NULL ? settings_parse(text) : settings_default();
  free(text);

  text = textfile_read(a->progress_path, PROGRESS_TEXT_MAX);
  if (text != NULL && !progress_parse(text)) {
    fprintf(stderr,
            "platformer: %s is not a progress file this version can read\n",
            a->progress_path);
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

static void frame(App *a, bool capturing) {
  (void)capturing;
  layout_canvas(a);
  input_update(a->dt);
  a->time += a->dt;
  a->message_time -= a->dt;

  if (IsKeyPressed(KEY_F11) ||
      (IsKeyPressed(KEY_ENTER) &&
       (IsKeyDown(KEY_LEFT_ALT) || IsKeyDown(KEY_RIGHT_ALT)))) {
    a->settings.fullscreen = !a->settings.fullscreen;
    app_apply_settings(a);
    app_save_settings(a);
  }

  if (a->screen == SCREEN_PLAY) {
    play_update(a);
  } else {
    menus_update(a);
  }

  BeginTextureMode(a->canvas);
  ClearBackground((Color){222, 244, 246, 255});
  if (a->screen == SCREEN_PLAY) {
    play_draw(a);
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
  } else {
    menus_draw_ui(a);
  }
  draw_message(a);
  if (a->screen != SCREEN_PLAY || a->play.overlay != OVERLAY_NONE) {
#ifdef PLATFORMER_CAPTURE
    ui_cursor(a, capturing ? capture_cursor() : IsCursorOnScreen());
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
     finish LEVEL SECONDS SCORE GEMS   record a finished run (not saved)
     screen menu|levels|settings|controls
                                       switch menu screen
     overlay pause|complete|gameover|lives
                                       show a play overlay, or give the
                                       player lives, for checking layouts */
static bool capture_command(const char *command, const char *args) {
  if (strcmp(command, "finish") == 0) {
    int level;
    float seconds;
    int score;
    unsigned gems;
    if (sscanf(args, "%d %f %d %u", &level, &seconds, &score, &gems) != 4 ||
        levels_get(level - 1) == NULL) {
      return false;
    }
    ProgressRun run = {(int)lroundf(seconds * 1000.0f), score, gems, 0, 0};
    progress_record(progress_key(levels_get(level - 1)), &run);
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
  }

  /* Recordings start from a fresh game and save nothing. */
  if (options.capture == NULL) {
    make_paths(&app);
    load_saved(&app);
  } else {
    app.settings = settings_default();
  }

  SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT);
  SetTraceLogLevel(LOG_WARNING);
  InitWindow(WINDOW_WIDTH, WINDOW_HEIGHT, "Platformer");
  SetWindowMinSize(MIN_WIDTH, MIN_HEIGHT);
  SetExitKey(KEY_NULL);
  HideCursor();
  SetTargetFPS(GetMonitorRefreshRate(GetCurrentMonitor()) > 0
                   ? GetMonitorRefreshRate(GetCurrentMonitor())
                   : 60);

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

  while (!app.quit && !WindowShouldClose()) {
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
}
