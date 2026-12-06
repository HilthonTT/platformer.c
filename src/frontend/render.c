#include "render.h"

#include "ghost.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

static const float T = (float)TILE_SIZE;

/* ---- How each theme looks ---- */

/* Pieces of something drawn from a grid of cells, chosen by which
   neighbours belong to it: rows {lone row, top, middle, bottom}, and in each
   {lone column, left, middle, right}. */
typedef struct {
  int single[4];
  int top[4];
  int middle[4];
  int bottom[4];
} Autotile;

/* A tree: thick and thin trunks, branches and leaf clumps. */
typedef struct {
  /* Thick trunk: under leaves, plain, with a branch to the right, with a
     branch to the left. */
  int top;
  int middle;
  int branch_right;
  int branch_left;
  /* Thin trunk: at its top, plain, with a branch to the left. */
  int thin_top;
  int thin_middle;
  int thin_branch;
  /* Branch: its left end, middle, right end; a leaf clump alone and at the
     end of a branch. */
  int branch[3];
  int clump;
  int clump_branch;
} TreeArt;

/* A pipe: {left end, middle, right end}, {top, middle, bottom}, corners
   joining {right and down, left and down, right and up, left and up}, and a
   joint that replaces some middles. */
typedef struct {
  int across[3];
  int down[3];
  int corner[4];
  int joint_across;
  int joint_down;
} PipeArt;

/* Water: its surface and body, two columns of waterfall pieces {top,
   middle, bottom}, and the surface where a waterfall lands. */
typedef struct {
  int top;
  int body;
  int fall[2][3];
  int splash;
} WaterArt;

/* A prop of several tiles, drawn with its bottom-left on the cell that
   holds it. Tiles run row by row from the top; -1 leaves a cell empty. */
typedef struct {
  const char *name;
  int w;
  int h;
  int tiles[12];
} Stamp;

enum { STAMP_MAX = 16 };

/* The characters that place a theme's stamps, in the order of its list. */
static const char STAMP_KEYS[] = "1234567890ABCDEG";

typedef struct {
  Sheet terrain;
  Autotile ground;
  /* Back-layer ground: drawn darker, and from another set in some
     themes. */
  Sheet back_terrain;
  Autotile back_ground;
  /* Whether the plain dirt fills of the tiles sheet suit the ground. */
  bool dirt_fills;
  /* Blocks: a few single blocks for strips and lone blocks, and the
     top-left of the 3x3 frame for larger groups. */
  Sheet blocks;
  int block_single[3];
  int block_frame;
  /* Background columns and tint. */
  int sky_column;
  int sky_columns;
  Color sky_tint;
  /* Tint of the near hills, the clouds and the back layer's ground. */
  Color hills_tint;
  Color cloud_tint;
  Color back_tint;
  Sheet water_sheet;
  WaterArt water;
  Color water_tint;
  Sheet decor_sheet;
  int decor[28];
  int decor_count;
  /* One-way platform: {single, left, middle, right}. */
  Sheet platform_sheet;
  int platform[4];
  /* Moving platforms: {left, middle, right}, sideways and up and down. */
  Sheet mover_sheet;
  int mover[3];
  int mover_v[3];
  /* Mushroom caps {single, left, middle, right} and the stem {top, middle,
     bottom}. */
  Sheet mushroom_sheet;
  int mushroom[4];
  int stem[3];
  Sheet leaf_sheet;
  Autotile leaves;
  Sheet tree_sheet;
  TreeArt tree;
  Sheet pipe_sheet;
  PipeArt pipe;
  /* Chain: {top, middle, other middle, bottom}. */
  Sheet chain_sheet;
  int chain[4];
  /* Ladder: {top rung, rung, other rung}. */
  Sheet ladder_sheet;
  int ladder[3];
  Sheet stamp_sheet;
  Stamp stamps[STAMP_MAX];
  int stamp_count;
  /* Floating specks: 0 none, 1 snow, 2 embers, 3 leaves, 4 dust,
     5 sparkles. */
  int specks;
  Color speck_color;
} ThemeArt;

/* clang-format versions disagree on how to lay out braces in macros. */
// clang-format off
#define MAIN_TOP(row) {row + 0, row + 1, row + 2, row + 3}
#define DIRT_MIDDLE {120, 121, 122, 123}
#define DIRT_BOTTOM {140, 141, 142, 143}
#define GRASS_GROUND {MAIN_TOP(0), MAIN_TOP(20), DIRT_MIDDLE, DIRT_BOTTOM}
#define SAND_GROUND {MAIN_TOP(40), MAIN_TOP(60), DIRT_MIDDLE, DIRT_BOTTOM}
#define SNOW_GROUND {MAIN_TOP(80), MAIN_TOP(100), DIRT_MIDDLE, DIRT_BOTTOM}
#define EXPANSION_GROUND(c) {{c + 0, c + 1, c + 2, c + 3}, \
    {c + 16, c + 17, c + 18, c + 19}, {c + 32, c + 33, c + 34, c + 35}, \
    {c + 48, c + 49, c + 50, c + 51}}
#define STONE_GROUND {{3, 3, 3, 3}, {3, 27, 28, 29}, {3, 36, 37, 38}, \
    {3, 45, 46, 47}}
#define GREEN_LEAVES SHEET_TILES, {{16, 77, 78, 79}, {36, 17, 18, 19}, \
    {56, 37, 38, 39}, {76, 57, 58, 59}}
#define OAK_TREE SHEET_TILES, {97, 137, 138, 117, 96, 116, 136, \
    {118, 119, 139}, 98, 99}
#define BLUE_PIPE SHEET_TILES, {{132, 133, 134}, {95, 115, 135}, \
    {93, 94, 113, 114}, 133, 115}
#define CLEAR_WATER SHEET_TILES, {33, 73, {{34, 54, 74}, {35, 55, 75}}, 53}
#define POLE_CHAIN SHEET_TILES, {69, 89, 89, 109}
#define WOOD_LADDER SHEET_TILES, {51, 71, 71}
#define WOOD_PLATFORM SHEET_TILES, {47, 48, 49, 50}
#define PLANK_PLATFORM SHEET_TILES, {146, 48, 49, 50}
#define SLAB_PLATFORM SHEET_TILES, {147, 48, 49, 50}
#define CLOUD_MOVER SHEET_TILES, {153, 154, 155}, {153, 154, 155}
#define WOOD_MOVER SHEET_TILES, {48, 49, 50}, {48, 49, 50}
#define RED_MUSHROOM SHEET_TILES, {12, 12, 13, 15}, {32, 52, 72}
#define OPAQUE {255, 255, 255, 255}

/* Props of the main tiles sheet, for the themes drawn from it. */
#define MAIN_STAMPS SHEET_TILES, { \
    {"Pole", 1, 3, {69, 89, 109}}, \
    {"Bar", 3, 1, {90, 91, 92}}, \
    {"Flag", 1, 2, {112, 131}}, \
    {"Crates", 1, 2, {26, 6}}, \
    {"Hanging ring", 1, 1, {70}}, \
    {"Big pipe", 2, 2, {93, 94, 113, 114}}, \
    {"Pipe run", 3, 1, {132, 133, 134}}, \
    {"Cloud", 3, 1, {153, 154, 155}}, \
    {"Small cloud", 1, 1, {156}}, \
    {"Ledges", 2, 1, {146, 147}}, \
    {"Loose links", 2, 1, {7, 8}}, \
    {"Mushrooms", 2, 1, {128, 129}}, \
    {"Shrubs", 3, 1, {124, 125, 124}}, \
    {"Lantern post", 1, 2, {111, 131}}, \
    {"Chimney", 1, 2, {110, 130}}, \
    {"Snowmen", 2, 1, {145, 144}}, \
  }, 16
// clang-format on

