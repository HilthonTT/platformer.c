/* Writes the website's enemy pages into site/enemies/: an index, and for
   every kind of enemy a page with a short clip of it, drawn by the game's
   own renderer, and what it does and how to beat it.

     make enemy-pages

   Each clip plays a small scene built for it here. Where the player is in
   a scene, they stand where they start and are hit as in the game: knocked
   back, flashing, then walking back to their place. They never lose the
   last heart, so the enemy can be watched for the whole clip. Needs a display
   and raylib built by make, like `make media`. */

#include "assets.h"
#include "game.h"
#include "level.h"
#include "levels.h"
#include "render.h"

#include <math.h>
#include <msf_gif.h>
#include <raylib.h>
#include <stdio.h>
#include <string.h>

enum {
  /* Pixels per game pixel in the clips. */
  SCALE = 3,
  /* Steps of the game (120 a second) per GIF frame, and steps a clip. */
  STEPS_PER_FRAME = 6,
  CLIP_STEPS = 4 * 120,
};

typedef enum {
  STOMP_YES,
  STOMP_NO,
  STOMP_TWICE,
  STOMP_DAZED,
} Stomp;

typedef struct Enemy Enemy;

/* Changes the scene before step `step` of the clip: wakes an enemy, moves
   the player, and so on. */
typedef void (*Script)(Game *game, Entity *e, int step);

struct Enemy {
  const char *slug;
  const char *name;
  char c;
  EntityType type;
  Theme theme;
  /* The scene: a map with no header, rows separated by newlines. */
  const char *map;
  Script script;
  /* The step the still picture for the index is taken at. */
  int poster;
  Stomp stomp;
  /* The emote it shows and when, or EMOTE_NONE. */
  Emote emote;
  const char *emote_when;
  const char *summary;
  /* Paragraphs, already HTML. */
  const char *about;
  const char *beat;
};

/* ---- Scripts ---- */

static void wake_mimic(Game *game, Entity *e, int step) {
  (void)game;
  if (step == 150) {
    e->index = 1;
    e->timer = 0.3f;
  }
}

static void roar(Game *game, Entity *e, int step) {
  (void)game;
  /* Awake from the start, but held in place for its roar, then dazed. */
  if (step == 0) {
    e->index = 1;
    e->timer = 1.4f;
  }
  if (step == 300) {
    e->index = 4;
    e->timer = 2.0f;
  }
}

static void big_walker_angry(Game *game, Entity *e, int step) {
  (void)game;
  if (step == 200) {
    e->index = 1;
    e->timer = 0.3f;
  }
}

/* ---- The enemies ---- */

