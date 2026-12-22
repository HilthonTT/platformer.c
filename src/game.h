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
  SCORE_BIG_STOMP = 250,
  SCORE_GEM = 500,
  SCORE_SHOT = 50,
  SCORE_BOSS_HIT = 1000,
  SCORE_BOSS = 5000,
  /* Stomps in a row without landing double the points, up to this many
     times the first. */
  SCORE_COMBO_MAX = 16,
};

/* Seconds a turret glows before it fires. */
#define GAME_TURRET_WARN 0.55f

/* A flame jet's cycle: off, sputtering as a warning, then alight. */
#define GAME_FLAME_OFF 1.6f
#define GAME_FLAME_WARN 0.5f
#define GAME_FLAME_ON 1.1f

/* Seconds a button keeps the switch blocks swapped. */
#define GAME_BUTTON_TIME 5.0f

/* The boss's hit points, and seconds it takes to fall apart once beaten. */
#define GAME_BOSS_HP 3
#define GAME_BOSS_DEFEAT 1.6f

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
  /* An angry block that drops on the player passing below it, then rises
     back. It can be stood on but not stomped. */
  ENT_CRUSHER,
  /* Hops along, turning at walls and ledges. */
  ENT_HOPPER,
  /* A walker that takes two stomps. */
  ENT_BIG_WALKER,
  /* A lever swaps the switch blocks for good each time the player touches
     it, a button for GAME_BUTTON_TIME seconds. In a level without switch
     blocks they are scenery that flips or clicks. */
  ENT_LEVER,
  ENT_BUTTON,
  /* Sits still, turns to face the player and, when they are in range along
     its row, glows for a moment and fires a shot. It can be stomped. */
  ENT_TURRET,
  /* A walker that charges when it sees the player along its row. */
  ENT_RED_WALKER,
  /* Floats after the player through walls, but holds still while they face
     it. It can be stomped. */
  ENT_GHOST,
  /* Sits still until the player comes near, then rolls at them, off ledges
     too. It can be stomped. */
  ENT_PUMPKIN,
  /* A vent in the floor that sputters, then shoots a flame two tiles high,
     over and over. */
  ENT_FLAME,
  /* Hangs from a ceiling, shakes when the player passes below, falls and
     shatters, and grows back a few seconds later. */
  ENT_ICICLE,
  /* A door like ENT_DOOR, usually hidden, that also unlocks a bonus
     level. */
  ENT_SECRET_DOOR,
  /* The Stone King: wakes when the player comes near, then leaps at them,
     sending a shockwave each way along the floor where it lands. Dazed for
     a moment after its last leap, it can be stomped; GAME_BOSS_HP stomps
     beat it, and it drops a key. Elsewhere it hurts, but landing on it
     while it is not dazed only bounces the player off. */
  ENT_BOSS,
  /* Hovers until the player is below it and in sight, cries out, then
     swoops in a straight line at where they stood and flies back home. It
     can be stomped. */
  ENT_DIVER,
  /* Waits under water and leaps straight up out of it now and then. It can
     be stomped. */
  ENT_FISH,
  /* Creeps along the surface it clings to, around corners, over floors,
     walls and ceilings alike. It cannot be stomped. */
  ENT_CRAWLER,
  /* Rolls along, growing as it goes and rolling faster the bigger it is.
     Off a ledge it falls. A big one shrinks back when stomped, a small one
     is beaten. */
  ENT_SNOWBALL,
  /* Looks like a coin box. Bumping into it wakes it, with a bite, and then
     it hops after the player. It can be stomped, and drops a coin. */
  ENT_MIMIC,
  /* A turret's shot: flies straight until it hits a wall or goes far. It
     hurts, but can be stomped from above. Not in level files, so it comes
     after every type that is. */
  ENT_SHOT,
  /* A boss's shockwave: runs along the floor until it meets a wall or a
     ledge. It hurts and cannot be stomped, so it has to be jumped. */
  ENT_WAVE,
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
  /* Gem slot, whether a checkpoint is the active one or a lever is pulled,
     a crusher's state, a big walker's stomps left, whether a turret is
     about to fire, a red walker is charging, a ghost is shy or a pumpkin is
     awake, or a flame jet's or icicle's state. */
  int index;
  /* Whether the player overlapped it in the last step. */
  bool touching;
  /* A boss's hit points left, and leaps left before it is dazed. */
  int hp;
  int count;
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
  /* Set by a jump off a ladder until it stops rising or up is let go:
     holding up does not grab the ladder again before then. */
  bool ladder_jump;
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
  /* The side of a wall the player is sliding down, -1 left or 1 right, or
     0; and seconds left to jump off the wall last touched. */
  int wall_slide;
  int wall_side;
  float wall_coyote;
  /* The side of the wall last jumped from, until the player lands: a wall
     jump has to push off the other wall, so a shaft can be climbed but not
     a single wall. */
  int wall_jumped;
  /* Seconds after a wall jump during which running is ignored, so the
     push carries the player away from the wall. */
  float wall_lock;
  /* Enemies stomped since the player last stood on something. */
  int combo;
  /* 0 to 1: how squashed the player is from landing, for drawing; it
     springs back in a fraction of a second. */
  float squash;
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
  /* A crusher hit the ground. */
  EVENT_CRUSH,
  /* A lever or button was touched. */
  EVENT_SWITCH,
  /* A heart box was hit and let out a heart. */
  EVENT_HEART_BOX,
  /* The player pushed off a wall; x and y are on the wall. */
  EVENT_WALL_JUMP,
  /* A turret started glowing, about to fire. */
  EVENT_TURRET_WARN,
  /* A turret fired; x and y are at its muzzle. */
  EVENT_SHOOT,
  /* A shot hit a wall and broke. */
  EVENT_SHOT_BREAK,
  /* A pumpkin woke up, a flame jet lit, an icicle began to shake or broke
     on the ground. */
  EVENT_PUMPKIN_WAKE,
  EVENT_FLAME,
  EVENT_ICICLE_SHAKE,
  EVENT_ICICLE_BREAK,
  /* The switch blocks swapped; value is 1 if the red ones are now open. */
  EVENT_SWAP,
  /* A second of a button's time went by; value is the whole seconds
     left. */
  EVENT_TICK,
  /* A fake wall was found, or the secret exit reached. */
  EVENT_SECRET,
  /* The boss woke, landed a leap, was stomped (value is its hit points
     left), or was beaten. */
  EVENT_BOSS_WAKE,
  EVENT_BOSS_SLAM,
  EVENT_BOSS_HIT,
  EVENT_BOSS_DEFEAT,
  /* The player bounced off the boss while it was not dazed. */
  EVENT_CLANK,
  /* A diver bird spotted the player and is about to swoop. */
  EVENT_DIVE,
  /* A mimic woke up and bit. */
  EVENT_BITE,
} EventType;

typedef struct {
  EventType type;
  float x;
  float y;
  /* For EVENT_STOMP, the points it scored; see the event for others; 0
     otherwise. */
  int value;
  /* For EVENT_STOMP, the stomps in a row so far; 0 otherwise. */
  int combo;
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
  /* The box the player last hit from below, and seconds since, for the
     bump it makes. */
  int bump_x;
  int bump_y;
  float bump_time;
  /* Whether the level has switch blocks, whether the red ones are open
     (swapped from the start), and seconds left before a button's swap
     ends, or 0. */
  bool has_switches;
  bool swapped;
  float switch_timer;
  /* Fake walls found. */
  int secrets;
  /* Set when the level was won through its secret exit. */
  bool secret_exit;
  /* The boss whose fight is on, for its health bar, or -1. */
  int boss;
  /* Set by the editor, so fake walls show what they are. */
  bool show_secrets;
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