static const ThemeArt THEMES[THEME_COUNT] =
    {
        [THEME_GRASS] =
            {
                .terrain = SHEET_TILES,
                .ground = GRASS_GROUND,
                .back_terrain = SHEET_TILES,
                .back_ground = GRASS_GROUND,
                .dirt_fills = true,
                .blocks = SHEET_BLOCKS_ROCK,
                .block_single = {3, 12, 22},
                .block_frame = 27,
                .sky_column = 0,
                .sky_columns = 4,
                .sky_tint = OPAQUE,
                .hills_tint = {196, 226, 214, 255},
                .cloud_tint = {255, 255, 255, 210},
                .water_tint = {255, 255, 255, 210},
                .water_sheet = CLEAR_WATER,
                .decor_sheet = SHEET_TILES,
                .decor = {124, 125, 126, 128, 125, 124, 129},
                .decor_count = 7,
                .platform_sheet = WOOD_PLATFORM,
                .mover_sheet = CLOUD_MOVER,
                .mushroom_sheet = RED_MUSHROOM,
                .leaf_sheet = GREEN_LEAVES,
                .tree_sheet = OAK_TREE,
                .pipe_sheet = BLUE_PIPE,
                .chain_sheet = POLE_CHAIN,
                .ladder_sheet = WOOD_LADDER,
                .stamp_sheet = MAIN_STAMPS,
                .specks = 3,
                .speck_color = {120, 200, 110, 255},
            },
        [THEME_SAND] =
            {
                .terrain = SHEET_TILES,
                .ground = SAND_GROUND,
                .back_terrain = SHEET_TILES,
                .back_ground = SAND_GROUND,
                .dirt_fills = true,
                .blocks = SHEET_BLOCKS_SAND,
                .block_single = {3, 5, 14},
                .block_frame = 57,
                .sky_column = 4,
                .sky_columns = 2,
                .sky_tint = OPAQUE,
                .hills_tint = {236, 200, 170, 255},
                .cloud_tint = {255, 244, 230, 190},
                .water_tint = {255, 255, 255, 210},
                .water_sheet = CLEAR_WATER,
                .decor_sheet = SHEET_TILES,
                .decor = {127, 124, 127, 129, 144},
                .decor_count = 5,
                .platform_sheet = WOOD_PLATFORM,
                .mover_sheet = WOOD_MOVER,
                .mushroom_sheet = RED_MUSHROOM,
                .leaf_sheet = GREEN_LEAVES,
                .tree_sheet = OAK_TREE,
                .pipe_sheet = BLUE_PIPE,
                .chain_sheet = POLE_CHAIN,
                .ladder_sheet = WOOD_LADDER,
                .stamp_sheet = MAIN_STAMPS,
                .specks = 4,
                .speck_color = {240, 210, 160, 255},
            },
        [THEME_SNOW] =
            {
                .terrain = SHEET_TILES,
                .ground = SNOW_GROUND,
                .back_terrain = SHEET_TILES,
                .back_ground = SNOW_GROUND,
                .dirt_fills = true,
                .blocks = SHEET_BLOCKS_MARBLE,
                .block_single = {3, 13, 23},
                .block_frame = 30,
                .sky_column = 0,
                .sky_columns = 4,
                .sky_tint = {214, 228, 255, 255},
                .hills_tint = {200, 214, 240, 255},
                .cloud_tint = {240, 246, 255, 220},
                .back_tint = {178, 190, 228, 255},
                .water_tint = {230, 240, 255, 210},
                .water_sheet = CLEAR_WATER,
                .decor_sheet = SHEET_TILES,
                .decor = {145, 126, 144, 126},
                .decor_count = 4,
                .platform_sheet = SLAB_PLATFORM,
                .mover_sheet = CLOUD_MOVER,
                .mushroom_sheet = RED_MUSHROOM,
                .leaf_sheet = GREEN_LEAVES,
                .tree_sheet = OAK_TREE,
                .pipe_sheet = BLUE_PIPE,
                .chain_sheet = POLE_CHAIN,
                .ladder_sheet = WOOD_LADDER,
                .stamp_sheet = MAIN_STAMPS,
                .specks = 1,
                .speck_color = {255, 255, 255, 255},
            },
        [THEME_FARM] =
            {
                .terrain = SHEET_FARM,
                .ground = EXPANSION_GROUND(0),
                .back_terrain = SHEET_FARM,
                .back_ground = EXPANSION_GROUND(0),
                .blocks = SHEET_BLOCKS_SAND,
                .block_single = {4, 11, 20},
                .block_frame = 54,
                .sky_column = 4,
                .sky_columns = 2,
                .sky_tint = {255, 236, 214, 255},
                .hills_tint = {240, 190, 150, 255},
                .cloud_tint = {255, 240, 220, 200},
                .water_tint = {255, 255, 255, 210},
                .water_sheet = CLEAR_WATER,
                .decor_sheet = SHEET_FARM,
                .decor = {4,  5,  11, 26,  27,  42,  43,  54, 55,
                          56, 57, 58, 59,  72,  73,  74,  75, 88,
                          89, 90, 91, 104, 105, 106, 107, 9},
                .decor_count = 26,
                .platform_sheet = PLANK_PLATFORM,
                .mover_sheet = SHEET_FARM,
                .mover = {6, 7, 8},
                .mover_v = {6, 7, 8},
                .mushroom_sheet = RED_MUSHROOM,
                .leaf_sheet = SHEET_FARM,
                .leaves = {{12, 61, 62, 63},
                           {28, 13, 14, 15},
                           {44, 29, 30, 31},
                           {60, 45, 46, 47}},
                .tree_sheet = SHEET_FARM,
                .tree = {77, 109, 110, 93, 76, 92, 108, {94, 95, 111}, 78, 79},
                .pipe_sheet = BLUE_PIPE,
                .chain_sheet = POLE_CHAIN,
                .ladder_sheet = WOOD_LADDER,
                .stamp_sheet = SHEET_FARM,
                .stamps =
                    {
                        {"Sunflower", 1, 2, {20, 36}},
                        {"Shovel", 1, 2, {21, 37}},
                        {"Hay bale", 3, 1, {6, 7, 8}},
                        {"Haystack", 2, 1, {24, 25}},
                        {"Greenhouse",
                         4,
                         3,
                         {64, 65, 66, 67, 80, 81, 82, 83, 96, 97, 98, 99}},
                        {"Glasshouse",
                         4,
                         3,
                         {68, 69, 70, 71, 84, 85, 86, 87, 100, 101, 102, 103}},
                        {"Cold frame", 2, 2, {22, 23, 52, 53}},
                        {"Planter", 4, 1, {38, 39, 40, 41}},
                        {"Hay rolls", 2, 1, {9, 10}},
                        {"Pumpkins", 2, 1, {4, 5}},
                        {"Bucket and can", 2, 1, {27, 26}},
                        {"Crops", 3, 1, {57, 58, 59}},
                        {"Seedlings", 3, 1, {72, 88, 104}},
                        {"Wheat", 3, 1, {74, 90, 106}},
                        {"Greens", 3, 1, {73, 89, 105}},
                        {"Cabbages", 2, 1, {54, 55}},
                    },
                .stamp_count = 16,
                .specks = 3,
                .speck_color = {240, 150, 60, 255},
            },
        [THEME_CANDY] =
            {
                .terrain = SHEET_FOOD,
                .ground = EXPANSION_GROUND(4),
                .back_terrain = SHEET_FOOD,
                .back_ground = EXPANSION_GROUND(0),
                .blocks = SHEET_BLOCKS_MARBLE,
                .block_single = {5, 15, 24},
                .block_frame = 60,
                .sky_column = 4,
                .sky_columns = 2,
                .sky_tint = {255, 200, 230, 255},
                .hills_tint = {250, 170, 200, 255},
                .cloud_tint = {255, 236, 246, 220},
                .water_tint = {255, 220, 240, 210},
                .water_sheet = CLEAR_WATER,
                .decor_sheet = SHEET_FOOD,
                .decor = {13, 14, 15, 42, 43, 87, 88, 89, 90, 91, 92, 103,
                          104, 105, 106, 107, 108},
                .decor_count = 17,
                .platform_sheet = SHEET_FOOD,
                .platform = {58, 10, 11, 12},
                .mover_sheet = SHEET_FOOD,
                .mover = {26, 27, 28},
                .mover_v = {77, 78, 79},
                .mushroom_sheet = SHEET_FOOD,
                .mushroom = {58, 61, 62, 63},
                .stem = {24, 24, 24},
                .leaf_sheet = SHEET_FOOD,
                /* Cotton candy: balls, capsules two tall, and strips. */
                .leaves = {{25, 72, 73, 74},
                           {40, 72, 73, 74},
                           {56, 72, 73, 74},
                           {56, 72, 73, 74}},
                .tree_sheet = SHEET_FOOD,
                .tree = {24, 24, 24, 24, 41, 57, 57, {44, 44, 44}, 8, 9},
                .pipe_sheet = BLUE_PIPE,
                .chain_sheet = POLE_CHAIN,
                .ladder_sheet = WOOD_LADDER,
                .stamp_sheet = SHEET_FOOD,
                .stamps =
                    {
                        {"Blue candle", 1, 2, {80, 96}},
                        {"Red candle", 1, 2, {81, 97}},
                        {"Glass", 1, 2, {82, 98}},
                        {"Full glass", 1, 2, {83, 99}},
                        {"Goblet", 1, 2, {84, 100}},
                        {"Green bottle", 1, 2, {85, 101}},
                        {"Bottle", 1, 2, {86, 102}},
                        {"Lollipop", 1, 2, {8, 24}},
                        {"Orange lollipop", 1, 2, {9, 24}},
                        {"Sandwich", 3, 1, {93, 94, 95}},
                        {"Pie", 3, 1, {109, 110, 111}},
                        {"Corn dog", 3, 1, {29, 30, 31}},
                        {"Sausage", 3, 1, {45, 46, 47}},
                        {"Swiss roll", 2, 2, {59, 60, 75, 76}},
                        {"Bun", 2, 1, {64, 65}},
                        {"Iced cake", 2, 1, {68, 69}},
                    },
                .stamp_count = 16,
                .specks = 5,
                .speck_color = {255, 255, 255, 255},
            },
        [THEME_FACTORY] =
            {
                .terrain = SHEET_INDUSTRIAL,
                .ground = EXPANSION_GROUND(0),
                .back_terrain = SHEET_INDUSTRIAL,
                .back_ground = EXPANSION_GROUND(0),
                .blocks = SHEET_BLOCKS_STONE,
                .block_single = {3, 13, 22},
                .block_frame = 33,
                .sky_column = 0,
                .sky_columns = 4,
                .sky_tint = {190, 196, 214, 255},
                .hills_tint = {150, 160, 184, 255},
                .cloud_tint = {200, 200, 210, 160},
                .water_tint = {255, 255, 255, 220},
                .water_sheet = SHEET_INDUSTRIAL,
                .water = {13, 29, {{14, 30, 46}, {15, 31, 47}}, 94},
                .decor_sheet = SHEET_INDUSTRIAL,
                .decor = {9, 10, 25, 60, 61, 62, 63, 64, 65, 83},
                .decor_count = 10,
                .platform_sheet = SHEET_INDUSTRIAL,
                .platform = {25, 87, 88, 90},
                .mover_sheet = SHEET_INDUSTRIAL,
                .mover = {87, 89, 90},
                .mover_v = {103, 104, 106},
                .mushroom_sheet = SHEET_INDUSTRIAL,
                .mushroom = {38, 103, 105, 106},
                .stem = {54, 54, 70},
                .leaf_sheet = GREEN_LEAVES,
                .tree_sheet = SHEET_INDUSTRIAL,
                .tree = {37, 53, 53, 53, 36, 52, 52, {4, 5, 6}, 64, 65},
                .pipe_sheet = SHEET_INDUSTRIAL,
                .pipe = {{108, 109, 111},
                         {59, 75, 107},
                         {76, 77, 92, 93},
                         110,
                         91},
                .chain_sheet = SHEET_INDUSTRIAL,
                .chain = {8, 24, 56, 40},
                .ladder_sheet = SHEET_INDUSTRIAL,
                .ladder = {11, 43, 27},
                .stamp_sheet = SHEET_INDUSTRIAL,
                .stamps =
                    {
                        {"Warning sign", 1, 3, {42, 58, 74}},
                        {"Sign post", 1, 2, {57, 73}},
                        {"Hazard board", 1, 3, {41, 58, 74}},
                        {"Crane hook", 1, 3, {7, 23, 39}},
                        {"Long hook", 1, 3, {7, 55, 71}},
                        {"Chain hook", 1, 2, {8, 72}},
                        {"Door", 1, 2, {28, 44}},
                        {"Conveyor", 3, 2, {84, 85, 86, 100, 101, 102}},
                        {"Girder", 3, 1, {20, 21, 22}},
                        /* Braces go in the corner under a beam, beside the
                           column they lean on. */
                        {"Brace, column left", 1, 1, {80}},
                        {"Brace, column right", 1, 1, {96}},
                        {"Pulley", 1, 2, {83, 99}},
                        {"Roof", 2, 1, {66, 67}},
                        {"Outflow", 1, 1, {78}},
                        {"Barrels", 2, 1, {9, 10}},
                        {"Tower", 1, 3, {38, 54, 70}},
                    },
                .stamp_count = 16,
                .specks = 2,
                .speck_color = {255, 170, 70, 255},
            },
        [THEME_CASTLE] =
            {
                .terrain = SHEET_BLOCKS_STONE,
                .ground = STONE_GROUND,
                .back_terrain = SHEET_BLOCKS_STONE,
                .back_ground = {{3, 3, 3, 3},
                                {3, 54, 55, 56},
                                {3, 63, 64, 65},
                                {3, 72, 73, 74}},
                .blocks = SHEET_BLOCKS_STONE,
                .block_single = {5, 14, 24},
                .block_frame = 30,
                .sky_column = 6,
                .sky_columns = 2,
                .sky_tint = {170, 190, 200, 255},
                .hills_tint = {120, 140, 150, 255},
                .cloud_tint = {200, 210, 220, 150},
                .water_tint = {255, 255, 255, 210},
                .water_sheet = CLEAR_WATER,
                .decor_sheet = SHEET_TILES,
                .decor = {128, 26, 125, 6, 29, 144},
                .decor_count = 6,
                .platform_sheet = SLAB_PLATFORM,
                .mover_sheet = WOOD_MOVER,
                .mushroom_sheet = RED_MUSHROOM,
                .leaf_sheet = GREEN_LEAVES,
                .tree_sheet = OAK_TREE,
                .pipe_sheet = BLUE_PIPE,
                .chain_sheet = POLE_CHAIN,
                .ladder_sheet = WOOD_LADDER,
                .stamp_sheet = MAIN_STAMPS,
                .specks = 4,
                .speck_color = {220, 230, 240, 255},
            },
};

/* Character sheet: the first sprite of each astronaut; the next one is its
   walking frame. */
static const int SKINS[] = {0, 2, 4, 6, 9};

enum {
  SPRITE_COIN_EDGE = 152,
  SPRITE_SPIKES = 68,
  SPRITE_BOX = 10,
  SPRITE_BOX_EMPTY = 30,
  SPRITE_BOX_HEART = 11,
  SPRITE_BOX_HEART_EMPTY = 31,
  SPRITE_BOX_BUMP = 9,
  SPRITE_WATER_TOP = 33,
  SPRITE_WATER = 73,
  SPRITE_SPRING = 108,
  SPRITE_SPRING_PRESSED = 107,
  SPRITE_POLE = 131,
  SPRITE_DOOR_CAP = 110,
  SPRITE_DOOR_TOP = 130,
  SPRITE_DOOR = 150,
  SPRITE_LEVER = 64,
  SPRITE_BUTTON = 148,
  SPRITE_BUTTON_DOWN = 149,
  SPRITE_RAIL_TOP = 69,
  SPRITE_RAIL_DOWN = 89,
  SPRITE_RAIL_BOTTOM = 109,
  SPRITE_RAIL_LEFT = 90,
  SPRITE_RAIL_ACROSS = 91,
  SPRITE_RAIL_RIGHT = 92,
  SPRITE_SIGN_LEFT = 84,
  SPRITE_SIGN_RIGHT = 85,
  SPRITE_NOTICE = 86,
  SPRITE_ARROW_LEFT = 87,
  SPRITE_ARROW_RIGHT = 88,
  SPRITE_FENCE = 105,
  SPRITE_FENCE_PLAIN = 106,
  SPRITE_CLOUD_LEFT = 153,
  SPRITE_CLOUD_MIDDLE = 154,
  SPRITE_CLOUD_RIGHT = 155,
  SPRITE_CLOUD_SMALL = 156,
  SPRITE_DIGIT_SMALL = 160,
  SPRITE_DIGIT_LARGE = 170,
  SPRITE_DOT = 157,
  SPRITE_TIMES = 158,
  SPRITE_PERCENT = 159,
  CHAR_SAW = 8,
  CHAR_CRUSHER = 11,
  CHAR_CRUSHER_ANGRY = 12,
  CHAR_HOPPER = 13,
  CHAR_HOPPER_JUMP = 14,
  CHAR_SPIKY = 15,
  CHAR_WALKER = 18,
  CHAR_WALKER_FLAT = 20,
  CHAR_BIG_WALKER = 21,
  CHAR_BIG_WALKER_FLAT = 23,
  CHAR_BAT = 24,
};

static const int FOOD[] = {13, 14, 15, 8, 9, 88, 91, 105, 107, 25};

/* The plain fills of the tiles sheet: a 2x2 patch and a single. */
static const int DIRT_PATCH[4] = {4, 5, 24, 25};
static const int DIRT_PLAIN = 104;

/* Back-layer characters drawn from the main tiles sheet in any theme. */
static const struct {
  char c;
  int sprite;
} MAIN_PROPS[] = {
    {',', 124}, {';', 125}, {'t', 126}, {'y', 127},
    {'r', 128}, {'q', 129}, {'e', 145}, {'v', 144},
};

/* The back layer's ground unless a theme says otherwise: darker and
   bluer, so it reads as behind. */
static const Color BACK_TINT = {150, 150, 182, 255};
static const Color SCENERY_TINT = {226, 222, 236, 255};

int render_skin_sprite(int skin) {
  int count = (int)(sizeof(SKINS) / sizeof(SKINS[0]));
  return SKINS[skin >= 0 && skin < count ? skin : 0];
}

/* A stable pseudo-random number for a tile, for picking variants. */
static unsigned hash(int x, int y) {
  unsigned h = (unsigned)x * 73856093u ^ (unsigned)y * 19349663u;
  h ^= h >> 13;
  h *= 0x5bd1e995u;
  return h ^ (h >> 15);
}

static const ThemeArt *art_for(Theme theme) {
  return &THEMES[theme >= 0 && theme < THEME_COUNT ? theme : THEME_GRASS];
}

static int frame(float time, float rate, int count) {
  return (int)(time * rate) % count;
}

static Color shade(Color c, float k) {
  return (Color){(unsigned char)((float)c.r * k),
                 (unsigned char)((float)c.g * k),
                 (unsigned char)((float)c.b * k), c.a};
}

/* ---- Stamps, for the editor ---- */

int render_stamp_count(Theme theme) {
  return art_for(theme)->stamp_count;
}

char render_stamp_key(int i) {
  return i >= 0 && i < STAMP_MAX ? STAMP_KEYS[i] : ' ';
}

static int stamp_index(char c) {
  for (int i = 0; i < STAMP_MAX; i++) {
    if (STAMP_KEYS[i] == c) {
      return i;
    }
  }
  return -1;
}

const char *render_stamp_name(Theme theme, char c) {
  const ThemeArt *art = art_for(theme);
  int i = stamp_index(c);
  return i >= 0 && i < art->stamp_count ? art->stamps[i].name : NULL;
}

void render_stamp_icon(const Assets *assets, Theme theme, char c, float x,
                       float y, float size) {
  const ThemeArt *art = art_for(theme);
  int i = stamp_index(c);
  if (i < 0 || i >= art->stamp_count) {
    return;
  }
  const Stamp *s = &art->stamps[i];
  int across = s->w > s->h ? s->w : s->h;
  float scale = floorf(size / (T * (float)across) * 2.0f) / 2.0f;
  if (scale < 0.5f) {
    scale = 0.5f;
  }
  float w = (float)s->w * T * scale;
  float h = (float)s->h * T * scale;
  float left = x + (size - w) / 2;
  float top = y + (size - h) / 2;
  for (int row = 0; row < s->h; row++) {
    for (int col = 0; col < s->w; col++) {
      int sprite = s->tiles[row * s->w + col];
      if (sprite < 0) {
        continue;
      }
      Texture2D tex = assets->sheets[art->stamp_sheet];
      int columns = tex.width / TILE_SIZE;
      Rectangle src = {(float)(sprite % columns) * T,
                       (float)(sprite / columns) * T, T, T};
      Rectangle dest = {left + (float)col * T * scale,
                        top + (float)row * T * scale, T * scale, T * scale};
      DrawTexturePro(tex, src, dest, (Vector2){0, 0}, 0, WHITE);
    }
  }
}

/* ---- Pixel digits ---- */

static int digit_sprite(char c, bool large) {
  if (c >= '0' && c <= '9') {
    return (large ? SPRITE_DIGIT_LARGE : SPRITE_DIGIT_SMALL) + (c - '0');
  }
  switch (c) {
  case 'x':
    return SPRITE_TIMES;
  case '.':
    return SPRITE_DOT;
  case '%':
    return SPRITE_PERCENT;
  default:
    return -1;
  }
}

/* The columns of the digit's 18 pixel cell its glyph fills. */
static int digit_trim(char c, bool large) {
  if (c == '.' || c == ':') {
    return 6;
  }
  return large || c == 'x' || c == '%' ? 3 : 4;
}

static float digit_advance(char c, bool large) {
  if (c == ' ') {
    return 5;
  }
  return (float)(18 - 2 * digit_trim(c, large)) - 1;
}

float render_number_width(const char *text, bool large, float scale) {
  float w = 0;
  for (const char *p = text; *p != '\0'; p++) {
    w += digit_advance(*p, large);
  }
  return w * scale;
}