static const Enemy ENEMIES[] = {
    {"walker", "Walker", 'w', ENT_WALKER, THEME_GRASS,
     "        \n"
     "        \n"
     "   w    \n"
     "########\n",
     NULL, 100, STOMP_YES, EMOTE_NONE, NULL,
     "The first enemy you meet: it walks, and you stomp it.",
     "<p>A walker strolls back and forth along the ground. It turns around at "
     "walls, at the edge of a ledge and before spikes, so it never leaves the "
     "stretch of floor it starts on.</p>",
     "<p>Jump on it. Hold jump as you land to bounce higher off it, and stomp "
     "more enemies before you touch the ground to double the points each "
     "time.</p>"},
    {"spiky-walker", "Spiky walker", 'x', ENT_SPIKY, THEME_SAND,
     "        \n"
     "        \n"
     "   x    \n"
     "########\n",
     NULL, 100, STOMP_NO, EMOTE_NONE, NULL,
     "A slower walker wearing a coat of spikes.",
     "<p>It walks like a walker, turning at walls and ledges, but slower, and "
     "its back is covered in spikes.</p>",
     "<p>Don't land on it: jump clean over it, or wait for it to turn "
     "around.</p>"},
    {"big-walker", "Big walker", 'W', ENT_BIG_WALKER, THEME_FARM,
     "         \n"
     "         \n"
     "    W    \n"
     "#########\n",
     big_walker_angry, 260, STOMP_TWICE, EMOTE_ANGRY, "after the first stomp",
     "A walker twice the size, that takes two stomps.",
     "<p>The first stomp only squashes it for a moment. Then it goes red with "
     "rage and walks nearly twice as fast.</p>",
     "<p>Stomp it, bounce, and stomp it again before it gets away. Holding "
     "jump as you land sends you high enough to come straight back down on "
     "it.</p>"},
    {"red-walker", "Red walker", 'R', ENT_RED_WALKER, THEME_CASTLE,
     "           \n"
     "           \n"
     "P   R      \n"
     "###########\n",
     NULL, 60, STOMP_YES, EMOTE_ANGER, "while it charges",
     "A walker that charges when it sees you.",
     "<p>It walks like a walker until you stand on its row within seven tiles "
     "with nothing in the way. Then it charges at you at well over twice the "
     "speed. At the edge of a ledge it stops and glares rather than running "
     "off.</p>",
     "<p>Jump over the charge and stomp it as it passes, or lure it to a "
     "ledge where it has to stop.</p>"},
    {"hopper", "Hopper", 'h', ENT_HOPPER, THEME_GRASS,
     "         \n"
     "         \n"
     "    h    \n"
     "#########\n",
     NULL, 110, STOMP_YES, EMOTE_NONE, NULL,
     "Hops along a tile and a half at a time.",
     "<p>A hopper rests for a moment, crouches, and hops about a tile and a "
     "half. It turns before a hop would land it off a ledge or into a "
     "wall.</p>",
     "<p>Stomp it while it rests on the ground, or jump over it in the middle "
     "of a hop.</p>"},
    {"bat", "Bat", 'b', ENT_BAT, THEME_CASTLE,
     "         \n"
     "    b    \n"
     "         \n"
     "         \n"
     "#########\n",
     NULL, 60, STOMP_YES, EMOTE_NONE, NULL,
     "Flutters back and forth in the air.",
     "<p>A bat flies to and fro up to three tiles from where it starts, "
     "bobbing up and down as it goes, and turns at walls.</p>",
     "<p>Time your jump to land on it as it bobs down, or run under it as it "
     "bobs up.</p>"},
    {"spike-ball", "Spike ball", 'g', ENT_SAW, THEME_FACTORY,
     "       \n"
     "       \n"
     "   g   \n"
     "       \n"
     "       \n"
     "       \n"
     "#######\n",
     NULL, 60, STOMP_NO, EMOTE_NONE, NULL,
     "A spinning ball of spikes on a track.",
     "<p>It travels up and down along its track, up to five tiles from where "
     "it starts, and turns back at walls and at platform stops.</p>",
     "<p>It cannot be stomped. Watch its rhythm and slip past when it is at "
     "the far end of its track.</p>"},
    {"crusher", "Crusher", 'C', ENT_CRUSHER, THEME_CASTLE,
     "########\n"
     "   C    \n"
     "        \n"
     "        \n"
     "   P    \n"
     "########\n",
     NULL, 200, STOMP_NO, EMOTE_NONE, NULL,
     "An angry block that drops on whoever passes under it.",
     "<p>A crusher hangs from the ceiling. When you pass below it, it slams "
     "down, waits a moment and slowly rises back. It shakes and scowls when "
     "you come near, as a warning.</p>",
     "<p>Bait it down, then run under it while it waits or climbs back up. "
     "You can stand on top of it and ride it up, but it cannot be "
     "stomped.</p>"},
    {"turret", "Turret", 'T', ENT_TURRET, THEME_FACTORY,
     "           \n"
     "           \n"
     "P     T    \n"
     "###########\n",
     NULL, 70, STOMP_YES, EMOTE_NONE, NULL,
     "Turns to face you and fires slow shots along its row.",
     "<p>A turret sits still and turns to face you. When you are on its row "
     "within ten tiles, with nothing in the way, its eye glows for half a "
     "second and it fires a slow shot, then reloads for two seconds.</p>",
     "<p>Jump the shot, or land on it for a bounce and points. The turret "
     "itself can be stomped too.</p>"},
    {"ghost", "Ghost", 'G', ENT_GHOST, THEME_CASTLE,
     "          \n"
     "          \n"
     "      G   \n"
     "P         \n"
     "##########\n",
     NULL, 60, STOMP_YES, EMOTE_DOTS, "while you look at it",
     "Drifts after you through walls, but only while you look away.",
     "<p>A ghost floats after you through walls and floors once you are "
     "within nine tiles. It is shy: while you face it, it stops and hides its "
     "face behind its hands.</p>",
     "<p>Keep facing it while you back away, or turn round and stomp it from "
     "above.</p>"},
    {"pumpkin", "Pumpkin", 'J', ENT_PUMPKIN, THEME_FARM,
     "            \n"
     "            \n"
     "        J   \n"
     "############\n",
     NULL, 100, STOMP_YES, EMOTE_SLEEP, "while it sleeps",
     "Sleeps until you come near, then rolls at you.",
     "<p>A pumpkin sits still, asleep, until you come within six tiles at "
     "about its height. Then it lights up, cackles, and rolls at you. It "
     "rolls off ledges too, and turns only at walls.</p>",
     "<p>Wake it from a safe spot, then jump it as it rolls past, or stomp "
     "it.</p>"},
    {"flame-jet", "Flame jet", 'F', ENT_FLAME, THEME_FACTORY,
     "         \n"
     "         \n"
     "         \n"
     "   F F   \n"
     "#########\n",
     NULL, 200, STOMP_NO, EMOTE_NONE, NULL,
     "A floor vent that bursts into flame.",
     "<p>A flame jet is off for a second and a half, sputters for half a "
     "second as a warning, then shoots a flame two tiles high for about a "
     "second. Jets side by side take turns.</p>",
     "<p>Wait for the flame to die, and cross while it is off. The sputter "
     "tells you when to stop.</p>"},
    {"icicle", "Icicle", 'v', ENT_ICICLE, THEME_SNOW,
     "#######\n"
     "   v   \n"
     "       \n"
     "       \n"
     "       \n"
     "#######\n",
     NULL, 60, STOMP_NO, EMOTE_NONE, NULL,
     "Falls from the ceiling when you pass below.",
     "<p>An icicle hangs from the ceiling. When you pass under it, it shakes "
     "for a moment, falls and shatters, then grows back a few seconds "
     "later.</p>",
     "<p>Keep moving. It falls where you were, not where you are going.</p>"},
    {"stone-king", "The Stone King", 'K', ENT_BOSS, THEME_CASTLE,
     "             \n"
     "             \n"
     "             \n"
     "             \n"
     "      K      \n"
     "#############\n",
     roar, 380, STOMP_DAZED, EMOTE_SWIRL, "while it is dazed",
     "The boss who guards King's Hall.",
     "<p>The Stone King wakes when you come near, roars, and leaps at you. "
     "Every landing sends a shockwave along the floor both ways. After its "
     "last leap it is dazed for a moment.</p>"
     "<p>It takes three stomps, and after each one it leaps more often and "
     "its shockwaves run faster. Beaten, it drops the key to the way on. If "
     "you die, the fight starts over.</p>",
     "<p>Jump the shockwaves, run under its leaps, and stomp it only while it "
     "is dazed. Landing on it at any other time just bounces you off.</p>"},
    {"diver-bird", "Diver bird", 'd', ENT_DIVER, THEME_GRASS,
     "          \n"
     "    d     \n"
     "          \n"
     "          \n"
     "          \n"
     "  P       \n"
     "##########\n",
     NULL, 40, STOMP_YES, EMOTE_EXCLAIM, "just before it swoops",
     "Hovers high up, then swoops at you.",
     "<p>A diver bird hovers in place. When you are below it, within five "
     "tiles to either side and in its sight, it cries out for half a second, "
     "then swoops in a straight line at where you stood. It flies back home "
     "and rests a moment before it can swoop again.</p>",
     "<p>Its cry is your cue: step aside and let it miss, then stomp it as it "
     "flies home.</p>"},
    {"fish", "Fish", 'p', ENT_FISH, THEME_GRASS,
     "         \n"
     "         \n"
     "         \n"
     "         \n"
     "###   ###\n"
     "###~p~###\n"
     "#########\n",
     NULL, 160, STOMP_YES, EMOTE_NONE, NULL,
     "Leaps out of the water now and then.",
     "<p>A fish waits under the water and every couple of seconds leaps about "
     "four tiles straight up, then splashes back down. Fish side by side take "
     "turns.</p>",
     "<p>Cross the water just after it has gone back under, or land on it as "
     "it falls.</p>"},
    {"wall-crawler", "Wall crawler", 'a', ENT_CRAWLER, THEME_FACTORY,
     "         \n"
     "    a    \n"
     "   ###   \n"
     "   ###   \n"
     "         \n"
     "#########\n",
     NULL, 200, STOMP_NO, EMOTE_NONE, NULL,
     "Creeps around floors, walls and ceilings alike.",
     "<p>A wall crawler clings to whatever it touches and creeps along it, "
     "round every corner: over a floor, down a wall, along a ceiling. If its "
     "surface goes away, it falls until it lands on another. A switch block "
     "closing on it crushes it.</p>",
     "<p>Its spines mean it cannot be stomped. Watch which way it goes round "
     "a block and slip by on the other side.</p>"},
    {"snowball", "Snowball", 's', ENT_SNOWBALL, THEME_SNOW,
     "           \n"
     "           \n"
     "     s     \n"
     "###########\n",
     NULL, 420, STOMP_TWICE, EMOTE_NONE, NULL,
     "Rolls along, growing bigger and faster.",
     "<p>A snowball rolls along the ground, growing as it goes and rolling "
     "faster the bigger it gets. It turns at walls, but rolls straight off "
     "ledges.</p>",
     "<p>Stomp it while it is small and it is gone. A big one only shrinks "
     "back to small when stomped, so bounce and stomp it again.</p>"},
    {"mimic", "Mimic", 'Q', ENT_MIMIC, THEME_CANDY,
     "           \n"
     "           \n"
     "           \n"
     "     Q     \n"
     "P          \n"
     "###########\n",
     wake_mimic, 300, STOMP_YES, EMOTE_LAUGH, "once it is awake",
     "Looks just like a coin box, until it bites.",
     "<p>A mimic hangs in the air like a coin box, but now and then it "
     "twitches and shows a glimpse of teeth. Bump it from below or the side "
     "and it bites, then drops to the ground and hops after you, waiting at "
     "ledges rather than jumping off.</p>",
     "<p>Stomp it, awake or hiding, for points and the coin it was keeping. "
     "If a coin box twitches, land on it before you hit it from "
     "below.</p>"},
};

