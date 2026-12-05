/* Records a GIF of every built-in level, docs/levels/<level>.gif: the camera
   follows the player along a route from the start to the door, so the whole
   level can be looked over without playing it.

     make level-tours

   The route is found on the map, not played: the player is moved along it
   and cannot be hurt, while enemies, platforms and the camera run as in the
   game. Needs a display and raylib built by make, like `make media`. */

#include "assets.h"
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
  MAX_ROUTE = 4096,
  /* Steps of the game (120 a second) per GIF frame. */
  STEPS_PER_FRAME = 12,
};

static const float T = (float)TILE_SIZE;

static Level level;
static Game game;

/* How far one hop of the route may go across and up, in tiles. Widened
   when a level has no route with the defaults. */
static int reach;
static int max_rise;

/* Locks count as open: the key is somewhere on the way. */
static bool solid(int x, int y) {
  Tile t = level_tile(&level, x, y);
  return tile_is_solid(t) && t != TILE_LOCK;
}

static bool ladder(int x, int y) {
  return level_tile(&level, x, y) == TILE_LADDER;
}

static bool spring_at(int x, int y) {
  for (int i = 0; i < level.spawn_count; i++) {
    if (level.spawns[i].type == SPAWN_SPRING && level.spawns[i].x == x &&
        level.spawns[i].y == y) {
      return true;
    }
  }
  return false;
}

/* A cell the player can be in at rest: on a floor, on a ladder, or in a
   shaft narrow enough to wall jump up. */
static bool standable(int x, int y) {
  if (x < 0 || x >= level.width || y < 0 || y >= level.height || solid(x, y)) {
    return false;
  }
  Tile below = level_tile(&level, x, y + 1);
  if (y + 1 < level.height && (tile_is_solid(below) || tile_is_one_way(below) ||
                               below == TILE_LADDER)) {
    return true;
  }
  if (ladder(x, y)) {
    return true;
  }
  int l = 1;
  int r = 1;
  while (l <= 5 && !solid(x - l, y)) {
    l++;
  }
  while (r <= 5 && !solid(x + r, y)) {
    r++;
  }
  return l + r - 1 <= 5;
}

static float cost[LEVEL_MAX_HEIGHT][LEVEL_MAX_WIDTH];
static int prev[LEVEL_MAX_HEIGHT][LEVEL_MAX_WIDTH];
static bool done[LEVEL_MAX_HEIGHT][LEVEL_MAX_WIDTH];

/* Dijkstra over standable cells, short hops preferred. Returns the number
   of stops, or 0 if the door cannot be reached. */
static int find_route(int sx, int sy, int gx, int gy, int *rx, int *ry) {
  for (int y = 0; y < level.height; y++) {
    for (int x = 0; x < level.width; x++) {
      cost[y][x] = 1e9f;
      prev[y][x] = -1;
      done[y][x] = false;
    }
  }
  cost[sy][sx] = 0;
  for (;;) {
    int bx = -1;
    int by = -1;
    float best = 1e9f;
    for (int y = 0; y < level.height; y++) {
      for (int x = 0; x < level.width; x++) {
        if (!done[y][x] && cost[y][x] < best) {
          best = cost[y][x];
          bx = x;
          by = y;
        }
      }
    }
    if (bx < 0 || (bx == gx && by == gy)) {
      break;
    }
    done[by][bx] = true;
    bool spring = spring_at(bx, by);
    int rise = spring ? 8 : max_rise;
    for (int ty = by - rise; ty <= by + 12; ty++) {
      for (int tx = bx - reach; tx <= bx + reach; tx++) {
        if (!standable(tx, ty) || done[ty][tx]) {
          continue;
        }
        bool climb =
            tx == bx && abs(ty - by) == 1 && (ladder(bx, by) || ladder(tx, ty));
        if (ty < by - max_rise && !spring && !climb) {
          continue;
        }
        float c = best + (float)(abs(tx - bx) + abs(ty - by)) + 0.5f;
        if (c < cost[ty][tx]) {
          cost[ty][tx] = c;
          prev[ty][tx] = by * LEVEL_MAX_WIDTH + bx;
        }
      }
    }
  }
  if (prev[gy][gx] < 0) {
    return 0;
  }
  int n = 0;
  for (int c = gy * LEVEL_MAX_WIDTH + gx; c >= 0 && n < MAX_ROUTE;
       c = prev[c / LEVEL_MAX_WIDTH][c % LEVEL_MAX_WIDTH]) {
    rx[n] = c % LEVEL_MAX_WIDTH;
    ry[n] = c / LEVEL_MAX_WIDTH;
    n++;
  }
  for (int i = 0; i < n / 2; i++) {
    int t = rx[i];
    rx[i] = rx[n - 1 - i];
    rx[n - 1 - i] = t;
    t = ry[i];
    ry[i] = ry[n - 1 - i];
    ry[n - 1 - i] = t;
  }
  return n;
}