static void draw_glyph(const Assets *assets, int sprite, int trim, float sy,
                       float height, float x, float y, float scale,
                       Color tint) {
  float width = (float)(18 - 2 * trim);
  Rectangle src = {(float)(sprite % 20) * T + (float)trim,
                   (float)(sprite / 20) * T + sy, width, height};
  Rectangle dest = {floorf(x), floorf(y + sy * scale), width * scale,
                    height * scale};
  DrawTexturePro(assets->sheets[SHEET_TILES], src, dest, (Vector2){0, 0}, 0,
                 tint);
}

float render_number(const Assets *assets, const char *text, float x, float y,
                    bool large, float scale, Color tint) {
  float cx = x;
  for (const char *p = text; *p != '\0'; p++) {
    char c = *p;
    int trim = digit_trim(c, large);
    if (c == ':') {
      /* The sheet has no colon: two of its dots, the dot cut from rows 9 to
         14 of its cell. */
      draw_glyph(assets, SPRITE_DOT, trim, 9, 6, cx, y - 6 * scale, scale,
                 tint);
      draw_glyph(assets, SPRITE_DOT, trim, 9, 6, cx, y, scale, tint);
    } else {
      int sprite = digit_sprite(c, large);
      if (sprite >= 0) {
        draw_glyph(assets, sprite, trim, 0, T, cx, y, scale, tint);
      }
    }
    cx += digit_advance(c, large) * scale;
  }
  return cx - x;
}

/* ---- The sky ---- */

void render_background(const Assets *assets, Theme theme, View view,
                       float level_height) {
  const ThemeArt *art = art_for(theme);
  const float size = (float)assets_tile_size(SHEET_BACKGROUNDS);
  const int columns = art->sky_columns;

  /* Far away, so it moves slowly. Rising through a tall level lowers the
     horizon. */
  float rise = level_height - view.height - view.y;
  float horizon = floorf(view.height * 0.5f + rise * 0.15f);
  float period = size * (float)columns;
  float shift = fmodf(view.x * 0.3f, period);
  /* A level narrower than the view is centred with a negative view.x. */
  if (shift < 0) {
    shift += period;
  }
  int across = (int)(view.width / size) + columns + 2;
  /* Rounded once, then whole tiles added: rounding each tile on its own can
     leave a one-pixel gap between two of them. */
  float start = floorf(-shift);

  for (int i = 0; i < across; i++) {
    float x = start + (float)i * size;
    int column = art->sky_column + i % columns;

    for (float y = horizon - size; y > -size; y -= size) {
      assets_draw(assets, SHEET_BACKGROUNDS, column, x, y, false,
                  art->sky_tint);
    }
    assets_draw(assets, SHEET_BACKGROUNDS, 8 + column, x, horizon, false,
                art->sky_tint);
    for (float y = horizon + size; y < view.height; y += size) {
      assets_draw(assets, SHEET_BACKGROUNDS, 16 + column, x, y, false,
                  art->sky_tint);
    }
  }

  /* Clouds drift between the far and near hills. */
  const float cell = 150.0f;
  float cloud_shift = view.x * 0.15f;
  int first = (int)floorf(cloud_shift / cell) - 1;
  for (int i = first; i < first + (int)(view.width / cell) + 3; i++) {
    unsigned h = hash(i, 7);
    if (h % 3 == 0) {
      continue;
    }
    float x = floorf((float)i * cell - cloud_shift + (float)(h % 60));
    float y =
        floorf(horizon - 34 - (float)((h >> 8) % 70) + sinf((float)i) * 4.0f);
    int length = (int)((h >> 4) % 3);
    if (length == 0) {
      assets_draw(assets, SHEET_TILES, SPRITE_CLOUD_SMALL, x, y, false,
                  art->cloud_tint);
      continue;
    }
    assets_draw(assets, SHEET_TILES, SPRITE_CLOUD_LEFT, x, y, false,
                art->cloud_tint);
    for (int k = 1; k <= length; k++) {
      assets_draw(assets, SHEET_TILES, SPRITE_CLOUD_MIDDLE, x + (float)k * T, y,
                  false, art->cloud_tint);
    }
    assets_draw(assets, SHEET_TILES, SPRITE_CLOUD_RIGHT,
                x + (float)(length + 1) * T, y, false, art->cloud_tint);
  }

  /* Nearer hills: the same skyline, closer, lower and darker. */
  float near = floorf(view.height * 0.5f + 46 + rise * 0.3f);
  float near_period = size * (float)columns;
  float near_shift = fmodf(view.x * 0.55f, near_period);
  if (near_shift < 0) {
    near_shift += near_period;
  }
  float near_start = floorf(-near_shift);
  for (int i = 0; i < across; i++) {
    float x = near_start + (float)i * size;
    int column = art->sky_column + (i + 1) % columns;
    assets_draw(assets, SHEET_BACKGROUNDS, 8 + column, x, near, true,
                art->hills_tint);
    for (float y = near + size; y < view.height; y += size) {
      assets_draw(assets, SHEET_BACKGROUNDS, 16 + column, x, y, false,
                  art->hills_tint);
    }
  }
}

/* ---- Neighbours ---- */

/* Ground, or a fake wall made to look like it. */
static bool ground_tile(Tile t) {
  return t == TILE_GROUND || t == TILE_FAKE || t == TILE_FAKE_SEEN;
}

static bool is_ground(const Game *game, int x, int y) {
  if (x < 0 || x >= game->level.width || y >= game->level.height) {
    return true;
  }
  return ground_tile(game_tile(game, x, y));
}

static char back_at(const Game *game, int x, int y) {
  return level_back_char(&game->level, x, y);
}

/* Back-layer ground joins the map's ground, so no seam shows behind it. */
static bool is_back_ground(const Game *game, int x, int y) {
  if (x < 0 || x >= game->level.width || y >= game->level.height) {
    return true;
  }
  return back_at(game, x, y) == '#' || ground_tile(game_tile(game, x, y));
}

static bool is_block(const Game *game, int x, int y) {
  return game_tile(game, x, y) == TILE_BLOCK &&
         !(x < 0 || x >= game->level.width);
}

typedef bool (*Joins)(const Game *game, int x, int y);

static int autotile(const Autotile *set, const Game *game, int x, int y,
                    Joins joins) {
  bool up = y > 0 && joins(game, x, y - 1);
  bool down = joins(game, x, y + 1);
  bool left = joins(game, x - 1, y);
  bool right = joins(game, x + 1, y);

  int column = 2;
  if (!left && !right) {
    column = 0;
  } else if (!left) {
    column = 1;
  } else if (!right) {
    column = 3;
  }

  if (!up && !down) {
    return set->single[column];
  }
  if (!up) {
    return set->top[column];
  }
  if (!down) {
    return set->bottom[column];
  }
  return set->middle[column];
}

/* ---- The back layer ---- */

static bool back_is(const Game *game, int x, int y, char c) {
  return back_at(game, x, y) == c;
}

static bool is_leaves(const Game *game, int x, int y) {
  return back_is(game, x, y, '@');
}

static bool is_pipe(const Game *game, int x, int y) {
  return back_is(game, x, y, 'p');
}

static bool is_trunk(const Game *game, int x, int y) {
  char c = back_at(game, x, y);
  return c == 'I' || c == 'i';
}

static int pipe_sprite(const PipeArt *pipe, const Game *game, int x, int y) {
  bool up = is_pipe(game, x, y - 1);
  bool down = is_pipe(game, x, y + 1);
  bool left = is_pipe(game, x - 1, y);
  bool right = is_pipe(game, x + 1, y);
  bool joint = hash(x, y) % 4 == 0;

  if (right && down && !left && !up) {
    return pipe->corner[0];
  }
  if (left && down && !right && !up) {
    return pipe->corner[1];
  }
  if (right && up && !left && !down) {
    return pipe->corner[2];
  }
  if (left && up && !right && !down) {
    return pipe->corner[3];
  }
  if (up || down) {
    if (!up) {
      return pipe->down[0];
    }
    if (!down) {
      return pipe->down[2];
    }
    return joint ? pipe->joint_down : pipe->down[1];
  }
  if (!left) {
    return pipe->across[0];
  }
  if (!right) {
    return pipe->across[2];
  }
  return joint ? pipe->joint_across : pipe->across[1];
}

static int tree_sprite(const TreeArt *tree, const Game *game, int x, int y,
                       char c) {
  bool leaves_above = is_leaves(game, x, y - 1);
  bool branch_left = back_is(game, x - 1, y, '-');
  bool branch_right = back_is(game, x + 1, y, '-');

  switch (c) {
  case 'I':
    if (leaves_above) {
      return tree->top;
    }
    if (branch_right) {
      return tree->branch_right;
    }
    if (branch_left) {
      return tree->branch_left;
    }
    return tree->middle;
  case 'i':
    if (branch_left) {
      return tree->thin_branch;
    }
    if (leaves_above || !is_trunk(game, x, y - 1)) {
      return tree->thin_top;
    }
    return tree->thin_middle;
  case '-': {
    bool left =
        branch_left || is_trunk(game, x - 1, y) || back_is(game, x - 1, y, '%');
    bool right = branch_right || is_trunk(game, x + 1, y) ||
                 back_is(game, x + 1, y, '%');
    if (left && right) {
      return tree->branch[1];
    }
    if (!left) {
      return tree->branch[0];
    }
    return tree->branch[2];
  }
  default:
    return branch_left || branch_right || is_trunk(game, x - 1, y)
               ? tree->clump_branch
               : tree->clump;
  }
}

static void draw_stamp(const Assets *assets, const ThemeArt *art,
                       const Stamp *s, float x, float bottom, Color tint) {
  for (int row = 0; row < s->h; row++) {
    for (int col = 0; col < s->w; col++) {
      int sprite = s->tiles[row * s->w + col];
      assets_draw(assets, art->stamp_sheet, sprite, x + (float)col * T,
                  bottom - (float)(s->h - row) * T, false, tint);
    }
  }
}

static void draw_waterfall(const Assets *assets, const ThemeArt *art,
                           const Game *game, int x, int y, float time) {
  bool top = !back_is(game, x, y - 1, 'Z');
  bool bottom = !back_is(game, x, y + 1, 'Z');
  /* The two columns of pieces swap to make it flow. */
  int column = (x + frame(time, 6, 2)) % 2;
  int piece = top ? 0 : bottom ? 2 : 1;
  assets_draw(assets, art->water_sheet, art->water.fall[column][piece],
              (float)x * T, (float)y * T, false, art->water_tint);
}

/* A chain from top to bottom: its top piece first if anchor, its end piece
   last if end. */
static void draw_chain_column(const Assets *assets, const ThemeArt *art,
                              float x, float top, float bottom, bool anchor,
                              bool end) {
  int i = 0;
  for (float y = top; y < bottom - 0.5f; y += T, i++) {
    int sprite = art->chain[i % 2 == 0 ? 1 : 2];
    if (i == 0 && anchor) {
      sprite = art->chain[0];
    } else if (end && y + T >= bottom - 0.5f) {
      sprite = art->chain[3];
    }
    float h = fminf(T, bottom - y);
    Texture2D tex = assets->sheets[art->chain_sheet];
    int columns = tex.width / TILE_SIZE;
    Rectangle src = {(float)(sprite % columns) * T,
                     (float)(sprite / columns) * T, T, h};
    DrawTextureRec(tex, src, (Vector2){floorf(x), floorf(y)}, SCENERY_TINT);
  }
}

static void draw_back_cell(const Assets *assets, const ThemeArt *art,
                           const Game *game, int x, int y, float time) {
  char c = back_at(game, x, y);
  float px = (float)x * T;
  float py = (float)y * T;
  unsigned h = hash(x, y);

  switch (c) {
  case '#': {
    if (game_tile(game, x, y) == TILE_GROUND) {
      return;
    }
    int sprite = autotile(&art->back_ground, game, x, y, is_back_ground);
    Color tint = art->back_tint.a != 0 ? art->back_tint : BACK_TINT;
    assets_draw(assets, art->back_terrain, sprite, px, py, false, tint);
    return;
  }
  case '@':
    assets_draw(assets, art->leaf_sheet,
                autotile(&art->leaves, game, x, y, is_leaves), px, py, false,
                SCENERY_TINT);
    return;
  case 'I':
  case 'i':
  case '-':
  case '%':
    /* A leaf clump at the end of a branch going left is the one at the end
       of a branch going right, mirrored. */
    assets_draw(assets, art->tree_sheet, tree_sprite(&art->tree, game, x, y, c),
                px, py,
                c == '%' && !back_is(game, x - 1, y, '-') &&
                    back_is(game, x + 1, y, '-'),
                SCENERY_TINT);
    return;
  case 'p':
    assets_draw(assets, art->pipe_sheet, pipe_sprite(&art->pipe, game, x, y),
                px, py, false, SCENERY_TINT);
    return;
  case 'Z':
    draw_waterfall(assets, art, game, x, y, time);
    return;
  case 'j':
    draw_chain_column(assets, art, px, py, py + T,
                      !back_is(game, x, y - 1, 'j'),
                      !back_is(game, x, y + 1, 'j'));
    return;
  case '<':
    assets_draw(assets, SHEET_TILES,
                h % 2 ? SPRITE_SIGN_LEFT : SPRITE_ARROW_LEFT, px, py, false,
                WHITE);
    return;
  case '>':
    assets_draw(assets, SHEET_TILES,
                h % 2 ? SPRITE_SIGN_RIGHT : SPRITE_ARROW_RIGHT, px, py, false,
                WHITE);
    return;
  case 'n':
    assets_draw(assets, SHEET_TILES, SPRITE_NOTICE, px, py, false, WHITE);
    return;
  case 'F':
    assets_draw(assets, SHEET_TILES,
                h % 3 == 0 ? SPRITE_FENCE : SPRITE_FENCE_PLAIN, px, py, false,
                SCENERY_TINT);
    return;
  case 'X': {
    static const int CRATES[] = {26, 6, 29};
    assets_draw(assets, SHEET_TILES, CRATES[h % 3], px, py, false,
                SCENERY_TINT);
    return;
  }
  case '*':
    assets_draw(assets, art->decor_sheet,
                art->decor[h % (unsigned)art->decor_count], px, py, false,
                WHITE);
    return;
  default:
    break;
  }

  for (size_t i = 0; i < sizeof(MAIN_PROPS) / sizeof(MAIN_PROPS[0]); i++) {
    if (MAIN_PROPS[i].c == c) {
      assets_draw(assets, SHEET_TILES, MAIN_PROPS[i].sprite, px, py, false,
                  WHITE);
      return;
    }
  }

  int stamp = stamp_index(c);
  if (stamp >= 0 && stamp < art->stamp_count) {
    draw_stamp(assets, art, &art->stamps[stamp], px, py + T, SCENERY_TINT);
  }
}