enum { ENEMY_COUNT = (int)(sizeof(ENEMIES) / sizeof(ENEMIES[0])) };

/* ---- Clips ---- */

static Level level;
static Game game;

static Entity *find_enemy(EntityType type) {
  for (int i = 0; i < game.entity_count; i++) {
    if (game.entities[i].type == type) {
      return &game.entities[i];
    }
  }
  return NULL;
}

/* The player stands still at home_x and plays by the game's rules: a hit
   knocks them back and they flash, as in play. Once the knockback is over
   and the enemy has moved off, they walk back to where they stood. They
   never run out of hearts. */
static GameInput stand_in(float home_x) {
  Player *p = &game.player;
  p->hp = GAME_MAX_HP;
  GameInput input = {0};
  float pc = p->x + PLAYER_WIDTH / 2.0f;
  float near = 1e9f;
  float near_x = 0;
  for (int i = 0; i < game.entity_count; i++) {
    const Entity *e = &game.entities[i];
    if (!e->alive || e->dying || e->type < ENT_WALKER) {
      continue;
    }
    float d = fabsf(e->x + e->w / 2 - pc);
    if (d < near) {
      near = d;
      near_x = e->x + e->w / 2;
    }
  }
  float t = (float)TILE_SIZE;
  if (!p->on_ground) {
    /* Knocked into the air: drift away from the enemy. */
    if (near < 2 * t && p->vy > 0) {
      input.left = near_x > pc;
      input.right = !input.left;
    }
    return input;
  }
  float off = p->x - home_x;
  if (fabsf(off) > 2.0f && (near > 3 * t || p->invulnerable <= 0)) {
    input.left = off > 0;
    input.right = off < 0;
  }
  return input;
}

