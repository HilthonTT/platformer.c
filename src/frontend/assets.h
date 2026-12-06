#ifndef PLATFORMER_ASSETS_H
#define PLATFORMER_ASSETS_H

#include <raylib.h>
#include <stdbool.h>

typedef enum {
  SHEET_TILES,
  SHEET_CHARACTERS,
  SHEET_BACKGROUNDS,
  SHEET_FARM,
  SHEET_FOOD,
  SHEET_INDUSTRIAL,
  SHEET_BLOCKS_STONE,
  SHEET_BLOCKS_SAND,
  SHEET_BLOCKS_ROCK,
  SHEET_BLOCKS_MARBLE,
  /* Input prompts, white and black. */
  SHEET_PROMPTS,
  SHEET_PROMPTS_DARK,
  /* The characters with blue made red when loaded, for the red walker. */
  SHEET_CHARACTERS_RED,
  /* Speech-bubble emotes, 16 by 16. */
  SHEET_EMOTES,
  SHEET_COUNT,
} Sheet;

/* Pieces of the RPG UI pack, drawn smooth at window resolution. */
typedef enum {
  UI_PANEL,
  UI_PANEL_INSET,
  UI_BUTTON,
  UI_BUTTON_PRESSED,
  UI_BUTTON_DARK,
  UI_BUTTON_DARK_PRESSED,
  UI_SQUARE,
  UI_SQUARE_DARK,
  UI_ARROW_RIGHT,
  UI_ARROW_LEFT,
  UI_CHECK,
  UI_CROSS,
  UI_CURSOR,
  UI_BAR_BACK_LEFT,
  UI_BAR_BACK_MID,
  UI_BAR_BACK_RIGHT,
  UI_BAR_LEFT,
  UI_BAR_MID,
  UI_BAR_RIGHT,
  UI_COUNT,
} UiTexture;

typedef enum {
  SFX_JUMP,
  SFX_LAND,
  SFX_COIN,
  SFX_GEM,
  SFX_HEART,
  SFX_KEY,
  SFX_UNLOCK,
  SFX_BOX,
  SFX_STOMP,
  SFX_HURT,
  SFX_DIE,
  SFX_SPRING,
  SFX_CHECKPOINT,
  SFX_SPLASH,
  SFX_WIN,
  SFX_DOOR,
  /* A turret winding up, and firing. */
  SFX_TURRET_WARN,
  SFX_SHOOT,
  /* A pumpkin's cackle, a flame's whoosh, an icicle's crack. */
  SFX_CACKLE,
  SFX_FLAME,
  SFX_CRACK,
  /* Four footsteps, played in turn. */
  SFX_STEP,
  SFX_STEP_LAST = SFX_STEP + 3,
  SFX_MOVE,
  SFX_SELECT,
  SFX_BACK,
  SFX_ERROR,
  SFX_TOGGLE,
  SFX_PAUSE,
  SFX_RESUME,
  SFX_COUNT,
} Sfx;

typedef struct {
  Texture2D sheets[SHEET_COUNT];
  Texture2D ui[UI_COUNT];
  Sound sounds[SFX_COUNT];
  /* The background music, streamed from the copy built into the program. */
  Music music;
  bool has_music;
  /* Paused rather than never started, so it resumes. */
  bool music_paused;
  float gain[SFX_COUNT];
  bool audio;
  /* 0 to 1. */
  float volume;
} Assets;

/* Loads the sprite sheets built into the program and makes the sound
   effects. Needs a window; opens the audio device if it can. */
void assets_load(Assets *assets);

void assets_unload(Assets *assets);

/* Plays sfx at pitch times its normal pitch. */
void assets_play_pitched(const Assets *a, Sfx sfx, float pitch);

void assets_play(const Assets *assets, Sfx sfx);

/* Plays the background music while on is set, at the current volume. Call
   once a frame. */
void assets_update_music(Assets *assets, bool on);

/* Plays the next footstep. */
void assets_play_step(const Assets *assets);

/* Size in pixels of one sprite on sheet. */
int assets_tile_size(Sheet sheet);

/* Draws sprite index of sheet with its top-left corner at (x, y). */
void assets_draw(const Assets *assets, Sheet sheet, int index, float x, float y,
                 bool flip_x, Color tint);

/* Same, scaled about the sprite's bottom centre, for squash and stretch. */
void assets_draw_scaled(const Assets *assets, Sheet sheet, int index, float x,
                        float y, bool flip_x, float sx, float sy, Color tint);

#endif