/* Draws the back layer. Ground comes first so scenery stands on it. */
static void draw_back_layer(const Assets *assets, const ThemeArt *art,
                            const Game *game, int x0, int x1, int y0, int y1,
                            float time) {
  if (!game->level.has_back) {
    return;
  }

  for (int y = y0; y <= y1; y++) {
    for (int x = x0; x <= x1; x++) {
      if (back_is(game, x, y, '#')) {
        draw_back_cell(assets, art, game, x, y, time);
      }
    }
  }
  /* Stamps reach up and right from their cell: look past the view. */
  for (int y = y0; y <= y1 + 3; y++) {
    for (int x = x0 - 4; x <= x1; x++) {
      char c = back_at(game, x, y);
      if (c != ' ' && c != '#') {
        draw_back_cell(assets, art, game, x, y, time);
      }
    }
  }
}

/* Soft shadows the map casts on the back layer's ground: under ledges
   and beside walls, so the map stands out in front of it. */
static bool casts_shadow(const Game *game, int x, int y) {
  Tile t = game_tile(game, x, y);
  return ground_tile(t) || t == TILE_BLOCK || t == TILE_LOCK || t == TILE_BOX ||
         t == TILE_BOX_EMPTY || t == TILE_BOX_HEART ||
         t == TILE_BOX_HEART_EMPTY || t == TILE_PLATFORM || t == TILE_MUSHROOM;
}

static void draw_back_shadows(const Game *game, int x0, int x1, int y0,
                              int y1) {
  if (!game->level.has_back) {
    return;
  }
  const Color dark = {20, 12, 40, 255};
  for (int y = y0; y <= y1; y++) {
    for (int x = x0; x <= x1; x++) {
      if (!back_is(game, x, y, '#') || casts_shadow(game, x, y)) {
        continue;
      }
      float px = (float)x * T;
      float py = (float)y * T;
      bool above = casts_shadow(game, x, y - 1);
      bool left = casts_shadow(game, x - 1, y);
      bool right = casts_shadow(game, x + 1, y);
      /* Light falls from the upper left: shadow below and right of the
         map, fading over a few pixels. */
      for (int i = 0; i < 6; i++) {
        Color c = dark;
        c.a = (unsigned char)(70 - i * 11);
        if (above) {
          DrawRectangleRec((Rectangle){px, py + (float)i, T, 1}, c);
        }
        if (left) {
          DrawRectangleRec((Rectangle){px + (float)i, py, 1, T}, c);
        }
        if (right) {
          c.a = (unsigned char)(c.a / 2);
          DrawRectangleRec((Rectangle){px + T - 1 - (float)i, py, 1, T}, c);
        }
      }
      if (!above && !left && casts_shadow(game, x - 1, y - 1)) {
        for (int i = 0; i < 5; i++) {
          Color c = dark;
          c.a = (unsigned char)(60 - i * 12);
          DrawRectangleRec((Rectangle){px, py + (float)i, (float)(5 - i), 1},
                           c);
        }
      }
    }
  }
}

/* ---- Scenery the map implies ---- */

static bool stops_mover(const Game *game, int x, int y) {
  Tile t = game_tile(game, x, y);
  return tile_is_solid(t) || t == TILE_STOP;
}

/* The track a moving platform or spike ball runs on, behind it. */
static void draw_tracks(const Assets *assets, const Game *game, int x0,
                        int x1) {
  const Color tint = {200, 196, 210, 255};
  for (int i = 0; i < game->entity_count; i++) {
    const Entity *e = &game->entities[i];
    if (e->type == ENT_PLATFORM_H) {
      int left = e->tx;
      int right = e->tx + 2;
      while (left > 0 && e->tx - left < 60 &&
             !stops_mover(game, left - 1, e->ty)) {
        left--;
      }
      while (right < game->level.width - 1 && right - e->tx < 60 &&
             !stops_mover(game, right + 1, e->ty)) {
        right++;
      }
      if (right < x0 || left > x1) {
        continue;
      }
      float y = (float)e->ty * T - 5;
      for (int x = left; x <= right; x++) {
        int sprite = x == left    ? SPRITE_RAIL_LEFT
                     : x == right ? SPRITE_RAIL_RIGHT
                                  : SPRITE_RAIL_ACROSS;
        assets_draw(assets, SHEET_TILES, sprite, (float)x * T, y, false, tint);
      }
    } else if (e->type == ENT_PLATFORM_V || e->type == ENT_SAW) {
      int column = e->type == ENT_SAW ? e->tx : e->tx + 1;
      if (column < x0 - 1 || column > x1 + 1) {
        continue;
      }
      int reach = e->type == ENT_SAW ? 5 : 40;
      int top = e->ty;
      int bottom = e->ty;
      while (top > 0 && e->ty - top < reach &&
             !stops_mover(game, column, top - 1)) {
        top--;
      }
      while (bottom < game->level.height - 1 && bottom - e->ty < reach &&
             !stops_mover(game, column, bottom + 1)) {
        bottom++;
      }
      for (int y = top; y <= bottom; y++) {
        int sprite = y == top      ? SPRITE_RAIL_TOP
                     : y == bottom ? SPRITE_RAIL_BOTTOM
                                   : SPRITE_RAIL_DOWN;
        assets_draw(assets, SHEET_TILES, sprite, (float)column * T,
                    (float)y * T, false, tint);
      }
    }
  }
}

/* A crusher hangs from the ceiling above it on a chain. */
static void draw_crusher_chain(const Assets *assets, const ThemeArt *art,
                               const Game *game, const Entity *e) {
  int x = e->tx;
  int y = e->ty - 2;
  while (y > 0 && e->ty - y < 12 && !tile_is_solid(game_tile(game, x, y))) {
    y--;
  }
  float top = (float)(y + 1) * T;
  if (y <= 0 && !tile_is_solid(game_tile(game, x, 0))) {
    top = (float)(e->ty - 6) * T;
  }
  draw_chain_column(assets, art, (float)x * T, top, e->y + 2, true, false);
}

/* Giant mushrooms stand on stems under the middle of their caps. */
static void draw_stems(const Assets *assets, const ThemeArt *art,
                       const Game *game, int x0, int x1, int y0, int y1) {
  /* A stem hangs up to 16 tiles below its cap, so caps above the view
     count too. */
  for (int y = y0 - 16 > 0 ? y0 - 16 : 0; y <= y1; y++) {
    for (int x = x0 - 6; x <= x1 + 6; x++) {
      if (game_tile(game, x, y) != TILE_MUSHROOM ||
          (x > x0 - 6 && game_tile(game, x - 1, y) == TILE_MUSHROOM)) {
        continue;
      }
      /* A cap that starts left of the scan is found from its first cell. */
      int start = x;
      while (game_tile(game, start - 1, y) == TILE_MUSHROOM) {
        start--;
      }
      int end = x;
      while (game_tile(game, end + 1, y) == TILE_MUSHROOM) {
        end++;
      }
      int sx = (start + end) / 2;
      int sy = y + 1;
      while (sy < game->level.height && sy - y < 16 &&
             !tile_is_solid(game_tile(game, sx, sy)) &&
             !tile_is_one_way(game_tile(game, sx, sy))) {
        sy++;
      }
      for (int k = y + 1; k < sy; k++) {
        int piece = k == y + 1 ? 0 : k == sy - 1 ? 2 : 1;
        assets_draw(assets, art->mushroom_sheet, art->stem[piece],
                    (float)sx * T, (float)k * T, false, SCENERY_TINT);
      }
    }
  }
}

/* ---- The map ---- */

static int platform_sprite(const int platform[4], const Game *game, int x,
                           int y, Tile tile) {
  bool left = game_tile(game, x - 1, y) == tile;
  bool right = game_tile(game, x + 1, y) == tile;
  if (!left && !right) {
    return platform[0];
  }
  if (!left) {
    return platform[1];
  }
  if (!right) {
    return platform[3];
  }
  return platform[2];
}

static void draw_ground(const Assets *assets, const ThemeArt *art,
                        const Game *game, int x, int y, float px, float py,
                        unsigned char alpha) {
  int sprite = autotile(&art->ground, game, x, y, is_ground);

  /* Deeper ground is darker, and deep inside plain dirt varies. */
  int depth = 0;
  while (depth < 5 && y - depth - 1 >= 0 &&
         ground_tile(game_tile(game, x, y - depth - 1))) {
    depth++;
  }
  bool inside = depth >= 2 && is_ground(game, x - 1, y) &&
                is_ground(game, x + 1, y) && is_ground(game, x, y + 1) &&
                is_ground(game, x - 1, y - 1) &&
                is_ground(game, x + 1, y - 1) &&
                is_ground(game, x - 1, y + 1) && is_ground(game, x + 1, y + 1);
  Sheet sheet = art->terrain;
  if (inside && art->dirt_fills) {
    unsigned h = hash(x / 2, y / 2);
    if (h % 5 == 0) {
      sheet = SHEET_TILES;
      sprite = DIRT_PATCH[(y % 2) * 2 + x % 2];
    } else if (hash(x, y) % 9 == 0) {
      sheet = SHEET_TILES;
      sprite = DIRT_PLAIN;
    }
  }
  float k = 1.0f - 0.045f * (float)(depth > 1 ? depth - 1 : 0);
  Color tint = shade(WHITE, k);
  tint.a = alpha;
  assets_draw(assets, sheet, sprite, px, py, false, tint);
}

/* A switch block: solid, a bevelled block with a mark in the middle; open,
   a dashed outline. Drawn pixel by pixel at scale. */
static void draw_switch_block(float px, float py, float scale, bool blue,
                              bool solid, unsigned char alpha) {
  Color base =
      blue ? (Color){74, 128, 230, alpha} : (Color){214, 64, 64, alpha};
  Color light =
      blue ? (Color){150, 196, 255, alpha} : (Color){255, 146, 130, alpha};
  Color dark = blue ? (Color){34, 60, 128, alpha} : (Color){110, 28, 40, alpha};
  float size = T * scale;
  float u = scale;
  if (solid) {
    DrawRectangleRec((Rectangle){px, py, size, size}, dark);
    DrawRectangleRec((Rectangle){px + u, py + u, size - 2 * u, size - 2 * u},
                     base);
    DrawRectangleRec((Rectangle){px + u, py + u, size - 2 * u, 2 * u}, light);
    DrawRectangleRec((Rectangle){px + u, py + u, 2 * u, size - 2 * u}, light);
    DrawRectangleRec(
        (Rectangle){px + u, py + size - 3 * u, size - 2 * u, 2 * u}, dark);
    /* A diamond on blue blocks, a square on red ones. */
    float c = size / 2;
    if (blue) {
      for (int i = 0; i < 4; i++) {
        float w = (float)(2 + 2 * i) * u;
        float h = u;
        DrawRectangleRec(
            (Rectangle){px + c - w / 2, py + c - 4 * u + (float)i * u, w, h},
            light);
        DrawRectangleRec(
            (Rectangle){px + c - w / 2, py + c + 3 * u - (float)i * u, w, h},
            light);
      }
    } else {
      DrawRectangleRec(
          (Rectangle){px + c - 3 * u, py + c - 3 * u, 6 * u, 6 * u}, light);
      DrawRectangleRec(
          (Rectangle){px + c - 2 * u, py + c - 2 * u, 4 * u, 4 * u}, base);
    }
    return;
  }
  Color faint = base;
  faint.a = (unsigned char)(alpha / 6);
  DrawRectangleRec((Rectangle){px, py, size, size}, faint);
  Color edge = light;
  edge.a = (unsigned char)(alpha * 3 / 4);
  for (int i = 0; i < TILE_SIZE; i += 4) {
    float o = (float)i * u;
    DrawRectangleRec((Rectangle){px + o, py, 2 * u, u}, edge);
    DrawRectangleRec((Rectangle){px + o, py + size - u, 2 * u, u}, edge);
    DrawRectangleRec((Rectangle){px, py + o, u, 2 * u}, edge);
    DrawRectangleRec((Rectangle){px + size - u, py + o, u, 2 * u}, edge);
  }
}

static void draw_block(const Assets *assets, const ThemeArt *art,
                       const Game *game, int x, int y, float px, float py) {
  bool up = is_block(game, x, y - 1);
  bool down = is_block(game, x, y + 1);
  bool left = is_block(game, x - 1, y);
  bool right = is_block(game, x + 1, y);
  bool wide = left || right;
  bool tall = up || down;

  /* Groups two or more both ways get a frame; strips and lone blocks a
     single, varied block. */
  if (wide && tall) {
    int col = !left ? 0 : !right ? 2 : 1;
    int row = !up ? 0 : !down ? 2 : 1;
    assets_draw(assets, art->blocks, art->block_frame + row * 9 + col, px, py,
                false, WHITE);
    return;
  }
  int variant = (int)(hash(x, y) % 7);
  int sprite = art->block_single[variant < 5 ? 0 : variant - 4];
  assets_draw(assets, art->blocks, sprite, px, py, false, WHITE);
}

static void draw_box(const Assets *assets, const Game *game, int x, int y,
                     float px, float py, int sprite) {
  float bump = game->bump_time;
  if (x == game->bump_x && y == game->bump_y && bump < 0.2f) {
    float lift = floorf(sinf(bump / 0.2f * PI) * 4.0f);
    assets_draw(assets, SHEET_TILES, bump < 0.1f ? SPRITE_BOX_BUMP : sprite, px,
                py - lift, false, WHITE);
    return;
  }
  assets_draw(assets, SHEET_TILES, sprite, px, py, false, WHITE);
}

static void draw_tile(const Assets *assets, const ThemeArt *art,
                      const Game *game, int x, int y) {
  float px = (float)x * T;
  float py = (float)y * T;

  switch (game_tile(game, x, y)) {
  case TILE_GROUND:
    draw_ground(assets, art, game, x, y, px, py, 255);
    break;
  case TILE_RED_SOLID:
  case TILE_RED_OPEN:
  case TILE_BLUE_SOLID:
  case TILE_BLUE_OPEN: {
    Tile t = game_tile(game, x, y);
    bool blue = t == TILE_BLUE_SOLID || t == TILE_BLUE_OPEN;
    draw_switch_block(px, py, 1, blue,
                      t == TILE_RED_SOLID || t == TILE_BLUE_SOLID, 255);
    break;
  }
  case TILE_FAKE:
  case TILE_FAKE_SEEN:
    /* Drawn over the player and objects, by draw_fake_walls. */
    break;
  case TILE_BLOCK:
    draw_block(assets, art, game, x, y, px, py);
    break;
  case TILE_PLATFORM:
    assets_draw(assets, art->platform_sheet,
                platform_sprite(art->platform, game, x, y, TILE_PLATFORM), px,
                py, false, WHITE);
    break;
  case TILE_MUSHROOM:
    assets_draw(assets, art->mushroom_sheet,
                platform_sprite(art->mushroom, game, x, y, TILE_MUSHROOM), px,
                py, false, WHITE);
    break;
  case TILE_LADDER: {
    bool top = game_tile(game, x, y - 1) != TILE_LADDER;
    int sprite =
        top ? art->ladder[0] : art->ladder[hash(x, y) % 5 == 0 ? 2 : 1];
    assets_draw(assets, art->ladder_sheet, sprite, px, py, false, WHITE);
    break;
  }
  case TILE_SPIKES:
    assets_draw(assets, SHEET_TILES, SPRITE_SPIKES, px, py, false, WHITE);
    break;
  case TILE_BOX:
    draw_box(assets, game, x, y, px, py, SPRITE_BOX);
    break;
  case TILE_BOX_EMPTY:
    draw_box(assets, game, x, y, px, py, SPRITE_BOX_EMPTY);
    break;
  case TILE_BOX_HEART:
    draw_box(assets, game, x, y, px, py, SPRITE_BOX_HEART);
    break;
  case TILE_BOX_HEART_EMPTY:
    draw_box(assets, game, x, y, px, py, SPRITE_BOX_HEART_EMPTY);
    break;
  case TILE_LOCK:
    assets_draw(assets, SHEET_TILES, SPRITE_LOCK, px, py, false, WHITE);
    break;
  case TILE_EMPTY:
  case TILE_WATER:
  case TILE_STOP:
    break;
  }
}