/* Whether pressing input for a moment would bring the player down on an
   enemy: the stand-in must not stomp the enemy the clip is about. */
static bool stomps_with(GameInput input) {
  static Game probe;
  probe = game;
  GameInput none = {0};
  for (int i = 0; i < 60; i++) {
    game_step(&probe, i < 12 ? &input : &none);
    probe.player.hp = GAME_MAX_HP;
    for (int e = 0; e < probe.event_count; e++) {
      if (probe.events[e].type == EVENT_STOMP) {
        return true;
      }
    }
  }
  return false;
}

/* The stand-in's input, changed to one that stomps nothing if need be. */
static GameInput safe_input(float home_x) {
  GameInput want = stand_in(home_x);
  if (!stomps_with(want)) {
    return want;
  }
  static const GameInput TRIES[] = {
      {0},
      {.left = true},
      {.right = true},
      {.left = true, .jump = true},
      {.right = true, .jump = true},
      {.jump = true},
  };
  for (size_t i = 0; i < sizeof(TRIES) / sizeof(TRIES[0]); i++) {
    if (!stomps_with(TRIES[i])) {
      return TRIES[i];
    }
  }
  return want;
}

/* Undoes a death, which the stand-in should not have: back home, alive. */
static void revive(float x, float y) {
  Player *p = &game.player;
  if (game.status == GAME_PLAYING) {
    return;
  }
  p->x = x;
  p->y = y;
  p->vx = 0;
  p->vy = 0;
  p->hp = GAME_MAX_HP;
  game.status = GAME_PLAYING;
}