static int route_x[MAX_ROUTE];
static int route_y[MAX_ROUTE];

static bool record(const Assets *assets, int index, const char *dir) {
  if (!level_parse(&level, levels_get(index), NULL)) {
    fprintf(stderr, "%s: does not parse\n", levels_name(index));
    return false;
  }
  game_init(&game, &level);
  int door_x = -1;
  int door_y = -1;
  for (int i = 0; i < level.spawn_count; i++) {
    if (level.spawns[i].type == SPAWN_DOOR) {
      door_x = level.spawns[i].x;
      door_y = level.spawns[i].y;
    }
  }
  reach = 4;
  max_rise = 3;
  int n = find_route(level.start_x, level.start_y, door_x, door_y, route_x,
                     route_y);
  while (n == 0 && reach < 24) {
    reach += 2;
    max_rise = reach < 14 ? max_rise + 1 : reach;
    n = find_route(level.start_x, level.start_y, door_x, door_y, route_x,
                   route_y);
  }
  if (n == 0) {
    fprintf(stderr, "%s: no route to the door\n", levels_name(index));
    return false;
  }

  RenderTexture2D target = LoadRenderTexture(VIEW_W, VIEW_H);
  MsfGifState gif = {0};
  msf_gif_begin(&gif, VIEW_W, VIEW_H);
  float level_w = (float)level.width * T;
  float level_h = (float)level.height * T;
  float cam_x = 0;
  float cam_y = 0;
  bool first = true;
  int step = 0;
  GameInput none = {0};

  for (int i = 0; i + 1 < n; i++) {
    float x0 = (float)route_x[i];
    float y0 = (float)route_y[i];
    float x1 = (float)route_x[i + 1];
    float y1 = (float)route_y[i + 1];
    float dist = hypotf(x1 - x0, y1 - y0);
    /* About seven tiles a second, with an arc for jumps. */
    int steps = (int)(dist / 7.0f * 120.0f) + 1;
    bool hop = fabsf(x1 - x0) > 1 || y1 < y0;
    for (int s = 1; s <= steps; s++) {
      float t = (float)s / (float)steps;
      float arc = hop ? 4 * t * (1 - t) * (1 + dist * 0.3f) : 0;
      float cx = x0 + (x1 - x0) * t;
      float cy = y0 + (y1 - y0) * t - arc;

      game_step(&game, &none);
      game.status = GAME_PLAYING;
      Player *p = &game.player;
      p->x = cx * T + (T - PLAYER_WIDTH) / 2;
      p->y = (cy + 1) * T - PLAYER_HEIGHT;
      p->vx = (x1 - x0) * 60;
      p->vy = 0;
      p->hp = GAME_MAX_HP;
      p->invulnerable = 1;
      p->on_ground = !hop || s == steps;
      p->climbing = !hop && ladder((int)lroundf(cx), (int)lroundf(cy));
      if (x1 != x0) {
        p->facing = x1 > x0 ? 1 : -1;
      }

      /* Look ahead of the player and ease toward it, kept in the level. */
      float tx =
          p->x + PLAYER_WIDTH / 2.0f + (float)p->facing * 24.0f - VIEW_W / 2.0f;
      float ty = p->y + PLAYER_HEIGHT / 2.0f - VIEW_H * 0.55f;
      float mx = level_w - VIEW_W;
      float my = level_h - VIEW_H;
      tx = mx <= 0 ? mx / 2 : fmaxf(0, fminf(tx, mx));
      ty = my <= 0 ? my : fmaxf(0, fminf(ty, my));
      if (first) {
        cam_x = tx;
        cam_y = ty;
        first = false;
      }
      float k = 1.0f - expf(-GAME_DT * 5.0f);
      cam_x += (tx - cam_x) * k;
      cam_y += (ty - cam_y) * k;

      if (++step % STEPS_PER_FRAME != 0) {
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
  printf("%s\n", path);
  return true;
}

int main(int argc, char **argv) {
  if (argc != 2) {
    fprintf(stderr, "usage: level_tours OUTDIR\n");
    return 1;
  }
  SetTraceLogLevel(LOG_WARNING);
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  InitWindow(VIEW_W, VIEW_H, "level tours");
  static Assets assets;
  assets_load(&assets);
  bool ok = true;
  for (int i = 0; i < levels_count(); i++) {
    ok = record(&assets, i, argv[1]) && ok;
  }
  assets_unload(&assets);
  CloseWindow();
  return ok ? 0 : 1;
}
