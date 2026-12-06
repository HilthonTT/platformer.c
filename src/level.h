#ifndef PLATFORMER_LEVEL_H
#define PLATFORMER_LEVEL_H

#include <stdbool.h>

/* A level is a short header followed by a text map, one character per tile:

     title: Green Hills
     theme: grass
     par: 30
     ---
     #  ground          B  block           =  one-way platform
     H  ladder          ^  spikes          ~  water
     ?  coin box        L  locked block    !  stops moving platforms
     P  player start    D  exit door       c  checkpoint
     o  coin            $  gem             +  heart
     k  key             f  food            S  spring
     w  walker          x  spiky walker    b  bat
     g  spike ball      M  moving platform (horizontal, 3 tiles wide)
     V  moving platform (vertical)         *  decoration
     m  mushroom cap (one-way platform)    &  heart box
     C  crusher       h  hopper            W  big walker (two stomps)
     l  lever         u  button
     T  turret: fires at the player along its row
     R  red walker: charges along its row      G  ghost: drifts after the
     J  pumpkin: rolls at the player when near    player while unwatched
     F  flame jet: a floor vent that bursts into flame now and then
     v  icicle: falls from the ceiling on the player passing below
     [  red switch block: solid until a lever or button is used
     ]  blue switch block: open until a lever or button is used
     %  fake wall: looks like ground, but the player walks through it
     E  secret exit: a hidden door that also unlocks a bonus level
     K  boss: the Stone King, who guards the level
     d  diver bird: hovers, then swoops at the player below it
     p  fish: leaps out of the water now and then
     a  wall crawler: creeps around walls, floors and ceilings
     s  snowball: rolls along, growing; a big one takes two stomps
     Q  mimic: looks like a coin box, and bites
     space or .  empty

   par, optional, is the time in seconds a finish earns a gold medal in.
   secret, optional, is the file name (without .txt) of the built-in bonus
   level that the secret exit unlocks.

   Rows may differ in length; short rows are padded with empty tiles.

   A second '---' line may follow the map, then the back layer: scenery
   drawn behind the map that nothing collides with, row for row and column
   for column over the map above it:

     #  ground          @  leaves          %  leaf clump
     I  tree trunk      i  thin trunk      -  branch
     p  pipe            Z  waterfall       j  chain
     <  sign (left)     >  sign (right)    n  notice board
     F  fence           X  crate           *  decoration
     ,  sprout          ;  tall grass      t  pine
     y  cactus          r  red mushroom    q  tan mushroom
     e  snowman         v  bones
     1-9, 0, A-E, G  the theme's props of several tiles, drawn with their
                     bottom-left on the cell (see render.c)
     space or .  empty */

enum {
  TILE_SIZE = 18,
  LEVEL_MAX_WIDTH = 320,
  LEVEL_MAX_HEIGHT = 48,
  LEVEL_MAX_SPAWNS = 1024,
  LEVEL_TITLE_MAX = 48,
  LEVEL_MAX_GEMS = 8,
  /* The longest par time, in seconds. */
  LEVEL_MAX_PAR = 3599,
};

typedef enum {
  TILE_EMPTY,
  TILE_GROUND,
  TILE_BLOCK,
  TILE_PLATFORM,
  TILE_LADDER,
  TILE_SPIKES,
  TILE_WATER,
  TILE_BOX,
  TILE_BOX_EMPTY,
  TILE_LOCK,
  TILE_STOP,
  TILE_MUSHROOM,
  TILE_BOX_HEART,
  TILE_BOX_HEART_EMPTY,
  /* Switch blocks: the red ones start solid and the blue ones open, and a
     lever or button swaps them. */
  TILE_RED_SOLID,
  TILE_RED_OPEN,
  TILE_BLUE_SOLID,
  TILE_BLUE_OPEN,
  /* A fake wall, drawn as ground until the player finds it, and after. */
  TILE_FAKE,
  TILE_FAKE_SEEN,
} Tile;

typedef enum {
  THEME_GRASS,
  THEME_SAND,
  THEME_SNOW,
  THEME_FARM,
  THEME_CANDY,
  THEME_FACTORY,
  THEME_CASTLE,
  THEME_COUNT,
} Theme;

