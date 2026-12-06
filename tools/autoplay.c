#include "autoplay.h"

#include <limits.h>
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* ---- The map of distances to the door ---- */

/* How far one hop may go across, up from a floor, up from a spring and
   down, in tiles: a little under what the player can do. */
enum {
  REACH = 4,
  MAX_RISE = 3,
  SPRING_RISE = 8,
  MAX_FALL = 12,
};

/* The map keeps track of whether the switch blocks are swapped and whether
   the player has the key for the locked block. */
enum {
  SWAPPED = 1,
  HAS_KEY = 2,
  STATES = 4,
  NODES = STATES * LEVEL_MAX_HEIGHT * LEVEL_MAX_WIDTH,
};

static const float FAR = 1e9f;

static const Level *lv;

static bool solid(int x, int y, int st) {
  Tile t = level_tile(lv, x, y);
  if (t == TILE_RED_SOLID || t == TILE_RED_OPEN) {
    return !(st & SWAPPED);
  }
  if (t == TILE_BLUE_SOLID || t == TILE_BLUE_OPEN) {
    return (st & SWAPPED) != 0;
  }
  if (t == TILE_LOCK) {
    return !(st & HAS_KEY);
  }
  return tile_is_solid(t);
}

static bool ladder(int x, int y) {
  return level_tile(lv, x, y) == TILE_LADDER;
}

static bool spawn_at(SpawnType type, int x, int y) {
  for (int i = 0; i < lv->spawn_count; i++) {
    if (lv->spawns[i].type == type && lv->spawns[i].x == x &&
        lv->spawns[i].y == y) {
      return true;
    }
  }
  return false;
}

/* Cells along a moving platform's track, where the player can ride. */
static bool on_track[LEVEL_MAX_HEIGHT][LEVEL_MAX_WIDTH];

static bool stops(int x, int y) {
  return solid(x, y, HAS_KEY) || level_tile(lv, x, y) == TILE_STOP;
}

static void mark(int x, int y) {
  if (x >= 0 && x < lv->width && y >= 0 && y < lv->height) {
    on_track[y][x] = true;
  }
}

static void find_tracks(void) {
  memset(on_track, 0, sizeof(on_track));
  for (int i = 0; i < lv->spawn_count; i++) {
    const Spawn *s = &lv->spawns[i];
    if (s->type == SPAWN_PLATFORM_H) {
      int left = s->x;
      while (left > 0 && !stops(left - 1, s->y)) {
        left--;
      }
      int right = s->x + 2;
      while (right < lv->width - 1 && !stops(right + 1, s->y)) {
        right++;
      }
      for (int x = left; x <= right; x++) {
        mark(x, s->y - 1);
      }
    } else if (s->type == SPAWN_PLATFORM_V) {
      int top = s->y;
      while (top > 0 && !stops(s->x, top - 1) && !stops(s->x + 2, top - 1)) {
        top--;
      }
      int bottom = s->y;
      while (bottom < lv->height - 1 && !stops(s->x, bottom + 1) &&
             !stops(s->x + 2, bottom + 1)) {
        bottom++;
      }
      for (int y = top; y <= bottom; y++) {
        for (int x = s->x; x <= s->x + 2; x++) {
          mark(x, y - 1);
        }
      }
    }
  }
}

/* A cell the player can be in at rest: on a floor, on a ladder, on a
   platform's track, in water, or in a shaft narrow enough to wall jump
   up. */
static bool standable(int x, int y, int st) {
  if (x < 0 || x >= lv->width || y < 0 || y >= lv->height || solid(x, y, st) ||
      level_tile(lv, x, y) == TILE_SPIKES) {
    return false;
  }
  Tile below = level_tile(lv, x, y + 1);
  if (y + 1 < lv->height &&
      (solid(x, y + 1, st) || tile_is_one_way(below) || below == TILE_LADDER)) {
    return true;
  }
  if (ladder(x, y) || on_track[y][x] || level_tile(lv, x, y) == TILE_WATER) {
    return true;
  }
  int l = 1;
  int r = 1;
  while (l <= 5 && !solid(x - l, y, st)) {
    l++;
  }
  while (r <= 5 && !solid(x + r, y, st)) {
    r++;
  }
  return l + r - 1 <= 5;
}