/* Fake walls hide the player and what is behind them until found, then
   stay faint. In the editor they are faint, with a dashed edge. */
static void draw_fake_walls(const Assets *assets, const ThemeArt *art,
                            const Game *game, int x0, int x1, int y0, int y1) {
  for (int y = y0; y <= y1; y++) {
    for (int x = x0; x <= x1; x++) {
      Tile t = game_tile(game, x, y);
      if (t != TILE_FAKE && t != TILE_FAKE_SEEN) {
        continue;
      }
      float px = (float)x * T;
      float py = (float)y * T;
      bool faint = t == TILE_FAKE_SEEN || game->show_secrets;
      draw_ground(assets, art, game, x, y, px, py, faint ? 110 : 255);
      if (game->show_secrets) {
        DrawRectangleLinesEx((Rectangle){px + 1, py + 1, T - 2, T - 2}, 1,
                             (Color){200, 160, 255, 200});
      }
    }
  }
}

static void draw_water(const Assets *assets, const ThemeArt *art,
                       const Game *game, int x, int y, float time) {
  if (game_tile(game, x, y) != TILE_WATER) {
    return;
  }

  float px = (float)x * T;
  float py = (float)y * T;
  const WaterArt *w = &art->water;
  if (game_tile(game, x, y - 1) == TILE_WATER) {
    assets_draw(assets, art->water_sheet, w->body, px, py, false,
                art->water_tint);
  } else if (back_is(game, x, y - 1, 'Z') || back_is(game, x, y, 'Z')) {
    /* Churned up where a waterfall lands. */
    assets_draw(assets, art->water_sheet, w->splash, px, py, false,
                art->water_tint);
  } else {
    float bob = floorf(sinf(time * 2.0f + (float)x) * 1.0f);
    assets_draw(assets, art->water_sheet, w->top, px, py + bob, false,
                art->water_tint);
  }
}

/* ---- Objects ---- */

/* Draws a 24 pixel character sprite standing on the bottom of the box
   (x, y, w, h), centred. */
/* A character from sheet, one of the character sheets, standing in the
   box (x, y, w, h). */
static void draw_character_from(const Assets *assets, Sheet sheet, int sprite,
                                float x, float y, float w, float h, bool flip,
                                float sx, float sy, Color tint) {
  float size = (float)assets_tile_size(sheet);
  float left = x + w / 2 - size / 2;
  float top = y + h - size;
  if (sx == 1.0f && sy == 1.0f) {
    assets_draw(assets, sheet, sprite, left, top, flip, tint);
  } else {
    assets_draw_scaled(assets, sheet, sprite, left, top, flip, sx, sy, tint);
  }
}

static void draw_character(const Assets *assets, int sprite, float x, float y,
                           float w, float h, bool flip, float sx, float sy,
                           Color tint) {
  draw_character_from(assets, SHEET_CHARACTERS, sprite, x, y, w, h, flip, sx,
                      sy, tint);
}

static void draw_spinning(const Assets *assets, Sheet sheet, int sprite,
                          float cx, float cy, float angle) {
  float size = (float)assets_tile_size(sheet);
  int columns = (int)((float)assets->sheets[sheet].width / size);
  Rectangle src = {(float)(sprite % columns) * size,
                   (float)(sprite / columns) * size, size, size};
  Rectangle dest = {floorf(cx), floorf(cy), size, size};
  DrawTexturePro(assets->sheets[sheet], src, dest,
                 (Vector2){size / 2, size / 2}, angle, WHITE);
}

/* A soft shadow under something standing on the ground. */
static void draw_shadow(float cx, float bottom, float w) {
  DrawEllipse((int)cx, (int)bottom, w / 2, 2, (Color){20, 14, 30, 50});
}

/* ---- Turrets and shots, drawn pixel by pixel: no sprite sheet has them ----
 */

typedef struct {
  char c;
  Color color;
} PixelInk;

/* Draws rows of pixel art with the top-left at (x, y), mirrored if flip,
   each pixel scale wide and scale * sy tall: sy below 1 flattens it towards
   its bottom row. */
static void draw_pixels(const char *const *rows, int count, float x, float y,
                        bool flip, float scale, float sy, const PixelInk *inks,
                        int ink_count) {
  int width = (int)strlen(rows[0]);
  float h = scale * sy;
  float top = y + (float)count * (scale - h);
  for (int r = 0; r < count; r++) {
    for (int c = 0; c < width; c++) {
      char ch = rows[r][c];
      for (int i = 0; i < ink_count; i++) {
        if (inks[i].c == ch) {
          float px = x + (float)(flip ? width - 1 - c : c) * scale;
          DrawRectangleRec((Rectangle){px, top + (float)r * h, scale, h},
                           inks[i].color);
          break;
        }
      }
    }
  }
}

/* A turret facing right: a dome with an eye on a base, its barrel at row
   4. */
static const char *const TURRET_ART[] = {
    "....oooooo........", "...oWLLLLLo.......", "..oLLMMMMMMoooooo.",
    "..oLMMEEMMMLLLLLLo", "..oMMEEEEMMMMMMMMo", "..oMMMEEMMMSSSSSSo",
    "..oMMMMMMMMoooooo.", "..oSMMMMMMSo......", "...oSSSSSSo.......",
    "..oooooooooo......", ".oLLLLLLLLLLo.....", ".oMMMMMMMMMMo.....",
    ".oSSSSSSSSSSo.....", ".oooooooooooo.....",
};

enum { TURRET_ROWS = (int)(sizeof(TURRET_ART) / sizeof(TURRET_ART[0])) };

/* glow is 0 for a resting turret's dim eye, up to 1 just before it
   fires. */
static void draw_turret(float x, float y, bool flip, float scale, float sy,
                        float glow, unsigned char alpha) {
  Color eye = {(unsigned char)(150 + 105 * glow),
               (unsigned char)(50 + 60 * glow), (unsigned char)(60 + 10 * glow),
               alpha};
  if (glow > 0.8f) {
    eye = (Color){255, 240, 200, alpha};
  }
  const PixelInk inks[] = {
      {'o', {67, 74, 95, alpha}},    {'W', {255, 255, 255, alpha}},
      {'L', {220, 225, 231, alpha}}, {'M', {149, 154, 177, alpha}},
      {'S', {116, 122, 144, alpha}}, {'E', eye},
  };
  draw_pixels(TURRET_ART, TURRET_ROWS, x, y, flip, scale, sy, inks,
              (int)(sizeof(inks) / sizeof(inks[0])));
}

/* ---- Icicles and flame jets, also drawn pixel by pixel ---- */

static const char *const ICICLE_ART[] = {
    "oooooooo", "oWWLLLMo", ".oWLLMo.", ".oWLLMo.", ".oLLLMo.", "..oLLo..",
    "..oWLo..", "..oLMo..", "..oLMo..", "..oLo...", "..oLo...", "...o....",
};

enum { ICICLE_ROWS = (int)(sizeof(ICICLE_ART) / sizeof(ICICLE_ART[0])) };

/* An icicle hanging with its top-left at (x, y), grown by grown (0 to 1)
   from its top. */
static void draw_icicle(float x, float y, float scale, float grown,
                        unsigned char alpha) {
  const PixelInk inks[] = {
      {'o', {78, 120, 160, alpha}},
      {'W', {255, 255, 255, alpha}},
      {'L', {190, 230, 250, alpha}},
      {'M', {120, 190, 230, alpha}},
  };
  float lift = (float)ICICLE_ROWS * scale * (1.0f - grown);
  draw_pixels(ICICLE_ART, ICICLE_ROWS, x, y - lift, false, scale, grown, inks,
              (int)(sizeof(inks) / sizeof(inks[0])));
}

static const char *const VENT_ART[] = {
    "..oooooooooooooo..",
    ".oLMoMMoMMoMMoMLo.",
    "oLMMMMMMMMMMMMMMSo",
    "oooooooooooooooooo",
};

/* A flame jet's vent at the bottom of the tile at (x, bottom - T), and its
   flame height pixels tall above it; a small sputter while warning. */
static void draw_flame(float x, float bottom, float scale, float height,
                       bool warn, float time, unsigned char alpha) {
  const PixelInk inks[] = {
      {'o', {67, 74, 95, alpha}},
      {'L', {220, 225, 231, alpha}},
      {'M', {149, 154, 177, alpha}},
      {'S', {116, 122, 144, alpha}},
  };
  float cx = x + 9 * scale;
  float base = bottom - 3 * scale;
  if (warn) {
    height = (3.0f + 3.0f * fabsf(sinf(time * 37.0f))) * scale;
  }
  /* Layers from the outside in, each narrower towards the top and
     flickering row by row. */
  static const Color LAYERS[3] = {
      {255, 110, 40, 255}, {255, 196, 60, 255}, {255, 246, 200, 255}};
  static const float WIDTHS[3] = {10, 6, 3};
  for (int layer = 0; layer < 3 && height > 0; layer++) {
    float top = base - height * (1.0f - 0.25f * (float)layer);
    for (float y = floorf(top); y < base; y += scale) {
      float k = (base - y) / (base - top);
      float flicker =
          floorf(sinf(time * 31.0f + y * 0.7f + (float)layer) * 1.5f * scale) /
          scale;
      float w =
          fmaxf(scale, (WIDTHS[layer] * (1.0f - 0.7f * k) + flicker) * scale);
      Color c = LAYERS[layer];
      c.a = alpha;
      DrawRectangleRec((Rectangle){floorf(cx - w / 2), y, floorf(w), scale}, c);
    }
  }
  draw_pixels(VENT_ART, 4, x, bottom - 4 * scale, false, scale, 1, inks,
              (int)(sizeof(inks) / sizeof(inks[0])));
}

/* A sprite from a sheet, tinted, scale times its size, with the middle of
   its bottom edge at (cx, bottom). */
static void draw_sheet_sprite(const Assets *assets, Sheet sheet, int sprite,
                              float cx, float bottom, float scale, bool flip,
                              Color tint) {
  float size = (float)assets_tile_size(sheet);
  int columns = (int)((float)assets->sheets[sheet].width / size);
  Rectangle src = {(float)(sprite % columns) * size,
                   (float)(sprite / columns) * size, flip ? -size : size, size};
  Rectangle dest = {floorf(cx - size * scale / 2),
                    floorf(bottom - size * scale), size * scale, size * scale};
  DrawTexturePro(assets->sheets[sheet], src, dest, (Vector2){0, 0}, 0, tint);
}

/* A ghost, 16 by 16: a sheet with a wavy hem. Eyes and hands are drawn
   over it, as they change. */
static const char *const GHOST_ART[] = {
    ".....oooooo.....", "...ooWWWWWWoo...", "..oWWWWWWWWLLo..",
    ".oWWWWWWWWWWLLo.", ".oWWWWWWWWWWWLo.", "oWWWWWWWWWWWWWLo",
    "oWWWWWWWWWWWWWLo", "oWWWWWWWWWWWWWLo", "oWWWWWWWWWWWWWLo",
    "oWWWWWWWWWWWWWLo", "oWWWWWWWWWWWWLLo", "oWWWWWWWWWWWWLLo",
    "oWWLWWWWLWWWWLLo", "oWLoLWWLoLWWLoLo", "oLo.oLLo.oLLo.oo",
    ".o...oo...oo....",
};

enum { GHOST_ROWS = (int)(sizeof(GHOST_ART) / sizeof(GHOST_ART[0])) };

/* A ghost with its top-left at (x, y), facing left unless flip. Shy, it
   hides its face behind its hands. */
static void draw_ghost(float x, float y, bool flip, float scale, float sy,
                       bool shy, float time, unsigned char alpha) {
  const PixelInk inks[] = {
      {'o', {67, 74, 95, alpha}},
      {'W', {246, 248, 255, alpha}},
      {'L', {196, 206, 232, alpha}},
  };
  draw_pixels(GHOST_ART, GHOST_ROWS, x, y, flip, scale, sy, inks,
              (int)(sizeof(inks) / sizeof(inks[0])));
  if (sy < 1) {
    return;
  }
  Color dark = {67, 74, 95, alpha};
  Color blush = {255, 150, 170, alpha};
  Color hand = {226, 232, 250, alpha};
  /* Mirrored columns when facing right. */
  float mid = x + 8 * scale;
#define GHOST_PX(col, row, w, h, c)                                            \
  DrawRectangleRec(                                                            \
      (Rectangle){flip ? mid + (8 - (col) - (w)) * scale : x + (col) * scale,  \
                  y + (row) * scale, (w) * scale, (h) * scale},                \
      c)
  if (shy) {
    /* Hands over its eyes, peeking now and then. */
    bool peek = fmodf(time, 2.2f) > 1.9f;
    GHOST_PX(3, 6, 4, 3, dark);
    GHOST_PX(8, 6, 4, 3, dark);
    GHOST_PX(3, 6, 4, 2, hand);
    GHOST_PX(8, 6, 4, 2, hand);
    if (peek) {
      GHOST_PX(4, 6, 1, 1, dark);
    }
    GHOST_PX(3, 10, 2, 1, blush);
    GHOST_PX(11, 10, 2, 1, blush);
  } else {
    GHOST_PX(3, 5, 2, 4, dark);
    GHOST_PX(8, 5, 2, 4, dark);
    GHOST_PX(3, 5, 1, 1, hand);
    GHOST_PX(8, 5, 1, 1, hand);
    /* An open mouth. */
    GHOST_PX(5, 10, 3, 2, dark);
    GHOST_PX(2, 9, 1, 1, blush);
    GHOST_PX(10, 9, 1, 1, blush);
  }
#undef GHOST_PX
}
/* ---- The Stone King and its shockwaves ---- */

static const char *const CROWN_ART[] = {
    "o...o...o", "Yo.oYo.oY", "YYoYYYoYY",
    "YRYYBYYRY", "YYYYYYYYY", "ooooooooo",
};