typedef enum {
  SPAWN_COIN,
  SPAWN_GEM,
  SPAWN_HEART,
  SPAWN_KEY,
  SPAWN_FOOD,
  SPAWN_SPRING,
  SPAWN_CHECKPOINT,
  SPAWN_DOOR,
  SPAWN_WALKER,
  SPAWN_SPIKY,
  SPAWN_BAT,
  SPAWN_SAW,
  SPAWN_PLATFORM_H,
  SPAWN_PLATFORM_V,
  SPAWN_DECOR,
  SPAWN_CRUSHER,
  SPAWN_HOPPER,
  SPAWN_BIG_WALKER,
  SPAWN_LEVER,
  SPAWN_BUTTON,
  SPAWN_TURRET,
  SPAWN_RED_WALKER,
  SPAWN_GHOST,
  SPAWN_PUMPKIN,
  SPAWN_FLAME,
  SPAWN_ICICLE,
  SPAWN_SECRET_DOOR,
  SPAWN_BOSS,
  SPAWN_DIVER,
  SPAWN_FISH,
  SPAWN_CRAWLER,
  SPAWN_SNOWBALL,
  SPAWN_MIMIC,
} SpawnType;

typedef struct {
  SpawnType type;
  int x;
  int y;
} Spawn;

typedef struct {
  char title[LEVEL_TITLE_MAX];
  Theme theme;
  /* Seconds for a gold medal, or 0 for a level without medals. */
  int par;
  /* The bonus level the secret exit unlocks, or "" for none. */
  char secret[LEVEL_TITLE_MAX];
  int width;
  int height;
  unsigned char tiles[LEVEL_MAX_HEIGHT][LEVEL_MAX_WIDTH];
  /* The back layer, one level character per cell, 0 where it is empty. */
  char back[LEVEL_MAX_HEIGHT][LEVEL_MAX_WIDTH];
  bool has_back;
  Spawn spawns[LEVEL_MAX_SPAWNS];
  int spawn_count;
  int start_x;
  int start_y;
  int gem_count;
  int coin_count;
} Level;

/* Parses text into level. On failure returns false and points err at a
   static message. */
bool level_parse(Level *level, const char *text, const char **err);

/* Like level_parse, for a level being edited: a map without a start or a
   door, or empty, is accepted (start_x and start_y are -1 without a start),
   and trailing blank rows are kept. */
bool level_parse_draft(Level *level, const char *text, const char **err);

/* The tile at (x, y). Outside the map the sides are solid walls and the top
   and bottom are open, so the player can jump above the map and fall out of
   it. */
Tile level_tile(const Level *level, int x, int y);

/* The map character for cell (x, y): the player start, an object, or the
   tile there, in that order. ' ' outside the map. */
char level_cell_char(const Level *level, int x, int y);

/* Writes level back as level text that level_parse reads to the same level.
   Returns false if it does not fit in size bytes. */
bool level_format(const Level *level, char *out, int size);

/* The back layer's character at (x, y), or ' ' where it is empty or
   outside the map. */
char level_back_char(const Level *level, int x, int y);

/* Whether c is a character the back layer may hold. */
bool level_back_char_valid(char c);

/* Whether c is a map character for an object, one of the level's spawns
   (not the player start), which count toward LEVEL_MAX_SPAWNS. */
bool level_char_is_object(char c);

bool tile_is_solid(Tile tile);

/* A tile the player can stand on but pass up through. Not ladders, whose
   top rung only is one-way. */
bool tile_is_one_way(Tile tile);

/* A medal for a finishing time: gold within the level's par time, silver
   within one and a half times it, bronze within twice it. */
typedef enum {
  MEDAL_NONE,
  MEDAL_BRONZE,
  MEDAL_SILVER,
  MEDAL_GOLD,
} Medal;

/* The medal a finish in time_ms earns for a level with par seconds; none if
   par is 0. */
Medal medal_for_time(int par, int time_ms);

/* The slowest finish, in milliseconds, that earns medal for a level with par
   seconds, or 0 for MEDAL_NONE or no par. */
int medal_time_ms(int par, Medal medal);

const char *theme_name(Theme theme);

bool theme_from_name(const char *name, Theme *out);

#endif