static bool column_clear(int x, int top, int bottom, int st) {
  for (int y = top; y <= bottom; y++) {
    if (solid(x, y, st)) {
      return false;
    }
  }
  return true;
}

static bool row_clear(int y, int a, int b, int st) {
  for (int x = a < b ? a : b; x <= (a < b ? b : a); x++) {
    if (solid(x, y, st)) {
      return false;
    }
  }
  return true;
}

/* Whether a hop from (bx, by) to (tx, ty) gets past the walls: rising in
   its own column no higher than rise, crossing along one row and dropping
   into the target. */
static bool hop_clear(int bx, int by, int tx, int ty, int rise, int st) {
  int low = by < ty ? by : ty;
  for (int r = low; r >= by - rise; r--) {
    if (column_clear(bx, r, by, st) && row_clear(r, bx, tx, st) &&
        column_clear(tx, r, ty, st)) {
      return true;
    }
  }
  return false;
}

/* Whether stopping at (x, y) picks up a key: one there or just above, in
   jumping reach, or the one a beaten boss drops. */
static bool key_near(int x, int y) {
  for (int i = 0; i < lv->spawn_count; i++) {
    const Spawn *k = &lv->spawns[i];
    bool key = k->type == SPAWN_KEY || k->type == SPAWN_BOSS;
    if (key && abs(k->x - x) <= (k->type == SPAWN_BOSS ? 1 : 0) &&
        y - k->y >= 0 && y - k->y <= 2) {
      return true;
    }
  }
  return false;
}

static int node(int st, int x, int y) {
  return (st * LEVEL_MAX_HEIGHT + y) * LEVEL_MAX_WIDTH + x;
}

/* The state the player is in after stopping at (x, y) in state st. */
static int state_after(int st, int x, int y) {
  if (spawn_at(SPAWN_LEVER, x, y)) {
    st ^= SWAPPED;
  } else if (spawn_at(SPAWN_BUTTON, x, y)) {
    st |= SWAPPED;
  }
  if (key_near(x, y)) {
    st |= HAS_KEY;
  }
  return st;
}

/* Calls visit(n, m, cost) for each hop from node n. */
typedef void (*Visit)(int from, int to, float cost);

static void each_hop(int st, int bx, int by, Visit visit) {
  int from = node(st, bx, by);
  int next = state_after(st, bx, by);
  int rise = spawn_at(SPAWN_SPRING, bx, by) ? SPRING_RISE : MAX_RISE;
  for (int ty = by - rise; ty <= by + MAX_FALL; ty++) {
    /* A fall carries the player further across the further it drops. */
    int across = REACH + (ty > by ? ty - by : 0);
    for (int tx = bx - across; tx <= bx + across; tx++) {
      if (!standable(tx, ty, next)) {
        continue;
      }
      bool climb =
          tx == bx && abs(ty - by) == 1 && (ladder(bx, by) || ladder(tx, ty));
      if (climb || hop_clear(bx, by, tx, ty, rise, next)) {
        visit(from, node(next, tx, ty),
              (float)(abs(tx - bx) + abs(ty - by)) + 0.5f);
      }
    }
  }
}

/* The hops, reversed, in compressed rows: those into node m are
   from[start[m]] to from[start[m + 1] - 1]. */
static int start[NODES + 1];
static int *from;
static float *hop_cost;
static int fill[NODES];
static int hop_total;

static void count_hop(int a, int b, float c) {
  (void)a;
  (void)c;
  start[b + 1]++;
  hop_total++;
}

static void store_hop(int a, int b, float c) {
  int i = start[b] + fill[b]++;
  from[i] = a;
  hop_cost[i] = c;
}

static void for_each_node(Visit visit) {
  for (int st = 0; st < STATES; st++) {
    for (int y = 0; y < lv->height; y++) {
      for (int x = 0; x < lv->width; x++) {
        if (standable(x, y, st)) {
          each_hop(st, x, y, visit);
        }
      }
    }
  }
}