static const char *const WAVE_ART[] = {
    "......oo..", ".....oWWo.", "....oWLLWo", "...oWLLLLo", "..oWLLMMLo",
    ".oWLLMMMLo", "oWLLMMMMSo", "oLMMMMMSSo", "oooooooooo",
};

/* The boss, a crusher grown huge with a crown, drawn scale times its
   in-game size with the middle of its bottom at (cx, bottom). sx and sy
   squash it; tint colours it. */
static void draw_stone_king(const Assets *assets, float cx, float bottom,
                            float scale, bool angry, bool flip, float sx,
                            float sy, Color tint) {
  /* The crusher's block fills 20 of its sprite's 24 pixels, 2 above its
     bottom edge. */
  float size = (float)assets_tile_size(SHEET_CHARACTERS);
  float k = 2.0f * scale;
  float w = size * k * sx;
  float h = size * k * sy;
  int sprite = angry ? CHAR_CRUSHER_ANGRY : CHAR_CRUSHER;
  int columns = (int)((float)assets->sheets[SHEET_CHARACTERS].width / size);
  Rectangle src = {(float)(sprite % columns) * size,
                   (float)(sprite / columns) * size, flip ? -size : size, size};
  Rectangle dest = {floorf(cx - w / 2), floorf(bottom + 2 * k * sy - h), w, h};
  DrawTexturePro(assets->sheets[SHEET_CHARACTERS], src, dest, (Vector2){0, 0},
                 0, tint);

  const PixelInk inks[] = {
      {'o', {120, 70, 20, tint.a}},
      {'Y', {255, 206, 70, tint.a}},
      {'R', {230, 60, 70, tint.a}},
      {'B', {90, 170, 255, tint.a}},
  };
  float block_top = bottom - 20 * k * sy;
  float cs = scale;
  draw_pixels(CROWN_ART, 6, floorf(cx - 4.5f * cs * 2),
              floorf(block_top - 10 * cs), false, cs * 2, 1, inks,
              (int)(sizeof(inks) / sizeof(inks[0])));
}

static void draw_boss(const Assets *assets, const Entity *e, float time) {
  float cx = e->x + e->w / 2;
  float bottom = e->y + e->h;
  bool flip = e->dir > 0;
  Color tint = WHITE;
  float sx = 1;
  float sy = 1;
  float shake = 0;
  bool angry = true;

  if (e->dying) {
    /* Shakes apart and sinks away. */
    float k = fmaxf(0, e->timer / GAME_BOSS_DEFEAT);
    shake = floorf(sinf(time * 60.0f) * 2.0f + 0.5f);
    sy = 0.4f + 0.6f * k;
    sx = 1.0f + 0.2f * (1 - k);
    tint = (Color){255, (unsigned char)(150 + 105 * k),
                   (unsigned char)(150 + 105 * k), (unsigned char)(255 * k)};
  } else {
    switch (e->index) {
    case 0: /* asleep, breathing */
      angry = false;
      sy = 1.0f + 0.03f * sinf(time * 2.0f);
      tint = (Color){200, 200, 215, 255};
      break;
    case 1: /* roaring */
      shake = floorf(sinf(time * 50.0f) * 1.5f + 0.5f);
      break;
    case 2: /* about to leap: crouches */
      if (e->timer < 0.18f) {
        sx = 1.12f;
        sy = 0.86f;
      }
      break;
    case 3: /* leaping */
      sx = 0.92f;
      sy = 1.08f;
      break;
    case 4: /* dazed */
      angry = false;
      sx = 1.08f;
      sy = 0.92f;
      break;
    default: /* hurt: flashing */
      tint = frame(time, 16, 2) == 0 ? (Color){255, 120, 120, 255}
                                     : (Color){255, 255, 255, 120};
      sx = 1.15f;
      sy = 0.8f;
      break;
    }
  }

  if (!e->dying || e->timer > GAME_BOSS_DEFEAT * 0.5f) {
    draw_shadow(cx, bottom, e->w * sx);
  }
  draw_stone_king(assets, cx + shake, bottom, 1, angry, flip, sx, sy, tint);

  /* Dazed, stars circle its head. */
  if (!e->dying && e->index == 4) {
    for (int i = 0; i < 3; i++) {
      float a = time * 5.0f + (float)i * 2.094f;
      float px = cx + cosf(a) * 16;
      float py = e->y - 12 + sinf(a) * 4;
      DrawRectangleRec((Rectangle){floorf(px) - 1, floorf(py), 3, 1},
                       (Color){255, 230, 120, 255});
      DrawRectangleRec((Rectangle){floorf(px), floorf(py) - 1, 1, 3},
                       (Color){255, 230, 120, 255});
    }
  }
}

static void draw_wave(const Entity *e, float time) {
  const PixelInk inks[] = {
      {'o', {67, 74, 95, 255}},    {'W', {255, 255, 255, 255}},
      {'L', {225, 218, 205, 255}}, {'M', {175, 165, 150, 255}},
      {'S', {125, 116, 105, 255}},
  };
  /* A little hop as it runs. */
  float hop = floorf(fabsf(sinf(time * 22.0f + e->home_x)) * 2.0f);
  draw_pixels(WAVE_ART, 9, floorf(e->x), floorf(e->y - hop), e->dir < 0, 1, 1,
              inks, (int)(sizeof(inks) / sizeof(inks[0])));
  /* Dust kicked up behind it. */
  for (int i = 1; i <= 3; i++) {
    float tx =
        e->dir > 0 ? e->x - (float)i * 4 : e->x + e->w + (float)i * 4 - 2;
    float ty = e->y + e->h - 2 - (float)((i * 7 + (int)(time * 30)) % 4);
    DrawRectangleRec((Rectangle){floorf(tx), floorf(ty), 2, 2},
                     (Color){225, 218, 205, (unsigned char)(200 / i)});
  }
}

/* ---- Diver birds, fish, wall crawlers, snowballs and mimics ---- */

/* A diver bird, 16 by 12, facing left: wings up, then wings down. */
static const char *const DIVER_UP[] = {
    "........oo......", ".......oWWo.....", "......oWWWo.....",
    "...ooooWWo......", "..oBBBBooBoooo..", ".oBWEBBBBBBBBBo.",
    "YYoBBBBBBBBBBo..", ".YoLLLBBBBBBo...", "..oLLLLLLBBo....",
    "...oooLLLoo.....", "................", "................",
};
static const char *const DIVER_DOWN[] = {
    "................", "................", "................",
    "...oooo.........", "..oBBBBooooooo..", ".oBWEBBBBBBBBBo.",
    "YYoBBBBBWWWBBo..", ".YoLLLBWWWWBo...", "..oLLLLWWWWo....",
    "...oooLoWWo.....", "........oo......", "................",
};

enum { DIVER_ROWS = (int)(sizeof(DIVER_UP) / sizeof(DIVER_UP[0])) };

/* A diver bird with its top-left at (x, y), facing left unless flip.
   Angry, its eye glows red. */
static void draw_diver(float x, float y, bool flip, float scale, float sy,
                       bool wings_up, bool angry, unsigned char alpha) {
  const PixelInk inks[] = {
      {'o', {52, 46, 70, alpha}},
      {'B', {94, 132, 196, alpha}},
      {'W', {150, 186, 236, alpha}},
      {'L', {236, 228, 214, alpha}},
      {'Y', {255, 196, 64, alpha}},
      {'E', angry ? (Color){230, 40, 50, alpha} : (Color){30, 26, 40, alpha}},
  };
  draw_pixels(wings_up ? DIVER_UP : DIVER_DOWN, DIVER_ROWS, x, y, flip, scale,
              sy, inks, (int)(sizeof(inks) / sizeof(inks[0])));
}

/* A fish, 14 by 12, heading up. */
static const char *const FISH_ART[] = {
    ".....oooo.....", "....oFFFFo....", "...oTFFFFTo...", "..oFEFFFFEFo..",
    "..oFFFFFFFFo..", ".ooFLLLLLLFoo.", "oRoFLLLLLLFoRo", "oRRoFLLLLFoRRo",
    ".oRoFFFFFFoRo.", "..o.oFFFFo.o..", "....oRRRRo....", "...oRRooRRo...",
};

enum { FISH_ROWS = (int)(sizeof(FISH_ART) / sizeof(FISH_ART[0])) };

/* A fish with its top-left at (x, y), heading up, or down if down. */
static void draw_fish(float x, float y, bool down, float scale, float sy,
                      unsigned char alpha) {
  const char *rows[FISH_ROWS];
  for (int r = 0; r < FISH_ROWS; r++) {
    rows[r] = FISH_ART[down ? FISH_ROWS - 1 - r : r];
  }
  const PixelInk inks[] = {
      {'o', {60, 40, 60, alpha}},    {'F', {240, 120, 70, alpha}},
      {'L', {255, 214, 160, alpha}}, {'R', {214, 70, 80, alpha}},
      {'E', {30, 24, 36, alpha}},    {'T', {255, 255, 255, alpha}},
  };
  draw_pixels(rows, FISH_ROWS, x, y, false, scale, sy, inks,
              (int)(sizeof(inks) / sizeof(inks[0])));
}

/* Right, down, left, up: the ways a wall crawler moves and clings. */
static const float CRAWL_WAYS[4][2] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}};

/* A wall crawler centred on (cx, cy): a spiny shell with legs toward the
   surface it clings to (cling, or -1 for none) and eyes toward where it
   goes (move). */
static void draw_crawler(float cx, float cy, float scale, int move, int cling,
                         float time, unsigned char alpha) {
  Color outline = {52, 30, 64, alpha};
  Color shell = {150, 80, 190, alpha};
  Color light = {200, 140, 230, alpha};
  Color spike = {236, 230, 240, alpha};
  float r = 6 * scale;

  if (cling >= 0) {
    /* Three legs, scuttling, toward the surface. */
    float lx = CRAWL_WAYS[cling][0];
    float ly = CRAWL_WAYS[cling][1];
    for (int i = -1; i <= 1; i++) {
      float wiggle = sinf(time * 18.0f + (float)i * 2.0f) * scale;
      float ox = cx + (-ly * (float)i * 4 * scale) + lx * (r - scale);
      float oy = cy + (lx * (float)i * 4 * scale) + ly * (r - scale);
      DrawRectangleRec(
          (Rectangle){floorf(ox + lx * 2 * scale - ly * wiggle - scale / 2),
                      floorf(oy + ly * 2 * scale + lx * wiggle - scale / 2),
                      2 * scale, 2 * scale},
          outline);
    }
  }

  /* Eight spines, turning slowly as it goes. */
  for (int i = 0; i < 8; i++) {
    float a = (float)i * 0.785f + time * 1.5f;
    Vector2 tip = {cx + cosf(a) * (r + 3 * scale),
                   cy + sinf(a) * (r + 3 * scale)};
    Vector2 b1 = {cx + cosf(a - 0.35f) * r, cy + sinf(a - 0.35f) * r};
    Vector2 b2 = {cx + cosf(a + 0.35f) * r, cy + sinf(a + 0.35f) * r};
    DrawTriangle(tip, b2, b1, spike);
    DrawTriangleLines(tip, b2, b1, outline);
  }
  DrawCircleV((Vector2){cx, cy}, r + scale, outline);
  DrawCircleV((Vector2){cx, cy}, r, shell);
  DrawCircleV((Vector2){cx - 2 * scale, cy - 2 * scale}, 2 * scale, light);

  /* Eyes looking where it goes. */
  float ex = CRAWL_WAYS[move][0] * 2 * scale;
  float ey = CRAWL_WAYS[move][1] * 2 * scale;
  for (int side = -1; side <= 1; side += 2) {
    float px = cx + ex - CRAWL_WAYS[move][1] * (float)side * 2.5f * scale;
    float py = cy + ey + CRAWL_WAYS[move][0] * (float)side * 2.5f * scale;
    DrawRectangleRec((Rectangle){floorf(px - scale), floorf(py - scale),
                                 2 * scale, 2 * scale},
                     (Color){255, 255, 255, alpha});
    DrawRectangleRec(
        (Rectangle){floorf(px + ex / 2), floorf(py + ey / 2), scale, scale},
        outline);
  }
}

/* A snowball size across, standing on (cx, bottom), rolled by angle
   radians, with a scowl toward dir (-1 or 1). */
static void draw_snowball(float cx, float bottom, float size, float angle,
                          int dir, float sy, unsigned char alpha) {
  float r = size / 2;
  float cy = bottom - r * sy;
  Color outline = {70, 96, 130, alpha};
  DrawEllipse((int)cx, (int)cy, r + 1, (r + 1) * sy, outline);
  DrawEllipse((int)cx, (int)cy, r, r * sy, (Color){246, 250, 255, alpha});
  DrawEllipse((int)(cx + r * 0.25f), (int)(cy + r * 0.3f * sy), r * 0.6f,
              r * 0.5f * sy, (Color){206, 226, 246, alpha});
  /* Lumps that turn as it rolls. */
  for (int i = 0; i < 3; i++) {
    float a = angle + (float)i * 2.09f;
    DrawRectangleRec((Rectangle){floorf(cx + cosf(a) * r * 0.6f),
                                 floorf(cy + sinf(a) * r * 0.6f * sy), 2, 2},
                     (Color){180, 204, 230, alpha});
  }
  if (sy < 1) {
    return;
  }
  /* Two angry eyes on the side it rolls toward. */
  float fx = cx + (float)dir * r * 0.35f;
  for (int side = -1; side <= 1; side += 2) {
    float px = floorf(fx + (float)side * r * 0.3f);
    float py = floorf(cy - r * 0.25f);
    DrawRectangleRec((Rectangle){px, py, 2, 2}, (Color){40, 40, 60, alpha});
    DrawRectangleRec(
        (Rectangle){px - 1, py - 2 + (float)(side * dir > 0), 4, 1}, outline);
  }
}

/* A mimic on its coin box sprite, top-left at (x, y). open is how wide
   its mouth gapes in pixels, 0 shut. */
static void draw_mimic(const Assets *assets, float x, float y, float scale,
                       float sy, float open, unsigned char alpha) {
  float size = T * scale;
  Color tint = {255, 255, 255, alpha};
  if (sy < 1) {
    assets_draw_scaled(assets, SHEET_TILES, SPRITE_BOX, x, y + size * (1 - sy),
                       false, scale, sy, tint);
    return;
  }
  if (scale == 1.0f) {
    assets_draw(assets, SHEET_TILES, SPRITE_BOX, x, y, false, tint);
  } else {
    assets_draw_scaled(assets, SHEET_TILES, SPRITE_BOX, x, y, false, scale,
                       scale, tint);
  }
  if (open <= 0) {
    return;
  }
  /* A dark mouth across its middle, lined with teeth, and mean eyes. */
  float top = y + 9 * scale - open * scale / 2;
  Color dark = {40, 16, 30, alpha};
  Color tooth = {255, 255, 255, alpha};
  DrawRectangleRec(
      (Rectangle){x + 2 * scale, floorf(top), 14 * scale, open * scale}, dark);
  DrawRectangleRec((Rectangle){x + 6 * scale,
                               floorf(top + open * scale - 2 * scale),
                               6 * scale, 2 * scale},
                   (Color){230, 80, 110, alpha});
  for (int i = 0; i < 4; i++) {
    float tx = x + (3 + (float)i * 3.5f) * scale;
    DrawRectangleRec((Rectangle){floorf(tx), floorf(top), 2 * scale, 2 * scale},
                     tooth);
    DrawRectangleRec((Rectangle){floorf(tx + 1.5f * scale),
                                 floorf(top + open * scale - 2 * scale),
                                 2 * scale, 2 * scale},
                     tooth);
  }
  DrawRectangleRec(
      (Rectangle){x + 4 * scale, floorf(top - 4 * scale), 3 * scale, 2 * scale},
      dark);
  DrawRectangleRec((Rectangle){x + 11 * scale, floorf(top - 4 * scale),
                               3 * scale, 2 * scale},
                   dark);
}

