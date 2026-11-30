#ifndef PLATFORMER_GAME_H
#define PLATFORMER_GAME_H

#include "level.h"

#include <stdbool.h>

/* The simulation runs in fixed steps of GAME_DT seconds. Positions are in
   pixels, with one tile TILE_SIZE pixels wide, y pointing down. */

#define GAME_DT (1.0f / 120.0f)

enum {
  GAME_MAX_ENTITIES = LEVEL_MAX_SPAWNS,
  GAME_MAX_EVENTS = 64,
  GAME_MAX_HP = 3,
  PLAYER_WIDTH = 12,
  PLAYER_HEIGHT = 17,
};

/* Points for each thing the player does. */
enum {
  SCORE_COIN = 10,
  SCORE_FOOD = 50,
  SCORE_STOMP = 100,
  SCORE_GEM = 500,
};

/* Seconds the game stays in GAME_DEAD before the player respawns. */
#define GAME_RESPAWN_DELAY 1.25f

typedef struct {
  bool left;
  bool right;
  bool up;
  bool down;
  /* Held, not pressed: the game finds presses itself. */
  bool jump;
} GameInput;

typedef enum {
  ENT_COIN,
  ENT_GEM,
  ENT_HEART,
  ENT_KEY,
  ENT_FOOD,
  ENT_SPRING,
  ENT_CHECKPOINT,
  ENT_DOOR,
  ENT_WALKER,
  ENT_SPIKY,
  ENT_BAT,
  ENT_SAW,
  ENT_PLATFORM_H,
  ENT_PLATFORM_V,
  ENT_DECOR,
} EntityType;

typedef struct {
  EntityType type;
  bool alive;
  /* An enemy that was stomped stays for a moment, flattened. */
  bool dying;
  float x;
  float y;
  float w;
  float h;
  float vx;
  float vy;
  float home_x;
  float home_y;
  /* Seconds since spawn, for animation. */
  float t;
  /* Counts down: a spring's bounce, a dying enemy's remaining time. */
  float timer;
  int dir;
  /* Tile position it spawned at, for picking sprites. */
  int tx;
  int ty;
  /* Gem slot, or whether a checkpoint is the active one. */
  int index;
} Entity;

typedef struct {
  float x;
  float y;
  float vx;
  float vy;
  int facing;
  int hp;
  bool on_ground;
  bool climbing;
  bool in_water;
  /* Index of the moving platform the player stands on, or -1. */
  int platform;
  float coyote;
  float jump_buffer;
  float invulnerable;
  /* Set while rising from a jump, so releasing jump cuts it short. */
  bool jumping;
  bool jump_held;
  /* Seconds spent walking, for the walk animation. */
  float walk_time;
} Player;

typedef enum {
  GAME_PLAYING,
  GAME_DEAD,
  GAME_WON,
  /* Out of lives: the level has to be started again. */
  GAME_OVER,
} GameStatus;

typedef enum {
  EVENT_JUMP,
  EVENT_LAND,
  EVENT_COIN,
  EVENT_GEM,
  EVENT_HEART,
  EVENT_KEY,
  EVENT_FOOD,
  EVENT_UNLOCK,
  EVENT_BOX,
  EVENT_STOMP,
  EVENT_HURT,
  EVENT_DIE,
  EVENT_RESPAWN,
  EVENT_SPRING,
  EVENT_CHECKPOINT,
  EVENT_SPLASH,
  EVENT_WIN,
  EVENT_GAME_OVER,
} EventType;

typedef struct {
  EventType type;
  float x;
  float y;
} GameEvent;

typedef struct {
  /* A copy of the level whose tiles change as boxes are hit and locks open. */
  Level level;
  Player player;
  Entity entities[GAME_MAX_ENTITIES];
  int entity_count;
  GameStatus status;
  float status_time;
  /* Seconds of play, stopped once the level is won. */
  float time;
  int coins;
  int score;
  int keys;
  unsigned gems;
  int deaths;
  /* Lives left, or -1 for unlimited (the default). */
  int lives;
  float respawn_x;
  float respawn_y;
  /* Events from the latest step only. */
  GameEvent events[GAME_MAX_EVENTS];
  int event_count;
} Game;

void game_init(Game *game, const Level *level);

/* Gives the player lives lives for the level; when the last is lost the
   game ends in GAME_OVER instead of respawning. -1 means unlimited. */
void game_set_lives(Game *game, int lives);

void game_step(Game *game, const GameInput *input);

Tile game_tile(const Game *game, int x, int y);

int game_gems_collected(const Game *game);

#endif