static float dist[NODES];
static bool done[NODES];
static int heap[NODES * 8];
static int heap_size;

static void heap_push(int n) {
  if (heap_size >= (int)(sizeof(heap) / sizeof(heap[0]))) {
    return;
  }
  int i = heap_size++;
  heap[i] = n;
  while (i > 0 && dist[heap[(i - 1) / 2]] > dist[heap[i]]) {
    int t = heap[i];
    heap[i] = heap[(i - 1) / 2];
    heap[(i - 1) / 2] = t;
    i = (i - 1) / 2;
  }
}

static int heap_pop(void) {
  int top = heap[0];
  heap[0] = heap[--heap_size];
  for (int i = 0;;) {
    int l = 2 * i + 1;
    int m = i;
    if (l < heap_size && dist[heap[l]] < dist[heap[m]]) {
      m = l;
    }
    if (l + 1 < heap_size && dist[heap[l + 1]] < dist[heap[m]]) {
      m = l + 1;
    }
    if (m == i) {
      break;
    }
    int t = heap[i];
    heap[i] = heap[m];
    heap[m] = t;
    i = m;
  }
  return top;
}

/* Works out dist: for every cell and state, the length of the shortest
   way from there to a door. Returns false if out of memory. */
static bool map_distances(void) {
  find_tracks();
  memset(start, 0, sizeof(start));
  memset(fill, 0, sizeof(fill));
  hop_total = 0;
  for_each_node(count_hop);
  for (int i = 0; i < NODES; i++) {
    start[i + 1] += start[i];
  }
  free(from);
  free(hop_cost);
  from = malloc(sizeof(int) * (size_t)(hop_total + 1));
  hop_cost = malloc(sizeof(float) * (size_t)(hop_total + 1));
  if (from == NULL || hop_cost == NULL) {
    return false;
  }
  for_each_node(store_hop);

  for (int i = 0; i < NODES; i++) {
    dist[i] = FAR;
    done[i] = false;
  }
  heap_size = 0;
  for (int i = 0; i < lv->spawn_count; i++) {
    if (lv->spawns[i].type != SPAWN_DOOR) {
      continue;
    }
    for (int st = 0; st < STATES; st++) {
      int n = node(st, lv->spawns[i].x, lv->spawns[i].y);
      dist[n] = 0;
      heap_push(n);
    }
  }
  while (heap_size > 0) {
    int m = heap_pop();
    if (done[m]) {
      continue;
    }
    done[m] = true;
    for (int i = start[m]; i < start[m + 1]; i++) {
      int n = from[i];
      float d = dist[m] + hop_cost[i];
      if (d < dist[n]) {
        dist[n] = d;
        heap_push(n);
      }
    }
  }
  return true;
}

/* ---- Reading a game ---- */

static const float PW = (float)PLAYER_WIDTH;
static const float PH = (float)PLAYER_HEIGHT;
static const float T = (float)TILE_SIZE;

/* Where the level's locked blocks are, to tell when one has been opened. */
enum { MAX_LOCKS = 16 };
static int lock_x[MAX_LOCKS];
static int lock_y[MAX_LOCKS];
static int lock_count;

static void find_locks(const Level *level) {
  lock_count = 0;
  for (int y = 0; y < level->height; y++) {
    for (int x = 0; x < level->width && lock_count < MAX_LOCKS; x++) {
      if (level->tiles[y][x] == TILE_LOCK) {
        lock_x[lock_count] = x;
        lock_y[lock_count++] = y;
      }
    }
  }
}

static int game_state(const Game *g) {
  int st = g->swapped ? SWAPPED : 0;
  bool opened = false;
  for (int i = 0; i < lock_count && !opened; i++) {
    opened = g->level.tiles[lock_y[i]][lock_x[i]] != TILE_LOCK;
  }
  if (g->keys > 0 || opened) {
    st |= HAS_KEY;
  }
  return st;
}

static float dist_at(int st, int x, int y) {
  if (x < 0 || x >= lv->width || y < 0 || y >= lv->height) {
    return FAR;
  }
  return dist[node(st, x, y)];
}