static bool write_file(const char *path, const void *data, size_t size) {
  FILE *f = fopen(path, "wb");
  bool ok = f && fwrite(data, size, 1, f) == 1;
  if (f) {
    ok = fclose(f) == 0 && ok;
  }
  if (!ok) {
    fprintf(stderr, "enemy_pages: cannot write %s\n", path);
  }
  return ok;
}

/* Records the enemy's clip as <slug>.gif and its still as <slug>.png. */
static bool record(const Assets *assets, const Enemy *enemy, const char *dir) {
  char text[2048];
  snprintf(text, sizeof text, "theme: %s\n---\n%s", theme_name(enemy->theme),
           enemy->map);
  const char *err = "";
  if (!level_parse_draft(&level, text, &err)) {
    fprintf(stderr, "enemy_pages: %s: %s\n", enemy->slug, err);
    return false;
  }
  game_init(&game, &level);
  Entity *e = find_enemy(enemy->type);
  if (e == NULL) {
    fprintf(stderr, "enemy_pages: %s: no such enemy in its scene\n",
            enemy->slug);
    return false;
  }
  bool has_player = level.start_x >= 0;
  float px = game.player.x;
  float py = game.player.y;

  int vw = level.width * TILE_SIZE;
  int vh = level.height * TILE_SIZE;
  int ow = vw * SCALE;
  int oh = vh * SCALE;
  RenderTexture2D world = LoadRenderTexture(vw, vh);
  RenderTexture2D out = LoadRenderTexture(ow, oh);
  MsfGifState gif = {0};
  msf_gif_begin(&gif, ow, oh);
  GameInput none = {0};
  bool ok = true;

  for (int step = 0; step < CLIP_STEPS; step++) {
    if (enemy->script != NULL) {
      enemy->script(&game, e, step);
    }
    GameInput input = has_player ? safe_input(px) : none;
    game_step(&game, &input);
    if (has_player) {
      revive(px, py);
    }
    bool poster = step == enemy->poster;
    if (step % STEPS_PER_FRAME != 0 && !poster) {
      continue;
    }

    View view = {0, 0, (float)vw, (float)vh};
    BeginTextureMode(world);
    ClearBackground(BLACK);
    render_background(assets, level.theme, view, (float)vh);
    Camera2D camera = {.zoom = 1.0f};
    BeginMode2D(camera);
    render_world(assets, &game, view, 0, game.time);
    EndMode2D();
    EndTextureMode();

    BeginTextureMode(out);
    DrawTexturePro(world.texture, (Rectangle){0, 0, (float)vw, (float)-vh},
                   (Rectangle){0, 0, (float)ow, (float)oh}, (Vector2){0, 0}, 0,
                   WHITE);
    EndTextureMode();
    Image image = LoadImageFromTexture(out.texture);
    ImageFlipVertical(&image);
    ImageFormat(&image, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    if (poster) {
      char path[512];
      snprintf(path, sizeof path, "%s/%s.png", dir, enemy->slug);
      ok = ExportImage(image, path) && ok;
    }
    if (step % STEPS_PER_FRAME == 0) {
      msf_gif_frame(&gif, image.data, 100 / (120 / STEPS_PER_FRAME), 12,
                    ow * 4);
    }
    UnloadImage(image);
  }

  MsfGifResult result = msf_gif_end(&gif);
  char path[512];
  snprintf(path, sizeof path, "%s/%s.gif", dir, enemy->slug);
  ok = write_file(path, result.data, result.dataSize) && ok;
  msf_gif_free(result);
  UnloadRenderTexture(out);
  UnloadRenderTexture(world);
  return ok;
}

/* ---- Pages ---- */

static void put_escaped(FILE *f, const char *s) {
  for (; *s != '\0'; s++) {
    switch (*s) {
    case '&':
      fputs("&amp;", f);
      break;
    case '<':
      fputs("&lt;", f);
      break;
    case '>':
      fputs("&gt;", f);
      break;
    case '"':
      fputs("&quot;", f);
      break;
    default:
      fputc(*s, f);
    }
  }
}

static void page_head(FILE *f, const char *title, const char *description) {
  fputs("<!doctype html>\n<html lang=\"en\">\n  <head>\n"
        "    <meta charset=\"utf-8\" />\n"
        "    <meta name=\"viewport\" content=\"width=device-width, "
        "initial-scale=1\" />\n    <title>",
        f);
  put_escaped(f, title);
  fputs("</title>\n    <meta name=\"description\" content=\"", f);
  put_escaped(f, description);
  fputs("\" />\n"
        "    <meta name=\"theme-color\" content=\"#b3c5c9\" />\n"
        "    <link rel=\"icon\" type=\"image/png\" sizes=\"32x32\" "
        "href=\"../favicon-32.png\" />\n"
        "    <link rel=\"preconnect\" href=\"https://fonts.googleapis.com\" "
        "/>\n"
        "    <link rel=\"preconnect\" href=\"https://fonts.gstatic.com\" "
        "crossorigin />\n"
        "    <link href=\"https://fonts.googleapis.com/css2?family=Silkscreen"
        "&amp;display=swap\" rel=\"stylesheet\" />\n"
        "    <link rel=\"stylesheet\" href=\"enemies.css\" />\n"
        "  </head>\n  <body>\n",
        f);
}

static void page_foot(FILE *f) {
  fputs("    <footer class=\"wrap\">\n"
        "      Sprites and emotes from\n"
        "      <a href=\"https://kenney.nl/assets/pixel-platformer\">Kenney's "
        "Pixel Platformer</a>\n"
        "      and <a href=\"https://kenney.nl/assets/emotes-pack\">Emotes "
        "Pack</a> (CC0).\n"
        "      This page was written by <code>make enemy-pages</code>.\n"
        "    </footer>\n  </body>\n</html>\n",
        f);
}

/* An emote from the sheet, as a sprite the stylesheet scales up. */
static void put_emote(FILE *f, Emote emote, const char *label) {
  fprintf(f,
          "<span class=\"emote\" role=\"img\" aria-label=\"%s\" "
          "style=\"--x: %d; --y: %d\"></span>",
          label, (int)emote % 10, (int)emote / 10);
}

static const char *stomp_text(Stomp stomp) {
  switch (stomp) {
  case STOMP_YES:
    return "Yes";
  case STOMP_TWICE:
    return "Yes, twice when it is big";
  case STOMP_DAZED:
    return "Only while it is dazed";
  default:
    return "No";
  }
}

/* The built-in levels an enemy is in, as a list. */
static void put_levels(FILE *f, char c) {
  static Level built_in;
  int found = 0;
  for (int i = 0; i < levels_count(); i++) {
    if (!level_parse(&built_in, levels_get(i), NULL)) {
      continue;
    }
    bool here = false;
    for (int y = 0; y < built_in.height && !here; y++) {
      for (int x = 0; x < built_in.width && !here; x++) {
        here = level_cell_char(&built_in, x, y) == c;
      }
    }
    if (here) {
      fputs(found == 0 ? "" : ", ", f);
      put_escaped(f, built_in.title);
      found++;
    }
  }
  if (found == 0) {
    fputs("None yet: place it in a level of your own.", f);
  }
}

static bool write_enemy_page(const char *dir, int i) {
  const Enemy *e = &ENEMIES[i];
  char path[512];
  snprintf(path, sizeof path, "%s/%s.html", dir, e->slug);
  FILE *f = fopen(path, "w");
  if (f == NULL) {
    fprintf(stderr, "enemy_pages: cannot write %s\n", path);
    return false;
  }
  char title[128];
  snprintf(title, sizeof title, "%s: Platformer enemies", e->name);
  page_head(f, title, e->summary);

  fputs("    <nav class=\"wrap crumbs\"><a href=\"../\">PLATFORMER</a> / "
        "<a href=\"./\">ENEMIES</a></nav>\n"
        "    <main class=\"wrap\">\n      <h1>",
        f);
  put_escaped(f, e->name);
  fputs("</h1>\n      <p class=\"summary\">", f);
  put_escaped(f, e->summary);
  fputs("</p>\n      <div class=\"enemy\">\n        <div class=\"panel clip\">"
        "\n          <img class=\"pixel\" src=\"",
        f);
  fprintf(f, "%s.gif\" alt=\"", e->slug);
  put_escaped(f, e->name);
  fputs(" in action.\" />\n        </div>\n        <dl class=\"panel facts\">\n"
        "          <dt>Map character</dt><dd><code>",
        f);
  put_escaped(f, (char[]){e->c, '\0'});
  fputs("</code></dd>\n          <dt>Can you stomp it?</dt><dd>", f);
  put_emote(f, e->stomp == STOMP_NO ? EMOTE_CROSS : EMOTE_CIRCLE,
            e->stomp == STOMP_NO ? "no" : "yes");
  fprintf(f, " %s</dd>\n", stomp_text(e->stomp));
  if (e->emote != EMOTE_NONE) {
    fputs("          <dt>Look out for</dt><dd>", f);
    put_emote(f, e->emote, "its emote");
    fprintf(f, " %s</dd>\n", e->emote_when);
  }
  fputs("          <dt>Found in</dt><dd>", f);
  put_levels(f, e->c);
  fputs("</dd>\n        </dl>\n      </div>\n"
        "      <section class=\"panel text\">\n        <h2>WHAT IT DOES</h2>\n"
        "        ",
        f);
  fputs(e->about, f);
  fputs("\n        <h2>HOW TO BEAT IT</h2>\n        ", f);
  fputs(e->beat, f);
  fputs("\n      </section>\n      <nav class=\"pager\">\n", f);
  const Enemy *prev = &ENEMIES[(i + ENEMY_COUNT - 1) % ENEMY_COUNT];
  const Enemy *next = &ENEMIES[(i + 1) % ENEMY_COUNT];
  fprintf(f, "        <a class=\"btn dark\" href=\"%s.html\">&larr; ",
          prev->slug);
  put_escaped(f, prev->name);
  fprintf(f, "</a>\n        <a class=\"btn dark\" href=\"%s.html\">",
          next->slug);
  put_escaped(f, next->name);
  fputs(" &rarr;</a>\n      </nav>\n    </main>\n", f);
  page_foot(f);
  return fclose(f) == 0;
}

static bool write_index(const char *dir) {
  char path[512];
  snprintf(path, sizeof path, "%s/index.html", dir);
  FILE *f = fopen(path, "w");
  if (f == NULL) {
    fprintf(stderr, "enemy_pages: cannot write %s\n", path);
    return false;
  }
  page_head(f, "Enemies: Platformer",
            "Every enemy in Platformer: what it does and how to beat it.");
  fprintf(f,
          "    <nav class=\"wrap crumbs\"><a href=\"../\">PLATFORMER</a></nav>"
          "\n    <main class=\"wrap\">\n      <h1>ENEMIES</h1>\n"
          "      <p class=\"summary\">%d enemies stand between you and the "
          "door. Pick one to see it in action and learn how to beat it.</p>\n"
          "      <ul class=\"grid\">\n",
          ENEMY_COUNT);
  for (int i = 0; i < ENEMY_COUNT; i++) {
    const Enemy *e = &ENEMIES[i];
    fprintf(f,
            "        <li>\n          <a class=\"card\" href=\"%s.html\">\n"
            "            <img class=\"pixel\" src=\"%s.png\" alt=\"\" "
            "loading=\"lazy\" />\n            <span class=\"name\">",
            e->slug, e->slug);
    put_escaped(f, e->name);
    fputs("</span>\n            <span class=\"blurb\">", f);
    put_escaped(f, e->summary);
    fputs("</span>\n          </a>\n        </li>\n", f);
  }
  fputs("      </ul>\n    </main>\n", f);
  page_foot(f);
  return fclose(f) == 0;
}

int main(int argc, char **argv) {
  if (argc != 2) {
    fprintf(stderr, "usage: enemy_pages OUTDIR\n");
    return 1;
  }
  SetTraceLogLevel(LOG_WARNING);
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  InitWindow(320, 240, "enemy pages");
  static Assets assets;
  assets_load(&assets);

  bool ok = write_index(argv[1]);
  for (int i = 0; i < ENEMY_COUNT; i++) {
    bool done =
        record(&assets, &ENEMIES[i], argv[1]) && write_enemy_page(argv[1], i);
    if (done) {
      printf("%s/%s.html\n", argv[1], ENEMIES[i].slug);
    }
    ok = done && ok;
  }

  assets_unload(&assets);
  CloseWindow();
  return ok ? 0 : 1;
}
