#ifndef PLATFORMER_APP_H
#define PLATFORMER_APP_H

#include "assets.h"
#include "editor.h"
#include "game.h"
#include "ghost.h"
#include "level.h"
#include "settings.h"

#include <raylib.h>
#include <stdbool.h>
#include <stdint.h>

enum {
  /* The game draws into a canvas this many pixels tall (15 tiles), scaled
     up to fill the window. Its width follows the window's shape. */
  VIEW_HEIGHT = 270,
  VIEW_MIN_WIDTH = 360,
  VIEW_MAX_WIDTH = 640,
  PATH_MAX_LEN = 512,
  PARTICLES_MAX = 512,
  POPUPS_MAX = 48,
  LEVELS_MAX = 64,
};

typedef enum {
  SCREEN_MENU,
  SCREEN_LEVELS,
  SCREEN_SETTINGS,
  SCREEN_CONTROLS,
  /* The player's own levels, from the levels folder. */
  SCREEN_CUSTOM,
  SCREEN_EDITOR,
  SCREEN_PLAY,
} Screen;

typedef enum {
  OVERLAY_NONE,
  OVERLAY_PAUSE,
  OVERLAY_COMPLETE,
  OVERLAY_GAME_OVER,
} Overlay;

typedef struct {
  Vector2 pos;
  Vector2 vel;
  float life;
  float max_life;
  float size;
  float gravity;
  Color color;
} Particle;

/* A sprite or a line of text that floats up and fades, such as the coin
   that pops out of a box. */
typedef struct {
  bool active;
  Vector2 pos;
  float t;
  float duration;
  Sheet sheet;
  int sprite;
  char text[16];
} Popup;

typedef struct {
  float cam_x;
  float cam_y;
  float shake;
  float accumulator;
  /* Seconds the game holds still after a stomp or a hit, so it lands. */
  float freeze;
  /* Whether jump was held last frame, and a press the game has not seen
     yet because it was holding still. */
  bool jump_down;
  bool jump_queued;
  Overlay overlay;
  int cursor;
  /* Seconds the level title stays on screen. */
  float banner;
  /* PROGRESS_ bits from the run just finished. */
  int new_best;
  /* 0 to 1: how far the screen has faded out around a death. */
  float fade;
  /* Whether a ghost of the best run is shown. */
  bool ghost_shown;
  Particle particles[PARTICLES_MAX];
  int particle_count;
  Popup popups[POPUPS_MAX];
  /* The player's emote, an Emote from render.h or 0, how long it has shown
     and how long it stays; and seconds the player has stood idle. */
  int emote;
  float emote_age;
  float emote_life;
  float idle;
} PlayState;

typedef struct {
  char path[PATH_MAX_LEN];
  char title[LEVEL_TITLE_MAX];
} CustomLevel;

typedef struct {
  Assets assets;
  Settings settings;
  Screen screen;
  bool quit;
  /* Seconds since start, for animation. */
  float time;
  /* Seconds since the last frame, capped so a stall does not jump ahead. */
  float dt;
  /* Whether the window has the keyboard, and whether it lost it on this
     frame. */
  bool focused;
  bool focus_lost;

  RenderTexture2D canvas;
  int view_width;
  float scale;
  Vector2 offset;

  /* The level being played: a built-in one, or one loaded from a file when
     level_index is -1. */
  int level_index;
  char *custom_text;
  char custom_name[64];
  /* The file custom_text came from, or "" if it has none. */
  char custom_path[PATH_MAX_LEN];
  /* Set while playtesting from the editor, which play returns to. */
  bool from_editor;
  Level level;
  Game game;
  PlayState play;

  /* The title screen shows the first level scrolling past. */
  Game demo;
  float demo_x;

  int menu_cursor;
  int levels_cursor;
  int settings_cursor;
  int controls_cursor;
  int controls_column;
  /* Waiting for a key or button to bind on the controls screen. */
  bool controls_waiting;
  int custom_cursor;
  /* The first row shown on My levels; it moves only to keep the cursor in
     view. */
  int custom_first;
  /* Settings' "Reset progress" asks again before it clears anything. */
  bool reset_armed;
  /* Seconds left in which a second request to close the window quits even
     though the editor has unsaved changes. */
  float close_armed;

  /* The levels folder: the player's own levels, found when the custom
     screen opens. */
  CustomLevel custom_levels[LEVELS_MAX];
  int custom_count;

  /* The best run of the level being played, and the run being recorded. */
  Ghost ghost_best;
  Ghost ghost_run;

  Editor editor;

  char settings_path[PATH_MAX_LEN];
  char progress_path[PATH_MAX_LEN];
  char levels_dir[PATH_MAX_LEN];
  char ghosts_dir[PATH_MAX_LEN];
  char message[96];
  float message_time;
} App;

void app_message(App *app, const char *text);

void app_save_settings(App *app);

void app_apply_settings(App *app);

/* Saves a finished run. Returns the PROGRESS_ bits for what it improved. */
int app_record_run(App *app);

/* Writes the progress records to the save file. */
void app_save_progress(App *app);

/* Whether built-in level index can be played: the first one always, the
   others once the one before is finished, and a bonus level once the
   secret exit that leads to it has been found. */
bool app_level_unlocked(const App *app, int index);

const char *app_level_text(const App *app);

/* The key of the level being played, for its progress record and ghost:
   levels_key for a built-in level, progress_key of the text for others. The
   level text must not be NULL. */
uint64_t app_level_key(const App *app);

/* Plays text as a custom level. path is the file it came from, or NULL.
   Returns false, with a message, if it is not a level. */
bool app_play_text(App *app, const char *text, const char *path);

/* Plays or imports a level file: one outside the levels folder is copied
   into it first. */
bool app_play_file(App *app, const char *path);

/* Finds the levels in the levels folder. */
void app_scan_custom(App *app);

/* Saves text as a new file in the levels folder, named after title. Writes
   the path into out. Returns false, with a message, if it could not. */
bool app_save_new_level(App *app, const char *text, const char *title,
                        char *out, int size);

/* Writes text to path, creating the levels folder if needed. */
bool app_write_level(App *app, const char *path, const char *text);

/* Loads and saves the ghost of the level being played. */
void app_load_ghost(App *app);
void app_save_ghost(App *app);

/* Clears every record and ghost. */
void app_reset_progress(App *app);

#endif