/* The cell the player's feet are in. */
static void feet_cell(const Game *g, int *x, int *y) {
  *x = (int)floorf((g->player.x + PW / 2) / T);
  *y = (int)floorf((g->player.y + PH - 1) / T);
}

/* Whether the player is at rest somewhere: on the ground, on a ladder or
   in water. */
static bool settled(const Game *g) {
  const Player *p = &g->player;
  return p->on_ground || p->climbing || p->in_water;
}

static Entity *find_entity(Game *g, EntityType type) {
  for (int i = 0; i < g->entity_count; i++) {
    Entity *e = &g->entities[i];
    if (e->type == type && e->alive && !e->dying) {
      return e;
    }
  }
  return NULL;
}

/* ---- Playing ---- */

/* Inputs held for one search step. */
enum { MACRO = 6 };

static const GameInput ACTIONS[] = {
    {0},
    {.right = true},
    {.left = true},
    {.right = true, .jump = true},
    {.left = true, .jump = true},
    {.jump = true},
    {.up = true},
    {.down = true},
};

enum { ACTION_COUNT = (int)(sizeof(ACTIONS) / sizeof(ACTIONS[0])) };

/* Copies a game, leaving out its unused entity slots. */
static void copy_game(Game *dst, const Game *src) {
  size_t head =
      offsetof(Game, entities) + (size_t)src->entity_count * sizeof(Entity);
  memcpy(dst, src, head);
  size_t tail = offsetof(Game, entity_count);
  memcpy((char *)dst + tail, (const char *)src + tail, sizeof(Game) - tail);
}

/* Plays action for one search step. Returns false if the player was hurt
   or died. */
static bool play(Game *g, int action) {
  for (int i = 0; i < MACRO; i++) {
    game_step(g, &ACTIONS[action]);
    for (int e = 0; e < g->event_count; e++) {
      EventType t = g->events[e].type;
      if (t == EVENT_HURT || t == EVENT_DIE) {
        return false;
      }
    }
    if (g->status == GAME_DEAD || g->status == GAME_OVER) {
      return false;
    }
    if (g->status == GAME_WON) {
      return true;
    }
  }
  return true;
}

/* How far the player in g is from the door by the map, in tiles. In the
   air it counts the best place in reach around and below. */
static float field_score(const Game *g) {
  const Player *p = &g->player;
  int st = game_state(g);
  int cx;
  int cy;
  feet_cell(g, &cx, &cy);
  float best = dist_at(st, cx, cy);
  if (!settled(g)) {
    for (int dy = 0; dy <= 5; dy++) {
      for (int dx = -3; dx <= 3; dx++) {
        int tx = cx + dx;
        int ty = cy + dy;
        float there = dist_at(st, tx, ty);
        if (there >= FAR || !row_clear(cy, cx, tx, st) ||
            !column_clear(tx, cy, ty, st)) {
          continue;
        }
        best = fminf(best, there + 0.5f * (float)abs(dx) + 0.1f * (float)dy);
      }
    }
  }
  if (best >= FAR) {
    return 1e4f;
  }
  /* Higher up the same cell is a little better, so a jump looks like
     progress before it lands. */
  float within = (p->y + PH) / T - (float)cy;
  float s = best + 0.3f * within;
  /* Wall jumps alternate walls: heading back to the wall just jumped off
     leads nowhere, so in a shaft keep on to the other one. */
  int used = p->wall_jumped;
  if (!settled(g) && used != 0 &&
      (p->wall_slide == used || p->vx * (float)used > 0)) {
    /* Only in a shaft: a wall to jump to within five tiles. */
    bool shaft = false;
    for (int i = 1; i <= 5 && !shaft; i++) {
      shaft = solid(cx - used * i, cy, st);
    }
    if (shaft) {
      s += 3.0f;
    }
  }
  return s;
}

/* ---- Goals ---- */

typedef enum {
  /* Stand in a cell, or anywhere nearer the door. */
  GOAL_CELL,
  /* Touch the key. */
  GOAL_KEY,
  /* Beat the boss. */
  GOAL_BOSS,
  /* Stay unhurt until a time, settled near where the player is. */
  GOAL_HOLD,
  /* Come to rest anywhere nearer the door, by any way: for climbing a
     shaft, which takes many wall jumps, or when no single hop works. */
  GOAL_PROGRESS,
} GoalKind;

