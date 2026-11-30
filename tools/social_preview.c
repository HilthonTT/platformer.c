/* Renders the GitHub social preview (1280x640) from a real scene in the
   first level, drawn by the game's own renderer and scaled up three times.

     make social-preview

   Needs a display, like `make media`. */

#include "assets.h"
#include "game.h"
#include "levels.h"
#include "render.h"
#include "ui.h"

#include <raylib.h>
#include <stdio.h>

enum {
  WIDTH = 1280,
  HEIGHT = 640,
  SCALE = 3,
  VIEW_W = WIDTH / SCALE,
  VIEW_H = HEIGHT / SCALE,
};

/* The part of level 1 to show, in tiles: the coin boxes, the platform and
   a walker below, and empty sky above for the title. */
static const float VIEW_X = 17.5f;
static const float VIEW_Y = 0.9f;

/* GitHub shows the preview in wider boxes than 2:1 (about 2.6:1 on
   repository cards), cropping the top and bottom, so everything that
   matters stays at least this far from either edge. */
enum { SAFE_TOP = 96 };

static Level level;
static Game game;

/* Puts the player mid-jump under the first coin box. */
static void set_scene(void) {
  GameInput none = {0};
  for (int i = 0; i < 90; i++) {
    game_step(&game, &none);
  }

  /* The gem above the platform would sit half behind the title band. */
  for (int i = 0; i < game.entity_count; i++) {
    if (game.entities[i].type == ENT_GEM) {
      game.entities[i].alive = false;
    }
  }

  Player *p = &game.player;
  p->x = 26.6f * (float)TILE_SIZE;
  p->y = 9.1f * (float)TILE_SIZE;
  p->vy = -200.0f;
  p->on_ground = false;
  p->facing = 1;
}

int main(int argc, char **argv) {
  if (argc != 2) {
    fprintf(stderr, "usage: social_preview OUT.png\n");
    return 1;
  }

  SetTraceLogLevel(LOG_WARNING);
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  InitWindow(WIDTH, HEIGHT, "social preview");

  static Assets assets;
  assets_load(&assets);
  if (!level_parse(&level, levels_get(0), NULL)) {
    fprintf(stderr, "social_preview: level 1 does not parse\n");
    return 1;
  }
  game_init(&game, &level);
  set_scene();

  /* The world, at the game's own pixel size. */
  RenderTexture2D world = LoadRenderTexture(VIEW_W, VIEW_H);
  View view = {VIEW_X * (float)TILE_SIZE, VIEW_Y * (float)TILE_SIZE, VIEW_W,
               VIEW_H};
  BeginTextureMode(world);
  ClearBackground(SKYBLUE);
  render_background(&assets, level.theme, view,
                    (float)(level.height * TILE_SIZE));
  Camera2D camera = {.target = {view.x, view.y}, .zoom = 1.0f};
  BeginMode2D(camera);
  render_world(&assets, &game, view, 0, 0.0f);
  EndMode2D();
  EndTextureMode();

  RenderTexture2D out = LoadRenderTexture(WIDTH, HEIGHT);
  BeginTextureMode(out);
  DrawTexturePro(world.texture, (Rectangle){0, 0, VIEW_W, -VIEW_H},
                 (Rectangle){0, 0, WIDTH, HEIGHT}, (Vector2){0, 0}, 0, WHITE);

  /* A dark band behind the title, like the in-game level banner, inside
     the rows every crop keeps. */
  DrawRectangle(0, SAFE_TOP, WIDTH, 180, (Color){20, 14, 30, 150});
  ui_text_centered("PLATFORMER", (float)WIDTH / 2.0f, SAFE_TOP + 18, 90,
                   UI_TEXT);
  ui_text_centered("A pixel-art platformer in C11 and raylib",
                   (float)WIDTH / 2.0f, SAFE_TOP + 124, 30, UI_ACCENT);
  EndTextureMode();

  Image image = LoadImageFromTexture(out.texture);
  ImageFlipVertical(&image);
  bool ok = ExportImage(image, argv[1]);
  if (ok) {
    printf("social_preview: wrote %s\n", argv[1]);
  }

  UnloadImage(image);
  UnloadRenderTexture(out);
  UnloadRenderTexture(world);
  assets_unload(&assets);
  CloseWindow();
  return ok ? 0 : 1;
}