void render_emote(const Assets *assets, Emote emote, float cx, float bottom,
                  float age, float time) {
  if (emote == EMOTE_NONE) {
    return;
  }
  /* It pops up a little larger, then settles, bobbing gently. */
  float pop = age < 0.12f  ? age / 0.12f * 1.25f
              : age < 0.2f ? 1.25f - (age - 0.12f) / 0.08f * 0.25f
                           : 1.0f;
  float bob = floorf(sinf(time * 4.0f) * 1.0f + 0.5f);
  float size = 16 * pop;
  Rectangle src = {(float)((int)emote % 10) * 16, (float)((int)emote / 10) * 16,
                   16, 16};
  Rectangle dest = {floorf(cx - size / 2), floorf(bottom - size + bob), size,
                    size};
  DrawTexturePro(assets->sheets[SHEET_EMOTES], src, dest, (Vector2){0, 0}, 0,
                 WHITE);
}

/* What an enemy shows in a bubble over its head, if anything, from what
   it is doing. */
static Emote enemy_emote(const Game *game, const Entity *e) {
  if (e->dying) {
    return EMOTE_NONE;
  }
  const Player *p = &game->player;
  float dx = fabsf(p->x - e->x);
  bool near = dx < 9 * T && fabsf(p->y - e->y) < 6 * T;
  switch (e->type) {
  case ENT_DIVER:
    return e->index == 1 ? EMOTE_EXCLAIM : EMOTE_NONE;
  case ENT_RED_WALKER:
    return e->index ? EMOTE_ANGER : EMOTE_NONE;
  case ENT_PUMPKIN:
    return e->index == 0   ? (near ? EMOTE_SLEEP : EMOTE_NONE)
           : e->index == 1 ? EMOTE_EXCLAIM
                           : EMOTE_NONE;
  case ENT_BIG_WALKER:
    return e->index == 1 ? EMOTE_ANGRY : EMOTE_NONE;
  case ENT_BOSS:
    switch (e->index) {
    case 0:
      return near ? EMOTE_SLEEPS : EMOTE_NONE;
    case 1:
      return EMOTE_ANGER;
    case 4:
      return EMOTE_SWIRL;
    default:
      return EMOTE_NONE;
    }
  case ENT_MIMIC:
    /* Never while hiding, which would give it away. */
    return e->index == 1 ? EMOTE_LAUGH : EMOTE_NONE;
  case ENT_GHOST:
    return e->index ? EMOTE_DOTS : EMOTE_NONE;
  default:
    return EMOTE_NONE;
  }
}

static bool in_view(View view, float x, float y, float w, float h);

static void draw_enemy_emotes(const Assets *assets, const Game *game, View view,
                              float time) {
  for (int i = 0; i < game->entity_count; i++) {
    const Entity *e = &game->entities[i];
    if (!e->alive || !in_view(view, e->x, e->y - 2 * T, e->w, e->h + 2 * T)) {
      continue;
    }
    Emote emote = enemy_emote(game, e);
    /* Drawn settled: an enemy's state does not say when it began. */
    render_emote(assets, emote, e->x + e->w / 2, e->y - 2, 1.0f, time);
  }
}

static void draw_secret_door(const Assets *assets, float tx, float ty,
                             float time, unsigned char alpha) {
  Color tint = {215, 175, 255, alpha};
  assets_draw(assets, SHEET_TILES, SPRITE_DOOR_CAP, tx, ty - 2 * T, false,
              tint);
  assets_draw(assets, SHEET_TILES, SPRITE_DOOR_TOP, tx, ty - T, false, tint);
  assets_draw(assets, SHEET_TILES, SPRITE_DOOR, tx, ty, false, tint);
  /* Sparkles twinkle around it. */
  for (int i = 0; i < 4; i++) {
    float a = fmaxf(0, sinf(time * 3.0f + (float)i * 1.9f));
    float sx = tx + (float)((i * 7 + 3) % 18);
    float sy = ty - 2 * T + (float)((i * 13 + 5) % 50);
    DrawRectangleRec((Rectangle){sx, sy, 1, 1},
                     (Color){255, 240, 255, (unsigned char)(a * alpha)});
  }
}

enum { FARM_PUMPKIN = 4, FARM_JACK = 5 };

bool render_piece_icon(const Assets *assets, char c, float cx, float bottom,
                       float scale, unsigned char alpha) {
  float x = floorf(cx - 9 * scale);
  switch (c) {
  case 'T':
    draw_turret(x, bottom - (float)TURRET_ROWS * scale, false, scale, 1, 0,
                alpha);
    return true;
  case 'F':
    draw_flame(x, bottom, scale, 14 * scale, false, 0.3f, alpha);
    return true;
  case 'v':
    draw_icicle(floorf(cx - 4 * scale), bottom - 16 * scale, scale, 1, alpha);
    return true;
  case 'J':
    draw_sheet_sprite(assets, SHEET_FARM, FARM_JACK, cx, bottom, scale, false,
                      (Color){255, 255, 255, alpha});
    return true;
  case 'R':
    draw_sheet_sprite(assets, SHEET_CHARACTERS_RED, CHAR_WALKER, cx,
                      bottom + 3 * scale, scale * 0.75f, false,
                      (Color){255, 255, 255, alpha});
    return true;
  case 'G':
    draw_ghost(floorf(cx - 8 * scale), bottom - 17 * scale, false, scale, 1,
               false, 0, alpha);
    return true;
  case '[':
    draw_switch_block(x, bottom - T * scale, scale, false, true, alpha);
    return true;
  case ']':
    /* Faded, as it starts open. */
    draw_switch_block(x, bottom - T * scale, scale, true, true,
                      (unsigned char)(alpha / 2));
    return true;
  case '%':
    draw_sheet_sprite(assets, SHEET_TILES, 122, cx, bottom, scale, false,
                      (Color){255, 255, 255, (unsigned char)(alpha / 2)});
    DrawRectangleLinesEx((Rectangle){x + scale, bottom - (T - 1) * scale,
                                     (T - 2) * scale, (T - 2) * scale},
                         scale, (Color){200, 160, 255, alpha});
    return true;
  case 'E':
    draw_sheet_sprite(assets, SHEET_TILES, SPRITE_DOOR, cx, bottom, scale,
                      false, (Color){215, 175, 255, alpha});
    return true;
  case 'd':
    draw_diver(x + scale, bottom - 13 * scale, false, scale, 1, true, false,
               alpha);
    return true;
  case 'p':
    draw_fish(x + 2 * scale, bottom - 14 * scale, false, scale, 1, alpha);
    return true;
  case 'a':
    draw_crawler(cx, bottom - 9 * scale, scale, 2, 1, 0, alpha);
    return true;
  case 's':
    draw_snowball(cx, bottom - scale, 14 * scale, 0, -1, 1, alpha);
    return true;
  case 'Q':
    draw_mimic(assets, x, bottom - T * scale, scale, 1, 4, alpha);
    return true;
  case 'K':
    draw_stone_king(assets, cx, bottom, scale * 0.5f, true, false, 1, 1,
                    (Color){255, 255, 255, alpha});
    return true;
  default:
    return false;
  }
}

static const char *const SHOT_ART[] = {
    "..oooo..", ".oKKLWo.", "oKKKKLLo", "oKKKKKLo",
    "oKKKKKKo", "oSKKKKKo", ".oSSKKo.", "..oooo..",
};

static void draw_shot(const Entity *e) {
  /* A short fading trail behind it. */
  for (int i = 1; i <= 2; i++) {
    float tx = e->x - (float)(e->dir * i * 4) + 2;
    DrawRectangleRec((Rectangle){floorf(tx), floorf(e->y) + 2, 4, 4},
                     (Color){220, 225, 231, (unsigned char)(120 / i)});
  }
  const PixelInk inks[] = {
      {'o', {38, 40, 56, 255}},    {'K', {90, 96, 120, 255}},
      {'L', {170, 176, 196, 255}}, {'W', {255, 255, 255, 255}},
      {'S', {67, 74, 95, 255}},
  };
  draw_pixels(SHOT_ART, 8, floorf(e->x), floorf(e->y), e->dir < 0, 1, 1, inks,
              (int)(sizeof(inks) / sizeof(inks[0])));
}