typedef struct {
  GoalKind kind;
  /* For GOAL_CELL: where the hop starts and ends, and how high it may
     rise on the way. */
  int bx;
  int by;
  int tx;
  int ty;
  int rise;
  /* The door distance of the target, to accept getting nearer still. */
  float target_dist;
  int keys;
  /* For GOAL_HOLD: the game time to wait for, and where to stay. */
  float until;
  float hold_x;
  float hold_y;
} Goal;

static float hypot2(float ax, float ay, float bx, float by) {
  return sqrtf((ax - bx) * (ax - bx) + (ay - by) * (ay - by));
}

/* Whether g has reached goal. */
static bool reached(Game *g, const Goal *goal) {
  if (g->status == GAME_WON) {
    return true;
  }
  switch (goal->kind) {
  case GOAL_KEY:
    return g->keys > goal->keys;
  case GOAL_BOSS: {
    Entity *boss = find_entity(g, ENT_BOSS);
    return boss == NULL;
  }
  case GOAL_HOLD:
    return g->time >= goal->until && settled(g);
  case GOAL_PROGRESS: {
    int x;
    int y;
    feet_cell(g, &x, &y);
    return settled(g) &&
           dist_at(game_state(g), x, y) < goal->target_dist - 1.5f;
  }
  default: {
    int x;
    int y;
    feet_cell(g, &x, &y);
    if (!settled(g)) {
      return false;
    }
    if (x == goal->tx && y == goal->ty) {
      return true;
    }
    return dist_at(game_state(g), x, y) < goal->target_dist - 0.01f;
  }
  }
}

/* How far g is from reaching goal: lower is better. */
static float goal_score(Game *g, const Goal *goal) {
  const Player *p = &g->player;
  float px = p->x + PW / 2;
  float py = p->y + PH;
  switch (goal->kind) {
  case GOAL_KEY: {
    Entity *key = find_entity(g, ENT_KEY);
    if (key == NULL) {
      return 0;
    }
    return hypot2(px, p->y + PH / 2, key->x + key->w / 2, key->y + key->h / 2);
  }
  case GOAL_BOSS: {
    Entity *boss = find_entity(g, ENT_BOSS);
    if (boss == NULL) {
      return 0;
    }
    float top = hypot2(px, py, boss->x + boss->w / 2, boss->y);
    /* While it is dazed (index 4) get on top of it; otherwise keep a
       little way off and in the air, ready. */
    float near = boss->index == 4 ? top : fabsf(top - 5 * T) * 0.2f;
    return 1000.0f * (float)boss->hp + near;
  }
  case GOAL_HOLD:
    return hypot2(px, py, goal->hold_x, goal->hold_y) + (settled(g) ? 0 : T);
  case GOAL_PROGRESS:
    return field_score(g) * T;
  default: {
    float gx = ((float)goal->tx + 0.5f) * T;
    float gy = (float)(goal->ty + 1) * T;
    /* A hop rises in its own column, crosses, and drops: until the player
       is up at the height it crosses at, aim for that corner first. */
    float cy = (float)(goal->by - goal->rise + 1) * T;
    int low = goal->by < goal->ty ? goal->by : goal->ty;
    float corner_y = fminf(cy, (float)(low + 1) * T);
    float d;
    /* Too high for a jump: it needs the spring, so go straight up off it
       first. */
    bool spring = goal->ty < goal->by - MAX_RISE;
    float bx = ((float)goal->bx + 0.5f) * T;
    if (spring && py > corner_y + T / 2) {
      d = hypot2(px, py, bx, corner_y) + fabsf(gx - bx) + fabsf(gy - corner_y);
    } else if (py > corner_y + T / 2 && fabsf(px - gx) > T / 2) {
      d = hypot2(px, py, gx, corner_y) + fabsf(gy - corner_y);
    } else {
      d = hypot2(px, py, gx, gy);
    }
    /* Fallen below the target away from it: likely the wrong way. */
    if (py > gy + T && fabsf(px - gx) > T) {
      d += 10 * T;
    }
    return d;
  }
  }
}

