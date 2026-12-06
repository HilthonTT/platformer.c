/* Records a GIF of every built-in level, docs/levels/<level>.gif: a bot
   plays the level from the start to the door, and the camera follows it,
   so the whole level can be looked over without playing it.

     make level-tours

   The bot plays by pressing buttons in the real game (see autoplay.h), so
   everything moves as in play, and it only takes runs where the player is
   never hurt. Needs a display and raylib built by make, like `make media`. */

#include "assets.h"
#include "autoplay.h"
#include "game.h"
#include "levels.h"
#include "render.h"

#include <math.h>
#include <msf_gif.h>
#include <raylib.h>
#include <stdio.h>
#include <stdlib.h>

enum {
  VIEW_W = 400,
  VIEW_H = 225,
  /* Steps of the game (120 a second) per GIF frame. */
  STEPS_PER_FRAME = 12,
  /* How long the door is shown after the player reaches it. */
  OUTRO_STEPS = 120,
};

static const float T = (float)TILE_SIZE;

static Level level;
static Game game;

/* Plans a run, trying a wider search if the first finds none. */
static AutoplayResult plan(GameInput *inputs) {
  AutoplayOptions options = autoplay_defaults();
  AutoplayResult result = {0};
  for (int attempt = 0; attempt < 3; attempt++) {
    result = autoplay_plan(&level, &options, inputs);
    if (result.steps > 0) {
      break;
    }
    options.beam *= 2;
  }
  return result;
}

static bool record(const Assets *assets, int index, const char *dir,
                   GameInput *inputs, int max_steps) {
  if (!level_parse(&level, levels_get(index), NULL)) {
    fprintf(stderr, "%s: does not parse\n", levels_name(index));
    return false;
  }
  AutoplayResult run = plan(inputs);
  if (run.steps == 0 || run.steps > max_steps) {
    fprintf(stderr, "%s: the bot found no way through: %s\n",
            levels_name(index), run.failure ? run.failure : "too long");
    return false;
  }

  game_init(&game, &level);
  RenderTexture2D target = LoadRenderTexture(VIEW_W, VIEW_H);
  MsfGifState gif = {0};
  msf_gif_begin(&gif, VIEW_W, VIEW_H);
  float level_w = (float)level.width * T;
  float level_h = (float)level.height * T;
  float cam_x = 0;
  float cam_y = 0;
  int hurt = 0;
  GameInput none = {0};

  for (int step = 0; step < run.steps + OUTRO_STEPS; step++) {
    game_step(&game, step < run.steps ? &inputs[step] : &none);
    for (int e = 0; e < game.event_count; e++) {
      hurt +=
          game.events[e].type == EVENT_HURT || game.events[e].type == EVENT_DIE;
    }

    /* Look ahead of the player and ease toward it, kept in the level. */
    const Player *p = &game.player;
    float tx =
        p->x + PLAYER_WIDTH / 2.0f + (float)p->facing * 24.0f - VIEW_W / 2.0f;
    float ty = p->y + PLAYER_HEIGHT / 2.0f - VIEW_H * 0.55f;
    float mx = level_w - VIEW_W;
    float my = level_h - VIEW_H;
    tx = mx <= 0 ? mx / 2 : fmaxf(0, fminf(tx, mx));
    ty = my <= 0 ? my : fmaxf(0, fminf(ty, my));
    if (step == 0) {
      cam_x = tx;
      cam_y = ty;
    }
    float k = 1.0f - expf(-GAME_DT * 5.0f);
    cam_x += (tx - cam_x) * k;
    cam_y += (ty - cam_y) * k;

    if (step % STEPS_PER_FRAME != 0) {
      continue;
    }
    View view = {floorf(cam_x), floorf(cam_y), VIEW_W, VIEW_H};
    BeginTextureMode(target);
    ClearBackground(BLACK);
    render_background(assets, level.theme, view, level_h);
    Camera2D camera = {.target = {view.x, view.y}, .zoom = 1.0f};
    BeginMode2D(camera);
    render_world(assets, &game, view, 0, game.time);
    EndMode2D();
    EndTextureMode();
    Image image = LoadImageFromTexture(target.texture);
    ImageFlipVertical(&image);
    ImageFormat(&image, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    msf_gif_frame(&gif, image.data, 100 / (120 / STEPS_PER_FRAME), 12,
                  VIEW_W * 4);
    UnloadImage(image);
  }

  MsfGifResult result = msf_gif_end(&gif);
  UnloadRenderTexture(target);
  char path[512];
  snprintf(path, sizeof path, "%s/%s.gif", dir, levels_name(index));
  FILE *f = fopen(path, "wb");
  bool ok = f && fwrite(result.data, result.dataSize, 1, f) == 1;
  if (f) {
    ok = fclose(f) == 0 && ok;
  }
  msf_gif_free(result);
  if (!ok) {
    fprintf(stderr, "%s: cannot write\n", path);
    return false;
  }
  if (game.status != GAME_WON || hurt > 0) {
    fprintf(stderr, "%s: the replay %s\n", path,
            hurt > 0 ? "got the player hurt" : "did not reach the door");
    return false;
  }
  printf("%s (%.1f s)\n", path, (double)run.steps / 120.0);
  return true;
}

int main(int argc, char **argv) {
  if (argc != 2) {
    fprintf(stderr, "usage: level_tours OUTDIR\n");
    return 1;
  }
  AutoplayOptions options = autoplay_defaults();
  GameInput *inputs = malloc(sizeof(GameInput) * (size_t)options.max_steps);
  if (inputs == NULL) {
    fprintf(stderr, "level_tours: out of memory\n");
    return 1;
  }
  SetTraceLogLevel(LOG_WARNING);
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  InitWindow(VIEW_W, VIEW_H, "level tours");
  static Assets assets;
  assets_load(&assets);
  bool ok = true;
  for (int i = 0; i < levels_count(); i++) {
    ok = record(&assets, i, argv[1], inputs, options.max_steps) && ok;
  }
  assets_unload(&assets);
  CloseWindow();
  free(inputs);
  return ok ? 0 : 1;
}