static void draw_entity(const Assets *assets, const ThemeArt *art,
                        const Game *game, const Entity *e, float time) {
  float bob = floorf(sinf(time * 3.0f + (float)e->tx) * 1.5f);
  float tx = (float)e->tx * T;
  float ty = (float)e->ty * T;

  switch (e->type) {
  case ENT_COIN:
    assets_draw(assets, SHEET_TILES,
                frame(time + (float)e->tx * 0.1f, 5, 4) == 3 ? SPRITE_COIN_EDGE
                                                             : SPRITE_COIN,
                tx, ty + bob, false, WHITE);
    break;
  case ENT_GEM:
    assets_draw(assets, SHEET_TILES, SPRITE_GEM, tx, ty + bob, false, WHITE);
    break;
  case ENT_HEART:
    assets_draw(assets, SHEET_TILES, SPRITE_HEART_FULL, tx, ty + bob, false,
                WHITE);
    break;
  case ENT_KEY:
    assets_draw(assets, SHEET_TILES, SPRITE_KEY, tx, ty + bob, false, WHITE);
    break;
  case ENT_FOOD: {
    int count = (int)(sizeof(FOOD) / sizeof(FOOD[0]));
    assets_draw(assets, SHEET_FOOD, FOOD[hash(e->tx, e->ty) % (unsigned)count],
                tx, ty + bob, false, WHITE);
    break;
  }
  case ENT_SPRING:
    assets_draw(assets, SHEET_TILES,
                e->timer > 0 ? SPRITE_SPRING_PRESSED : SPRITE_SPRING, tx, ty,
                false, WHITE);
    break;
  case ENT_CHECKPOINT: {
    bool active = e->index != 0;
    Color tint = active ? WHITE : (Color){140, 140, 150, 255};
    assets_draw(assets, SHEET_TILES, SPRITE_POLE, tx, ty, false, tint);
    assets_draw(assets, SHEET_TILES,
                SPRITE_FLAG + (active ? frame(time, 4, 2) : 0), tx, ty - T,
                false, tint);
    break;
  }
  case ENT_DOOR:
    assets_draw(assets, SHEET_TILES, SPRITE_DOOR_CAP, tx, ty - 2 * T, false,
                WHITE);
    assets_draw(assets, SHEET_TILES, SPRITE_DOOR_TOP, tx, ty - T, false, WHITE);
    assets_draw(assets, SHEET_TILES, SPRITE_DOOR, tx, ty, false, WHITE);
    break;
  case ENT_WALKER:
    if (e->dying) {
      draw_character(assets, CHAR_WALKER_FLAT, e->x, e->y, e->w, e->h,
                     e->dir > 0, 1.2f, 0.5f, WHITE);
    } else {
      draw_shadow(e->x + e->w / 2, e->y + e->h, e->w);
      draw_character(assets, CHAR_WALKER + frame(e->t, 5, 2), e->x, e->y, e->w,
                     e->h, e->dir > 0, 1, 1, WHITE);
    }
    break;
  case ENT_BIG_WALKER:
    if (e->dying) {
      draw_character(assets, CHAR_BIG_WALKER_FLAT, e->x, e->y, e->w, e->h,
                     e->dir > 0, 1.1f, 0.6f, WHITE);
    } else {
      bool squashed = e->timer > 0;
      Color tint = e->index > 1 ? WHITE : (Color){255, 190, 190, 255};
      draw_shadow(e->x + e->w / 2, e->y + e->h, e->w);
      draw_character(assets,
                     CHAR_BIG_WALKER + frame(e->t, e->index > 1 ? 4 : 8, 2),
                     e->x, e->y, e->w, e->h, e->dir > 0, squashed ? 1.15f : 1,
                     squashed ? 0.75f : 1, tint);
    }
    break;
  case ENT_SPIKY: {
    static const int STEPS[] = {0, 1, 2, 1};
    draw_shadow(e->x + e->w / 2, e->y + e->h, e->w);
    draw_character(assets, CHAR_SPIKY + STEPS[frame(e->t, 6, 4)], e->x, e->y,
                   e->w, e->h, e->dir > 0, 1, 1, WHITE);
    break;
  }
  case ENT_HOPPER: {
    bool airborne = e->vy != 0;
    if (e->dying) {
      draw_character(assets, CHAR_HOPPER, e->x, e->y, e->w, e->h, e->dir > 0,
                     1.2f, 0.5f, WHITE);
    } else {
      /* Crouches just before a hop. */
      bool crouch = !airborne && e->timer < 0.15f;
      draw_character(assets, airborne ? CHAR_HOPPER_JUMP : CHAR_HOPPER, e->x,
                     e->y + 3, e->w, e->h, e->dir > 0, crouch ? 1.15f : 1,
                     crouch ? 0.85f : 1, WHITE);
    }
    break;
  }
  case ENT_BAT: {
    static const int FLAP[] = {0, 1, 2, 1};
    int sprite = CHAR_BAT + FLAP[frame(e->t, 10, 4)];
    if (e->dying) {
      draw_character(assets, sprite, e->x, e->y + 4, e->w, e->h, e->dir > 0,
                     1.2f, 0.5f, WHITE);
    } else {
      draw_character(assets, sprite, e->x, e->y + 4, e->w, e->h, e->dir > 0, 1,
                     1, WHITE);
    }
    break;
  }
  case ENT_SAW:
    draw_spinning(assets, SHEET_CHARACTERS, CHAR_SAW, e->x + e->w / 2,
                  e->y + e->h / 2, e->t * 360.0f);
    break;
  case ENT_CRUSHER: {
    const Player *p = &game->player;
    float px = p->x + (float)PLAYER_WIDTH / 2.0f;
    bool near = fabsf(px - (e->x + e->w / 2)) < 3 * T && p->y > e->y;
    bool angry = e->index == 1 || e->index == 2 || near;
    float shake = e->index == 0 && near ? floorf(sinf(time * 40.0f)) : 0;
    draw_character(assets, angry ? CHAR_CRUSHER_ANGRY : CHAR_CRUSHER,
                   e->x + shake, e->y + 2, e->w, e->h, false, 1, 1, WHITE);
    break;
  }
  case ENT_LEVER: {
    int sprite = e->index ? SPRITE_LEVER + 2 : SPRITE_LEVER;
    if (e->timer > 0) {
      sprite = SPRITE_LEVER + 1;
    }
    assets_draw(assets, SHEET_TILES, sprite, tx, ty, false, WHITE);
    break;
  }
  case ENT_BUTTON:
    assets_draw(assets, SHEET_TILES,
                e->touching ? SPRITE_BUTTON_DOWN : SPRITE_BUTTON, tx, ty, false,
                WHITE);
    break;
  case ENT_TURRET: {
    /* Glowing up to firing, with a shiver at the end; flattened when
       stomped. */
    float glow =
        e->index == 1 ? 1.0f - fmaxf(0, e->timer) / GAME_TURRET_WARN : 0;
    float shiver = glow > 0.6f ? floorf(sinf(time * 50.0f) + 0.5f) : 0;
    float bottom = (float)e->ty * T + T;
    if (!e->dying) {
      draw_shadow(e->x + e->w / 2, bottom, e->w);
    }
    draw_turret((float)e->tx * T + shiver, bottom - (float)TURRET_ROWS,
                e->dir < 0, 1, e->dying ? 0.45f : 1, glow, 255);
    break;
  }
  case ENT_SHOT:
    draw_shot(e);
    break;
  case ENT_WAVE:
    draw_wave(e, time);
    break;
  case ENT_BOSS:
    draw_boss(assets, e, time);
    break;
  case ENT_SECRET_DOOR:
    draw_secret_door(assets, tx, ty, time, 255);
    break;
  case ENT_RED_WALKER:
    if (e->dying) {
      draw_character_from(assets, SHEET_CHARACTERS_RED, CHAR_WALKER_FLAT, e->x,
                          e->y, e->w, e->h, e->dir > 0, 1.2f, 0.5f, WHITE);
    } else {
      /* Charging, it scurries. */
      draw_shadow(e->x + e->w / 2, e->y + e->h, e->w);
      draw_character_from(assets, SHEET_CHARACTERS_RED,
                          CHAR_WALKER + frame(e->t, e->index ? 14 : 5, 2), e->x,
                          e->y - (e->index ? 1 : 0), e->w, e->h, e->dir > 0, 1,
                          1, WHITE);
    }
    break;
  case ENT_GHOST: {
    /* Shy while watched: it hides its face and fades a little. */
    unsigned char alpha = e->index ? 170 : 235;
    float hover = e->index ? 0 : floorf(sinf(e->t * 3.0f) * 1.5f);
    draw_ghost(floorf(e->x + e->w / 2 - 8), floorf(e->y + e->h - 14 + hover),
               e->dir > 0, 1, e->dying ? 0.5f : 1, e->index != 0, e->t, alpha);
    break;
  }
  case ENT_PUMPKIN: {
    float cx = e->x + e->w / 2;
    float bottom = e->y + e->h;
    if (e->dying) {
      assets_draw_scaled(assets, SHEET_FARM, FARM_JACK, cx - T / 2, bottom - T,
                         false, 1.25f, 0.5f, WHITE);
    } else if (e->index == 0) {
      draw_sheet_sprite(assets, SHEET_FARM, FARM_PUMPKIN, cx, bottom, 1, false,
                        WHITE);
    } else if (e->index == 1) {
      /* Waking: lit, and shivering. */
      float shiver = floorf(sinf(time * 45.0f) + 0.5f);
      draw_sheet_sprite(assets, SHEET_FARM, FARM_JACK, cx + shiver, bottom, 1,
                        e->dir > 0, WHITE);
    } else {
      float angle = (e->x - e->home_x) / 7.0f * 57.3f;
      draw_spinning(assets, SHEET_FARM, FARM_JACK, cx, bottom - T / 2, angle);
    }
    break;
  }
  case ENT_FLAME: {
    float bottom = (float)e->ty * T + T;
    draw_flame((float)e->tx * T, bottom, 1, e->h, e->index == 1, time, 255);
    break;
  }
  case ENT_ICICLE: {
    float x = (float)e->tx * T + 5;
    if (e->index == 3) {
      /* Growing back over the last half second. */
      float grown = 1.0f - e->timer / 0.5f;
      if (grown > 0) {
        draw_icicle(x, (float)e->ty * T, 1, fminf(grown, 1), 255);
      }
    } else {
      float shake = e->index == 1 ? floorf(sinf(time * 60.0f) + 0.5f) : 0;
      draw_icicle(x + shake, e->y, 1, 1, 255);
    }
    break;
  }
  case ENT_DIVER: {
    /* Its cry: wings beating fast and a red eye, with a shiver. Swooping,
       wings tucked. */
    bool aiming = e->index == 1;
    bool swooping = e->index == 2;
    float shiver = aiming ? floorf(sinf(time * 50.0f) + 0.5f) : 0;
    bool up = swooping ? false : frame(e->t, aiming ? 20 : 8, 2) == 0;
    draw_diver(floorf(e->x + e->w / 2 - 8 + shiver), floorf(e->y + e->h - 11),
               e->dir > 0, 1, e->dying ? 0.5f : 1, up, aiming || swooping, 255);
    break;
  }
  case ENT_FISH:
    draw_fish(floorf(e->x + e->w / 2 - 7), floorf(e->y), e->vy > 0, 1,
              e->dying ? 0.5f : 1, 255);
    break;
  case ENT_CRAWLER:
    draw_crawler(floorf(e->x + e->w / 2), floorf(e->y + e->h / 2), 1, e->index,
                 e->dir == 0 ? -1 : e->count, e->t, 255);
    break;
  case ENT_SNOWBALL: {
    /* Squashed for a moment after a stomp. */
    float sy = e->dying ? 0.4f : e->timer > 0 ? 0.7f : 1;
    float angle = (e->x - e->home_x) / fmaxf(e->w / 2, 1);
    if (!e->dying) {
      draw_shadow(e->x + e->w / 2, e->y + e->h, e->w);
    }
    draw_snowball(e->x + e->w / 2, e->y + e->h, e->w, angle, e->dir, sy, 255);
    break;
  }
  case ENT_MIMIC: {
    float open = 0;
    float lift = 0;
    if (e->index == 0) {
      /* Hiding, it gives itself away now and then with a twitch. */
      if (fmodf(e->t + (float)e->tx * 0.7f, 3.2f) < 0.15f) {
        open = 1;
        lift = -1;
      }
    } else {
      open = e->vy != 0 ? 6 : 3 + floorf(sinf(e->t * 8.0f) + 1);
    }
    draw_mimic(assets, floorf(e->x + e->w / 2 - T / 2),
               floorf(e->y + e->h - T + lift), 1, e->dying ? 0.5f : 1, open,
               255);
    break;
  }
  case ENT_PLATFORM_H:
  case ENT_PLATFORM_V: {
    const int *mover = e->type == ENT_PLATFORM_H ? art->mover : art->mover_v;
    for (int i = 0; i < 3; i++) {
      assets_draw(assets, art->mover_sheet, mover[i], e->x + (float)i * T, e->y,
                  false, WHITE);
    }
    break;
  }
  case ENT_DECOR:
    assets_draw(assets, art->decor_sheet,
                art->decor[hash(e->tx, e->ty) % (unsigned)art->decor_count], tx,
                ty, false, WHITE);
    break;
  }
}

static void draw_player(const Assets *assets, const Game *game, int skin,
                        float time) {
  const Player *p = &game->player;
  int base = render_skin_sprite(skin);
  float w = (float)PLAYER_WIDTH;
  float h = (float)PLAYER_HEIGHT;
  bool flip = p->facing < 0;

  if (game->status == GAME_DEAD || game->status == GAME_OVER) {
    float size = (float)assets_tile_size(SHEET_CHARACTERS);
    Rectangle src = {(float)(base % 9) * size, (float)(base / 9) * size, size,
                     -size};
    Rectangle dest = {floorf(p->x + w / 2 - size / 2), floorf(p->y + h - size),
                      size, size};
    DrawTexturePro(assets->sheets[SHEET_CHARACTERS], src, dest, (Vector2){0, 0},
                   0, WHITE);
    return;
  }

  /* Blink while invulnerable after a hit. */
  if (p->invulnerable > 0 && frame(time, 14, 2) == 0) {
    return;
  }

  int sprite = base;
  float sx = 1;
  float sy = 1;
  if (p->climbing) {
    flip = frame(p->y * 0.06f, 1, 2) == 0;
    sprite = base + 1;
  } else if (!p->on_ground) {
    sprite = base + 1;
    if (p->vy < -150.0f) {
      sx = 0.9f;
      sy = 1.1f;
    }
  } else if (p->walk_time > 0) {
    sprite = base + frame(p->walk_time, 8, 2);
  }
  /* Squashed from a landing: wider and shorter, feet kept on the ground. */
  if (p->on_ground && p->squash > 0) {
    sx = 1.0f + 0.3f * p->squash;
    sy = 1.0f - 0.25f * p->squash;
  }

  if (p->on_ground) {
    draw_shadow(p->x + w / 2, p->y + h + 1, w);
  }
  draw_character(assets, sprite, p->x, p->y + 1, w, h, flip, sx, sy, WHITE);
}

static bool in_view(View view, float x, float y, float w, float h) {
  const float margin = 2 * T;
  return x + w > view.x - margin && x < view.x + view.width + margin &&
         y + h > view.y - margin && y < view.y + view.height + margin;
}

void render_ghost(const Assets *assets, float x, float y, unsigned flags,
                  int skin, float time) {
  int base = render_skin_sprite(skin);
  int sprite = base;
  bool flip = (flags & GHOST_LEFT) != 0;
  if ((flags & (GHOST_AIRBORNE | GHOST_CLIMBING)) != 0) {
    sprite = base + 1;
  } else if ((flags & GHOST_WALKING) != 0) {
    sprite = base + frame(time, 8, 2);
  }
  draw_character(assets, sprite, x, y + 1, (float)PLAYER_WIDTH,
                 (float)PLAYER_HEIGHT, flip, 1, 1, (Color){200, 230, 255, 110});
}

/* ---- Floating specks: snow, embers, leaves, dust ---- */

static void draw_specks(const ThemeArt *art, View view, float time) {
  if (art->specks == 0) {
    return;
  }

  const int count = art->specks == 4 ? 24 : 48;
  for (int i = 0; i < count; i++) {
    unsigned h = hash(i, 91);
    float depth = 0.5f + (float)(h % 50) / 100.0f;
    float speed = 6.0f + (float)((h >> 6) % 20);
    float sx = (float)((h >> 3) % 1000) / 1000.0f;
    float sy = (float)((h >> 13) % 1000) / 1000.0f;
    float x = sx * (view.width + 40);
    float y = sy * (view.height + 40);
    float sway = sinf(time * 1.3f + (float)i) * 6.0f;
    Color c = art->speck_color;
    float size = depth > 0.8f ? 2 : 1;

    switch (art->specks) {
    case 1: /* snow falls */
      y += time * speed * depth * 1.5f;
      x += sway;
      break;
    case 2: /* embers rise */
      y -= time * speed * depth * 1.6f;
      x += sway * 0.5f;
      c.a = (unsigned char)(150 + 100 * sinf(time * 5.0f + (float)i));
      break;
    case 3: /* leaves drift down and across */
      if (i % 3 != 0) {
        continue;
      }
      y += time * speed * 0.8f;
      x += time * speed * 0.6f + sway * 2.0f;
      size = 2;
      break;
    case 5: /* sparkles twinkle in place */
      c.a =
          (unsigned char)(fmaxf(0, sinf(time * 2.5f + (float)i * 1.7f)) * 220);
      size = i % 4 == 0 ? 2 : 1;
      break;
    default: /* dust hangs in the air */
      x += time * speed * 0.3f + sway;
      y += sinf(time * 0.7f + (float)i) * 8.0f;
      c.a = 110;
      break;
    }

    /* Wrapped to the view, moving with the world at their depth. */
    float wx = fmodf(x - view.x * depth, view.width + 40);
    float wy = fmodf(y - view.y * depth, view.height + 40);
    if (wx < 0) {
      wx += view.width + 40;
    }
    if (wy < 0) {
      wy += view.height + 40;
    }
    DrawRectangle((int)(view.x + wx - 20), (int)(view.y + wy - 20), (int)size,
                  (int)size, c);
  }
}

void render_world(const Assets *assets, const Game *game, View view, int skin,
                  float time) {
  const ThemeArt *art = art_for(game->level.theme);
  int x0 = (int)floorf(view.x / T) - 1;
  int x1 = (int)floorf((view.x + view.width) / T) + 1;
  int y0 = (int)floorf(view.y / T) - 1;
  int y1 = (int)floorf((view.y + view.height) / T) + 1;
  int cx0 = x0 < 0 ? 0 : x0;
  int cx1 = x1 >= game->level.width ? game->level.width - 1 : x1;
  int cy0 = y0 < 0 ? 0 : y0;
  int cy1 = y1 >= game->level.height ? game->level.height - 1 : y1;

  draw_back_layer(assets, art, game, cx0, cx1, cy0, cy1, time);
  draw_back_shadows(game, cx0, cx1, cy0, cy1);
  draw_stems(assets, art, game, cx0, cx1, cy0, cy1);
  draw_tracks(assets, game, x0, x1);

  for (int i = 0; i < game->entity_count; i++) {
    const Entity *e = &game->entities[i];
    if (e->type == ENT_DECOR && in_view(view, e->x, e->y, e->w, e->h)) {
      draw_entity(assets, art, game, e, time);
    }
    if (e->type == ENT_CRUSHER && e->alive &&
        in_view(view, e->x, e->y - 12 * T, e->w, e->h + 12 * T)) {
      draw_crusher_chain(assets, art, game, e);
    }
  }

  for (int y = cy0; y <= cy1; y++) {
    for (int x = cx0; x <= cx1; x++) {
      draw_tile(assets, art, game, x, y);
    }
  }

  for (int i = 0; i < game->entity_count; i++) {
    const Entity *e = &game->entities[i];
    if (e->alive && e->type != ENT_DECOR &&
        in_view(view, e->x, e->y - 2 * T, e->w, e->h + 2 * T)) {
      draw_entity(assets, art, game, e, time);
    }
  }

  /* A level still being drawn in the editor may have no start yet. */
  if (game->level.start_x >= 0) {
    draw_player(assets, game, skin, time);
  }

  draw_enemy_emotes(assets, game, view, time);

  draw_fake_walls(assets, art, game, cx0, cx1, cy0, cy1);

  for (int y = cy0; y <= cy1; y++) {
    for (int x = cx0; x <= cx1; x++) {
      draw_water(assets, art, game, x, y, time);
    }
  }

  draw_specks(art, view, time);
}