/* ---- The search for one goal ---- */

/* Two games that would play on the same: the player in about the same
   place, moving about the same, in the same state. */
static uint64_t key_of(const Game *g) {
  const Player *p = &g->player;
  uint64_t k = 1469598103934665603ULL;
  int64_t parts[] = {
      (int64_t)floorf(p->x / 3),
      (int64_t)floorf(p->y / 3),
      (int64_t)floorf(p->vx / 40),
      (int64_t)floorf(p->vy / 60),
      p->on_ground,
      p->climbing,
      p->wall_slide,
      p->jump_held,
      p->jumping,
      p->wall_side,
      p->wall_jumped,
      p->wall_lock > 0,
      game_state(g),
  };
  for (size_t i = 0; i < sizeof(parts) / sizeof(parts[0]); i++) {
    k = (k ^ (uint64_t)parts[i]) * 1099511628211ULL;
  }
  for (int i = 0; i < g->entity_count; i++) {
    if (g->entities[i].type == ENT_BOSS) {
      k = (k ^ (uint64_t)(g->entities[i].hp * 8 + g->entities[i].index)) *
          1099511628211ULL;
    }
  }
  return k;
}

typedef struct {
  float score;
  uint64_t key;
  int parent;
  int action;
} Child;

static int by_key_then_score(const void *a, const void *b) {
  const Child *x = a;
  const Child *y = b;
  if (x->key != y->key) {
    return x->key < y->key ? -1 : 1;
  }
  return (x->score > y->score) - (x->score < y->score);
}

static int by_score(const void *a, const void *b) {
  const Child *x = a;
  const Child *y = b;
  return (x->score > y->score) - (x->score < y->score);
}

typedef struct {
  int parent;
  int action;
} Link;

enum {
  MAX_BEAM = 256,
  MAX_DEPTH = 40 * 120 / MACRO,
};

static Game beam_now[MAX_BEAM];
static Game beam_next[MAX_BEAM];
static Game trial;
static Child children[MAX_BEAM * ACTION_COUNT];
static Link links[MAX_DEPTH][MAX_BEAM];

/* Looks for inputs that take from to goal within depth_max search steps,
   keeping beam runs. On success writes them to actions, the number to
   *count, the game reached to *out, and returns true. */
static bool search(const Game *from_game, const Goal *goal, int beam,
                   int depth_max, int *actions, int *count, Game *out) {
  if (beam > MAX_BEAM) {
    beam = MAX_BEAM;
  }
  if (depth_max > MAX_DEPTH) {
    depth_max = MAX_DEPTH;
  }
  copy_game(&beam_now[0], from_game);
  int runs = 1;
  for (int depth = 0; depth < depth_max; depth++) {
    int n = 0;
    for (int i = 0; i < runs; i++) {
      for (int a = 0; a < ACTION_COUNT; a++) {
        copy_game(&trial, &beam_now[i]);
        if (!play(&trial, a)) {
          continue;
        }
        float sc = reached(&trial, goal) ? -1e9f : goal_score(&trial, goal);
        children[n++] = (Child){sc, key_of(&trial), i, a};
      }
    }
    if (n == 0) {
      return false;
    }
    qsort(children, (size_t)n, sizeof(Child), by_key_then_score);
    int kept = 0;
    for (int i = 0; i < n; i++) {
      if (i == 0 || children[i].key != children[i - 1].key) {
        children[kept++] = children[i];
      }
    }
    qsort(children, (size_t)kept, sizeof(Child), by_score);
    runs = kept < beam ? kept : beam;

    for (int i = 0; i < runs; i++) {
      copy_game(&beam_next[i], &beam_now[children[i].parent]);
      play(&beam_next[i], children[i].action);
      links[depth][i] = (Link){children[i].parent, children[i].action};
    }
    if (children[0].score <= -1e9f) {
      /* Back from the run that got there to the start. */
      int at = 0;
      for (int d = depth; d >= 0; d--) {
        actions[d] = links[d][at].action;
        at = links[d][at].parent;
      }
      *count = depth + 1;
      copy_game(out, &beam_next[0]);
      return true;
    }
    for (int i = 0; i < runs; i++) {
      copy_game(&beam_now[i], &beam_next[i]);
    }
  }
  return false;
}

