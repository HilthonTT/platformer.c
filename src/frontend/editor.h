#ifndef PLATFORMER_EDITOR_H
#define PLATFORMER_EDITOR_H

#include "game.h"
#include "level.h"

#include <stdbool.h>

/* The state of the level editor. Its functions are in editor_screen.h. */

enum {
  EDITOR_PATH_MAX = 512,
  EDITOR_MIN_WIDTH = 16,
  EDITOR_MIN_HEIGHT = 15,
  /* Undo steps kept; the oldest is dropped past this. */
  EDITOR_UNDO_MAX = 100,
};

/* What undo restores: the map, its size and theme. */
typedef struct {
  Theme theme;
  int width;
  int height;
  char cells[LEVEL_MAX_HEIGHT][LEVEL_MAX_WIDTH];
  char back[LEVEL_MAX_HEIGHT][LEVEL_MAX_WIDTH];
} EditorSnapshot;

typedef struct {
  char title[LEVEL_TITLE_MAX];
  Theme theme;
  /* The level's par time, kept as it was loaded; 0 for none. */
  int par;
  /* The bonus level the secret exit leads to, kept as it was loaded. */
  char secret[LEVEL_TITLE_MAX];
  int width;
  int height;
  /* The map, one level character per cell, and the back layer behind
     it. */
  char cells[LEVEL_MAX_HEIGHT][LEVEL_MAX_WIDTH];
  char back[LEVEL_MAX_HEIGHT][LEVEL_MAX_WIDTH];
  /* Painting the back layer rather than the map, and the brush each
     layer had last. */
  bool on_back;
  int other_brush;
  /* Where Save writes, or "" until the level is first saved. */
  char path[EDITOR_PATH_MAX];
  bool dirty;

  int cursor_x;
  int cursor_y;
  int brush;
  float cam_x;
  float cam_y;
  /* Set when a level is opened, to bring the cursor into view once the
     view's size is known. */
  bool recenter;
  /* The mouse button being held over the map: painting or erasing. */
  bool painting;
  bool erasing;
  /* The paint and erase keys are ignored until all are let go, so the key
     that opened the editor or closed its menu does not also paint. */
  bool wait_release;

  bool menu_open;
  int menu_cursor;
  /* Typing a new title, and the title and dirty flag from before, which
     Esc puts back. */
  bool naming;
  char old_title[LEVEL_TITLE_MAX];
  bool old_dirty;
  /* Quit was chosen with unsaved changes; choosing it again quits. */
  bool quit_armed;

  /* history[0 .. undo_count - 1] are the states undo goes back to, newest
     last; the redo_count after them are the states redo goes forward to,
     next first. */
  EditorSnapshot history[EDITOR_UNDO_MAX];
  int undo_count;
  int redo_count;
  /* Set while a paint or erase stroke is held, so the whole stroke is one
     undo step. */
  bool stroke;

  /* The map as the game sees it, rebuilt after each change, for drawing. */
  bool preview_stale;
  Level preview_level;
  Game preview;
} Editor;

#endif