/* ---- Choosing the next hop ---- */

enum { MAX_HOPS = 512, MAX_BANNED = 48 };

static int hop_to[MAX_HOPS];
static float hop_len[MAX_HOPS];
static int hop_count;

static void collect_hop(int a, int b, float c) {
  (void)a;
  if (hop_count < MAX_HOPS) {
    hop_to[hop_count] = b;
    hop_len[hop_count++] = c;
  }
}

/* A point in the run where the next move is chosen, and what has been
   tried from there and failed. */
typedef struct {
  Game *game;
  int steps;
  int banned[MAX_BANNED];
  int banned_count;
  /* Times the player waited here, and whether the key or boss failed. */
  int waits;
  bool special_failed;
  bool progress_failed;
} Point;

static bool is_banned(const Point *pt, int to) {
  for (int i = 0; i < pt->banned_count; i++) {
    if (pt->banned[i] == to) {
      return true;
    }
  }
  return false;
}

/* The best hop on from (x, y) in state st that has not failed, or -1. */
static int next_hop(const Point *pt, int st, int x, int y) {
  hop_count = 0;
  each_hop(st, x, y, collect_hop);
  float here = dist_at(st, x, y);
  int best = -1;
  float best_cost = FAR;
  for (int i = 0; i < hop_count; i++) {
    float d = dist[hop_to[i]];
    if (d >= here || is_banned(pt, hop_to[i])) {
      continue;
    }
    float c = hop_len[i] + d;
    if (c < best_cost) {
      best_cost = c;
      best = hop_to[i];
    }
  }
  return best;
}

/* ---- The whole run ---- */

AutoplayOptions autoplay_defaults(void) {
  return (AutoplayOptions){.beam = 96, .max_steps = 240 * 120};
}

enum {
  MAX_POINTS = 600,
  /* Waits at one point before trying another way. */
  MAX_WAITS = 4,
  MAX_BACKTRACKS = 400,
};

static Point points[MAX_POINTS];
static Game reached_game;
static int found[MAX_DEPTH];

/* What was chosen at a point, to ban it if it leads nowhere. */
enum { CHOSE_WAIT = -1, CHOSE_SPECIAL = -2, CHOSE_PROGRESS = -3 };
static int chosen[MAX_POINTS];

AutoplayResult autoplay_plan(const Level *level, const AutoplayOptions *options,
                             GameInput *inputs) {
  AutoplayResult result = {0};
  lv = level;
  if (!map_distances()) {
    result.failure = "out of memory";
    return result;
  }
  find_locks(level);

  int top = 0;
  if (points[0].game == NULL) {
    points[0].game = malloc(sizeof(Game));
  }
  game_init(points[0].game, level);
  points[0] = (Point){.game = points[0].game};
  int backtracks = 0;
  bool won = false;

  while (!won) {
    Point *pt = &points[top];
    Game *g = pt->game;
    int st = game_state(g);
    int x;
    int y;
    feet_cell(g, &x, &y);

    Goal goal = {.kind = GOAL_CELL};
    int beam = options->beam;
    int depth = 5 * 120 / MACRO;
    int choice = CHOSE_SPECIAL;
    Entity *boss = find_entity(g, ENT_BOSS);
    Entity *key = find_entity(g, ENT_KEY);
    bool too_long = pt->steps + MAX_DEPTH * MACRO > options->max_steps;
    /* Back in a place the run has already been twice: going round in
       circles, so this way is a dead end. */
    int here = node(st, x, y);
    int seen = 0;
    for (int i = 0; i < top; i++) {
      int ix;
      int iy;
      feet_cell(points[i].game, &ix, &iy);
      seen += node(game_state(points[i].game), ix, iy) == here;
    }
    too_long = too_long || seen >= 2;
    bool full = top + 1 >= MAX_POINTS;

    if (too_long || full) {
      choice = CHOSE_WAIT;
      goal.kind = -1;
    } else if (boss != NULL && boss->index != 0 && !pt->special_failed) {
      goal.kind = GOAL_BOSS;
      depth = 40 * 120 / MACRO;
      beam = options->beam * 2;
    } else if (key != NULL && !(st & HAS_KEY) && key_near(x, y) &&
               !pt->special_failed) {
      goal.kind = GOAL_KEY;
      goal.keys = g->keys;
    } else {
      int target = next_hop(pt, st, x, y);
      if (target >= 0) {
        choice = target;
        goal.bx = x;
        goal.by = y;
        goal.tx = target % LEVEL_MAX_WIDTH;
        goal.ty = target / LEVEL_MAX_WIDTH % LEVEL_MAX_HEIGHT;
        goal.rise = spawn_at(SPAWN_SPRING, x, y) ? SPRING_RISE : MAX_RISE;
        goal.target_dist = dist[target];
      } else if (!pt->progress_failed) {
        choice = CHOSE_PROGRESS;
        goal.kind = GOAL_PROGRESS;
        goal.target_dist = dist_at(st, x, y);
        depth = 8 * 120 / MACRO;
        beam = options->beam * 2;
      } else if (pt->waits < MAX_WAITS) {
        /* Nothing works from here for now: wait a second, safely, for
           things to move. */
        choice = CHOSE_WAIT;
        goal = (Goal){.kind = GOAL_HOLD,
                      .until = g->time + 1.0f,
                      .hold_x = g->player.x + PW / 2,
                      .hold_y = g->player.y + PH};
        depth = 3 * 120 / MACRO;
      } else {
        goal.kind = -1;
      }
    }

    int count = 0;
    bool ok = (int)goal.kind >= 0 &&
              search(g, &goal, beam, depth, found, &count, &reached_game);
    if (ok) {
      chosen[top] = choice;
      Point *nx = &points[top + 1];
      if (nx->game == NULL) {
        nx->game = malloc(sizeof(Game));
        if (nx->game == NULL) {
          result.failure = "out of memory";
          break;
        }
      }
      Game *keep = nx->game;
      *nx = (Point){.game = keep, .steps = pt->steps + count * MACRO};
      copy_game(keep, &reached_game);
      for (int d = 0; d < count; d++) {
        for (int s = 0; s < MACRO; s++) {
          inputs[pt->steps + d * MACRO + s] = ACTIONS[found[d]];
        }
      }
      top++;
      result.depth += count;
      won = keep->status == GAME_WON;
      if (options->trace != NULL) {
        options->trace(nx->steps, dist_at(game_state(keep), x, y), keep, top);
      }
      continue;
    }

    /* That failed: mark it, and if nothing is left here, go back. */
    if (choice >= 0 && pt->banned_count < MAX_BANNED) {
      pt->banned[pt->banned_count++] = choice;
      continue;
    }
    if (choice == CHOSE_SPECIAL && (int)goal.kind >= 0) {
      pt->special_failed = true;
      continue;
    }
    if (choice == CHOSE_PROGRESS) {
      pt->progress_failed = true;
      continue;
    }
    if (choice == CHOSE_WAIT && (int)goal.kind >= 0) {
      pt->waits = MAX_WAITS;
      continue;
    }
    if (top == 0 || ++backtracks > MAX_BACKTRACKS) {
      result.failure = top == 0 ? "no way through without being hurt"
                                : "gave up after trying many ways";
      break;
    }
    top--;
    Point *back = &points[top];
    int c = chosen[top];
    if (c >= 0 && back->banned_count < MAX_BANNED) {
      back->banned[back->banned_count++] = c;
    } else if (c == CHOSE_WAIT) {
      back->waits++;
    } else if (c == CHOSE_SPECIAL) {
      back->special_failed = true;
    } else if (c == CHOSE_PROGRESS) {
      back->progress_failed = true;
    } else {
      back->waits = MAX_WAITS;
      back->banned_count = MAX_BANNED;
    }
  }

  if (won) {
    result.steps = points[top].steps;
  } else {
    result.partial_steps = points[top].steps;
  }
  return result;
}
