#include "play.h"

#include "editor_screen.h"
#include "ghost.h"
#include "input.h"
#include "levels.h"
#include "progress.h"
#include "render.h"
#include "ui.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static const float BANNER_TIME = 3.0f;
static const float COMPLETE_DELAY = 0.9f;
static const float GAME_OVER_DELAY = 0.4f;
/* At most this many simulation steps per frame, so a stall does not make
   the game run ahead in a burst. */
static const int MAX_STEPS = 12;
/* Seconds between footstep sounds while walking. */
static const float STEP_INTERVAL = 0.27f;

static float view_width(const App *app) {
  return (float)app->view_width;
}

static float level_width(const App *app) {
  return (float)(app->game.level.width * TILE_SIZE);
}

static float level_height(const App *app) {
  return (float)(app->game.level.height * TILE_SIZE);
}

static float random_float(float min, float max) {
  return min + (max - min) * (float)GetRandomValue(0, 10000) / 10000.0f;
}

/* ---- Particles and popups ---- */

static void spawn_particles(PlayState *ps, float x, float y, int count,
                            Color color, float speed, float lift,
                            float gravity) {
  for (int i = 0; i < count && ps->particle_count < PARTICLES_MAX; i++) {
    float angle = random_float(0, 2 * PI);
    float v = random_float(speed * 0.3f, speed);
    float life = random_float(0.3f, 0.7f);
    ps->particles[ps->particle_count++] = (Particle){
        .pos = {x, y},
        .vel = {cosf(angle) * v, sinf(angle) * v - lift},
        .life = life,
        .max_life = life,
        .size = random_float(1, 3),
        .gravity = gravity,
        .color = color,
    };
  }
}

static Popup *new_popup(PlayState *ps, float x, float y, float duration) {
  for (int i = 0; i < POPUPS_MAX; i++) {
    if (!ps->popups[i].active) {
      ps->popups[i] = (Popup){
          .active = true,
          .pos = {x, y},
          .duration = duration,
          .sprite = -1,
      };
      return &ps->popups[i];
    }
  }
  return NULL;
}

static void popup_text(PlayState *ps, float x, float y, const char *text) {
  Popup *p = new_popup(ps, x, y, 0.8f);
  if (p != NULL) {
    snprintf(p->text, sizeof(p->text), "%s", text);
  }
}

static void popup_sprite(PlayState *ps, float x, float y, Sheet sheet,
                         int sprite) {
  Popup *p = new_popup(ps, x, y, 0.5f);
  if (p != NULL) {
    p->sheet = sheet;
    p->sprite = sprite;
  }
}

static void update_effects(PlayState *ps, float dt) {
  int kept = 0;
  for (int i = 0; i < ps->particle_count; i++) {
    Particle *p = &ps->particles[i];
    p->life -= dt;
    if (p->life <= 0) {
      continue;
    }
    p->vel.y += p->gravity * dt;
    p->pos.x += p->vel.x * dt;
    p->pos.y += p->vel.y * dt;
    ps->particles[kept++] = *p;
  }
  ps->particle_count = kept;

  for (int i = 0; i < POPUPS_MAX; i++) {
    Popup *p = &ps->popups[i];
    if (p->active) {
      p->t += dt;
      p->active = p->t < p->duration;
    }
  }
}

static void draw_effects(const App *app) {
  const PlayState *ps = &app->play;

  for (int i = 0; i < ps->particle_count; i++) {
    const Particle *p = &ps->particles[i];
    Color c = p->color;
    c.a = (unsigned char)(255.0f * fminf(1.0f, p->life / p->max_life * 2.0f));
    float s = ceilf(p->size);
    DrawRectangle((int)p->pos.x, (int)p->pos.y, (int)s, (int)s, c);
  }

  for (int i = 0; i < POPUPS_MAX; i++) {
    const Popup *p = &ps->popups[i];
    if (!p->active) {
      continue;
    }

    float k = p->t / p->duration;
    unsigned char alpha = (unsigned char)(255.0f * fminf(1.0f, 2.0f - 2 * k));
    if (p->sprite >= 0) {
      float rise = sinf(k * PI) * 18.0f;
      assets_draw(&app->assets, p->sheet, p->sprite, p->pos.x - 9,
                  p->pos.y - 18 - rise, false, (Color){255, 255, 255, alpha});
    } else {
      Color c = p->text[0] == '+' ? UI_ACCENT : UI_TEXT;
      c.a = alpha;
      ui_text_centered(p->text, p->pos.x, p->pos.y - 12 - k * 14, 10, c);
    }
  }
}

/* ---- Events from the simulation ---- */

static void shake(App *app, float amount) {
  if (app->settings.screen_shake && amount > app->play.shake) {
    app->play.shake = amount;
  }
}

/* Holds the game still for seconds, as a hit lands. Not in capture builds,
   whose scripts press keys on given frames and must stay in step with the
   game. */
static void freeze(App *app, float seconds) {
#ifndef PLATFORMER_CAPTURE
  app->play.freeze = fmaxf(app->play.freeze, seconds);
#else
  (void)app;
  (void)seconds;
#endif
}

/* Counts down the player's emote, and has them grow bored and then doze
   off when left standing still. */
static void update_player_emote(App *app, float dt) {
  PlayState *ps = &app->play;
  const Player *p = &app->game.player;
  ps->emote_age += dt;
  bool still = app->game.status == GAME_PLAYING && p->on_ground &&
               fabsf(p->vx) < 1 && !p->climbing;
  ps->idle = still ? ps->idle + dt : 0;
  if (ps->emote != EMOTE_NONE && ps->emote_age >= ps->emote_life) {
    ps->emote = EMOTE_NONE;
  }
  if (ps->emote == EMOTE_NONE || ps->emote == EMOTE_DOTS ||
      ps->emote == EMOTE_SLEEPS) {
    Emote bored = ps->idle > 10  ? EMOTE_SLEEPS
                  : ps->idle > 5 ? EMOTE_DOTS
                                 : EMOTE_NONE;
    if (bored != (Emote)ps->emote) {
      ps->emote = (int)bored;
      ps->emote_age = 0;
      ps->emote_life = 1e9f;
    }
  }
  if (app->game.status == GAME_DEAD) {
    ps->emote = EMOTE_NONE;
  }
}

/* Shows emote over the player for life seconds, in place of any other. */
static void player_emote(PlayState *ps, Emote emote, float life) {
  ps->emote = (int)emote;
  ps->emote_age = 0;
  ps->emote_life = life;
}

static void handle_event(App *app, const GameEvent *e) {
  PlayState *ps = &app->play;
  const Assets *a = &app->assets;
  char text[16];

  switch (e->type) {
  case EVENT_JUMP:
    assets_play(a, SFX_JUMP);
    spawn_particles(ps, e->x, e->y, 4, (Color){240, 240, 240, 255}, 30, 10, 0);
    break;
  case EVENT_LAND:
    assets_play(a, SFX_LAND);
    spawn_particles(ps, e->x, e->y, 6, (Color){230, 225, 220, 255}, 40, 10, 40);
    break;
  case EVENT_COIN:
    assets_play(a, SFX_COIN);
    spawn_particles(ps, e->x, e->y, 6, (Color){255, 220, 90, 255}, 50, 0, 0);
    break;
  case EVENT_GEM:
    player_emote(ps, EMOTE_STAR, 1.2f);
    assets_play(a, SFX_GEM);
    spawn_particles(ps, e->x, e->y, 16, (Color){120, 210, 255, 255}, 80, 0, 0);
    snprintf(text, sizeof(text), "+%d", SCORE_GEM);
    popup_text(ps, e->x, e->y, text);
    break;
  case EVENT_HEART:
    player_emote(ps, EMOTE_HEART, 1.0f);
    assets_play(a, SFX_HEART);
    spawn_particles(ps, e->x, e->y, 10, (Color){255, 110, 120, 255}, 60, 0, 0);
    break;
  case EVENT_KEY:
    player_emote(ps, EMOTE_IDEA, 1.2f);
    assets_play(a, SFX_KEY);
    spawn_particles(ps, e->x, e->y, 10, (Color){255, 220, 90, 255}, 60, 0, 0);
    popup_text(ps, e->x, e->y, "Key!");
    break;
  case EVENT_FOOD:
    assets_play(a, SFX_COIN);
    spawn_particles(ps, e->x, e->y, 8, (Color){255, 170, 200, 255}, 60, 0, 0);
    snprintf(text, sizeof(text), "+%d", SCORE_FOOD);
    popup_text(ps, e->x, e->y, text);
    break;
  case EVENT_UNLOCK:
    assets_play(a, SFX_UNLOCK);
    spawn_particles(ps, e->x, e->y, 14, (Color){230, 180, 60, 255}, 90, 40,
                    300);
    shake(app, 2);
    break;
  case EVENT_BOX:
    assets_play(a, SFX_BOX);
    popup_sprite(ps, e->x, e->y, SHEET_TILES, SPRITE_COIN);
    break;
  case EVENT_STOMP:
    if (e->combo >= 3) {
      player_emote(ps, EMOTE_STARS, 1.0f);
    }
    /* Each stomp in a row sounds a step higher. */
    assets_play_pitched(
        a, SFX_STOMP, 1.0f + 0.12f * (float)(e->combo > 1 ? e->combo - 1 : 0));
    spawn_particles(ps, e->x, e->y, 10 + 4 * e->combo,
                    (Color){240, 240, 240, 255}, 60, 20, 100);
    if (e->combo > 1) {
      spawn_particles(ps, e->x, e->y, 4 * e->combo, (Color){255, 214, 92, 255},
                      90, 30, 100);
      snprintf(text, sizeof(text), "+%d x%d", e->value, e->combo);
    } else {
      snprintf(text, sizeof(text), "+%d", e->value);
    }
    popup_text(ps, e->x, e->y, text);
    shake(app, e->combo > 1 ? 3 : 2);
    /* Longer for each stomp in a row. */
    freeze(app, fminf(0.04f + 0.015f * (float)e->combo, 0.1f));
    break;
  case EVENT_TURRET_WARN:
    assets_play(a, SFX_TURRET_WARN);
    break;
  case EVENT_SHOOT:
    assets_play(a, SFX_SHOOT);
    spawn_particles(ps, e->x, e->y, 6, (Color){255, 230, 170, 255}, 50, 0, 0);
    shake(app, 1);
    break;
  case EVENT_SHOT_BREAK:
    assets_play(a, SFX_BOX);
    spawn_particles(ps, e->x, e->y, 8, (Color){149, 154, 177, 255}, 60, 10,
                    200);
    break;
  case EVENT_PUMPKIN_WAKE:
    assets_play(a, SFX_CACKLE);
    spawn_particles(ps, e->x, e->y, 6, (Color){255, 170, 60, 255}, 40, 20, 0);
    break;
  case EVENT_DIVE:
    assets_play_pitched(a, SFX_CACKLE, 1.5f);
    spawn_particles(ps, e->x, e->y, 4, (Color){150, 186, 236, 255}, 30, 0, 60);
    break;
  case EVENT_BITE:
    assets_play_pitched(a, SFX_CACKLE, 0.7f);
    player_emote(ps, EMOTE_QUESTION, 1.0f);
    spawn_particles(ps, e->x, e->y, 8, (Color){230, 80, 110, 255}, 50, 0, 0);
    popup_text(ps, e->x, e->y - 6, "Chomp!");
    break;
  case EVENT_FLAME:
    assets_play(a, SFX_FLAME);
    spawn_particles(ps, e->x, e->y - 20, 8, (Color){255, 170, 60, 255}, 50, 60,
                    -40);
    break;
  case EVENT_ICICLE_SHAKE:
    assets_play(a, SFX_CRACK);
    spawn_particles(ps, e->x, e->y, 3, (Color){220, 240, 255, 255}, 20, 0, 200);
    break;
  case EVENT_ICICLE_BREAK:
    assets_play(a, SFX_KEY);
    spawn_particles(ps, e->x, e->y, 14, (Color){200, 235, 255, 255}, 80, 60,
                    400);
    shake(app, 1);
    break;
  case EVENT_WALL_JUMP:
    assets_play(a, SFX_JUMP);
    spawn_particles(ps, e->x, e->y, 6, (Color){235, 230, 225, 255}, 40, 10, 40);
    break;
  case EVENT_HURT:
    player_emote(ps, EMOTE_SWIRL, 1.0f);
    assets_play(a, SFX_HURT);
    spawn_particles(ps, e->x, e->y, 12, (Color){255, 90, 90, 255}, 80, 0, 0);
    shake(app, 4);
    freeze(app, 0.1f);
    break;
  case EVENT_DIE:
    assets_play(a, SFX_DIE);
    spawn_particles(ps, e->x, e->y, 24, (Color){255, 90, 90, 255}, 110, 0, 0);
    shake(app, 6);
    break;
  case EVENT_RESPAWN:
    spawn_particles(ps, e->x, e->y, 16, (Color){255, 255, 255, 255}, 70, 0, 0);
    break;
  case EVENT_SPRING:
    assets_play(a, SFX_SPRING);
    spawn_particles(ps, e->x, e->y, 6, (Color){255, 255, 255, 255}, 40, 0, 0);
    break;
  case EVENT_CHECKPOINT:
    assets_play(a, SFX_CHECKPOINT);
    spawn_particles(ps, e->x, e->y - 9, 14, (Color){255, 120, 90, 255}, 70, 0,
                    0);
    popup_text(ps, e->x, e->y - 18, "Checkpoint");
    break;
  case EVENT_SPLASH:
    assets_play(a, SFX_SPLASH);
    spawn_particles(ps, e->x, e->y, 14, (Color){150, 210, 255, 255}, 70, 60,
                    400);
    break;
  case EVENT_GAME_OVER:
    assets_play(a, SFX_ERROR);
    break;
  case EVENT_CRUSH:
    assets_play(a, SFX_BOX);
    spawn_particles(ps, e->x - 8, e->y, 6, (Color){210, 200, 190, 255}, 50, 20,
                    60);
    spawn_particles(ps, e->x + 8, e->y, 6, (Color){210, 200, 190, 255}, 50, 20,
                    60);
    shake(app, 3);
    break;
  case EVENT_SWITCH:
    assets_play(a, SFX_TOGGLE);
    spawn_particles(ps, e->x, e->y, 4, (Color){255, 230, 150, 255}, 30, 0, 0);
    break;
  case EVENT_HEART_BOX:
    assets_play(a, SFX_BOX);
    spawn_particles(ps, e->x, e->y, 8, (Color){255, 110, 120, 255}, 50, 0, 0);
    break;
  case EVENT_SWAP:
    assets_play_pitched(a, SFX_UNLOCK, e->value ? 1.15f : 0.9f);
    shake(app, 1);
    break;
  case EVENT_TICK:
    /* Higher, and louder to the ear, as the time runs out. */
    assets_play_pitched(a, SFX_MOVE, e->value <= 2 ? 1.5f : 1.1f);
    break;
  case EVENT_SECRET:
    player_emote(ps, EMOTE_EXCLAIMS, 1.5f);
    assets_play_pitched(a, SFX_GEM, 1.25f);
    spawn_particles(ps, e->x, e->y, 18, (Color){200, 160, 255, 255}, 70, 10, 0);
    popup_text(ps, e->x, e->y - 6, "Secret!");
    break;
  case EVENT_BOSS_WAKE:
    assets_play_pitched(a, SFX_CACKLE, 0.6f);
    spawn_particles(ps, e->x, e->y, 12, (Color){210, 200, 190, 255}, 60, 30,
                    60);
    shake(app, 5);
    break;
  case EVENT_BOSS_SLAM:
    assets_play_pitched(a, SFX_LAND, 0.6f);
    assets_play_pitched(a, SFX_BOX, 0.7f);
    spawn_particles(ps, e->x - 16, e->y, 10, (Color){210, 200, 190, 255}, 70,
                    30, 120);
    spawn_particles(ps, e->x + 16, e->y, 10, (Color){210, 200, 190, 255}, 70,
                    30, 120);
    shake(app, 5);
    break;
  case EVENT_BOSS_HIT:
    assets_play_pitched(a, SFX_STOMP, 0.7f);
    assets_play_pitched(a, SFX_HURT, 0.6f);
    spawn_particles(ps, e->x, e->y, 20, (Color){255, 214, 92, 255}, 100, 30,
                    150);
    snprintf(text, sizeof(text), "+%d", SCORE_BOSS_HIT);
    popup_text(ps, e->x, e->y, text);
    shake(app, 6);
    freeze(app, 0.15f);
    break;
  case EVENT_BOSS_DEFEAT:
    assets_play_pitched(a, SFX_DIE, 0.6f);
    assets_play(a, SFX_WIN);
    for (int i = 0; i < 3; i++) {
      static const Color RUBBLE[] = {
          {150, 154, 170, 255}, {210, 200, 190, 255}, {255, 214, 92, 255}};
      spawn_particles(ps, e->x, e->y, 24, RUBBLE[i], 150, 60, 250);
    }
    snprintf(text, sizeof(text), "+%d", e->value);
    popup_text(ps, e->x, e->y - 20, text);
    shake(app, 8);
    freeze(app, 0.3f);
    break;
  case EVENT_CLANK:
    assets_play_pitched(a, SFX_KEY, 0.55f);
    spawn_particles(ps, e->x, e->y, 6, (Color){255, 255, 255, 255}, 50, 10,
                    100);
    break;
  case EVENT_WIN:
    player_emote(ps, EMOTE_HAPPY, 10.0f);
    assets_play(a, SFX_DOOR);
    assets_play(a, SFX_WIN);
    for (int i = 0; i < 5; i++) {
      static const Color CONFETTI[] = {
          {255, 214, 92, 255},  {120, 210, 255, 255}, {255, 120, 160, 255},
          {120, 230, 140, 255}, {255, 255, 255, 255},
      };
      spawn_particles(ps, e->x, e->y, 10, CONFETTI[i], 140, 60, 200);
    }
    break;
  }
}

/* ---- Camera ---- */

static void camera_target(const App *app, float *x, float *y) {
  const Player *p = &app->game.player;
  float vw = view_width(app);
  float vh = (float)VIEW_HEIGHT;

  *x = p->x + (float)PLAYER_WIDTH / 2.0f + (float)p->facing * 24.0f - vw / 2;
  *y = p->y + (float)PLAYER_HEIGHT / 2.0f - vh * 0.55f;

  float max_x = level_width(app) - vw;
  float max_y = level_height(app) - vh;
  *x = max_x <= 0 ? max_x / 2 : fmaxf(0, fminf(*x, max_x));
  *y = max_y <= 0 ? max_y : fmaxf(0, fminf(*y, max_y));
}

void play_snap_camera(App *app) {
  camera_target(app, &app->play.cam_x, &app->play.cam_y);
}

static void update_camera(App *app, float dt) {
  if (app->game.status == GAME_DEAD) {
    return;
  }

  float tx;
  float ty;
  camera_target(app, &tx, &ty);
  app->play.cam_x += (tx - app->play.cam_x) * (1.0f - expf(-dt * 7.0f));
  app->play.cam_y += (ty - app->play.cam_y) * (1.0f - expf(-dt * 5.0f));
}

/* ---- Starting, menus and the main update ---- */

bool play_start(App *app, int index) {
  app->level_index = index;
  const char *text = app_level_text(app);
  const char *err = "no level";

  if (text == NULL || !level_parse(&app->level, text, &err)) {
    char message[96];
    snprintf(message, sizeof(message), "Could not load level: %s", err);
    app_message(app, message);
    return false;
  }

  /* Playtests return to the editor; other ways in do not. */
  if (app->screen != SCREEN_EDITOR && app->screen != SCREEN_PLAY) {
    app->from_editor = false;
  }

  game_init(&app->game, &app->level);
  if (app->settings.lives) {
    game_set_lives(&app->game, SETTINGS_LIVES);
  }
  /* A jump held from the menu should not fire at once. */
  app->game.player.jump_held = true;

  memset(&app->play, 0, sizeof(app->play));
  app->play.jump_down = true;
  app_load_ghost(app);
  ghost_clear(&app->ghost_run);
  app->play.ghost_shown = app->settings.ghost && app->ghost_best.count > 0;
  app->play.banner = BANNER_TIME;
  app->screen = SCREEN_PLAY;
  play_snap_camera(app);
  return true;
}

/* The level "Next level" goes to after the one being played, or -1: the
   bonus level its secret exit unlocks, if the player left that way; after
   a bonus level, the level after the one that leads to it; otherwise the
   next one, unless that is a bonus level. */
static int next_level_index(const App *app) {
  int index = app->level_index;
  if (index < 0) {
    return -1;
  }
  if (app->game.secret_exit && levels_secret_target(index) >= 0) {
    return levels_secret_target(index);
  }
  int next =
      levels_is_bonus(index) ? levels_secret_source(index) + 1 : index + 1;
  return next > 0 && next < levels_count() && !levels_is_bonus(next) ? next
                                                                     : -1;
}

typedef enum {
  CHOICE_NONE,
  CHOICE_RESUME,
  CHOICE_RESTART,
  CHOICE_NEXT,
  CHOICE_LEVELS,
  CHOICE_MENU,
  CHOICE_EDITOR,
} Choice;

typedef struct {
  const char *label;
  Choice choice;
} MenuItem;

static int overlay_items(const App *app, MenuItem *items) {
  int n = 0;
  bool builtin = app->level_index >= 0;
  MenuItem leave = app->from_editor
                       ? (MenuItem){"Back to editor", CHOICE_EDITOR}
                   : builtin ? (MenuItem){"Level select", CHOICE_LEVELS}
                             : (MenuItem){"Main menu", CHOICE_MENU};

  switch (app->play.overlay) {
  case OVERLAY_PAUSE:
    items[n++] = (MenuItem){"Resume", CHOICE_RESUME};
    items[n++] = (MenuItem){"Restart", CHOICE_RESTART};
    items[n++] = leave;
    /* A playtest goes back to the editor, which asks about unsaved work. */
    if (leave.choice == CHOICE_LEVELS) {
      items[n++] = (MenuItem){"Main menu", CHOICE_MENU};
    }
    break;
  case OVERLAY_GAME_OVER:
    items[n++] = (MenuItem){"Try again", CHOICE_RESTART};
    items[n++] = leave;
    break;
  default:
    if (builtin && !app->from_editor && next_level_index(app) >= 0) {
      items[n++] = (MenuItem){
          levels_is_bonus(next_level_index(app)) ? "Bonus level" : "Next level",
          CHOICE_NEXT};
    }
    items[n++] = (MenuItem){"Play again", CHOICE_RESTART};
    items[n++] = leave;
    break;
  }
  return n;
}

/* Overlay buttons, in UI units. */
static const float BUTTON_WIDTH = 300.0f;
static const float BUTTON_HEIGHT = 56.0f;
static const float BUTTON_SPACING = 68.0f;

static Rectangle overlay_panel(const App *app) {
  float cx = floorf(ui_width(app) / 2);
  if (app->play.overlay == OVERLAY_PAUSE) {
    return (Rectangle){cx - 210, 150, 420, 400};
  }
  if (app->play.overlay == OVERLAY_GAME_OVER) {
    return (Rectangle){cx - 230, 190, 460, 320};
  }
  /* Tall enough for the results, a line under them and three buttons. */
  return (Rectangle){cx - 260, 40, 520, 640};
}

static Rectangle overlay_button(const App *app, int i, int count) {
  Rectangle panel = overlay_panel(app);
  float bottom = panel.y + panel.height - 40;
  float top = bottom - (float)(count - 1) * BUTTON_SPACING - BUTTON_HEIGHT;
  return (Rectangle){panel.x + (panel.width - BUTTON_WIDTH) / 2,
                     top + (float)i * BUTTON_SPACING, BUTTON_WIDTH,
                     BUTTON_HEIGHT};
}

static void apply_choice(App *app, Choice choice) {
  assets_play(&app->assets, choice == CHOICE_RESUME ? SFX_RESUME : SFX_SELECT);

  switch (choice) {
  case CHOICE_RESUME:
    app->play.overlay = OVERLAY_NONE;
    /* The confirm key may also be jump: wait for a fresh press. */
    app->game.player.jump_held = true;
    break;
  case CHOICE_RESTART:
    play_start(app, app->level_index);
    break;
  case CHOICE_NEXT:
    play_start(app, next_level_index(app));
    break;
  case CHOICE_LEVELS:
    app->levels_cursor = app->level_index;
    app->screen = SCREEN_LEVELS;
    break;
  case CHOICE_MENU:
    app->screen = SCREEN_MENU;
    break;
  case CHOICE_EDITOR:
    editor_resume(app);
    break;
  case CHOICE_NONE:
    break;
  }
}

static void update_overlay(App *app) {
  MenuItem items[4];
  int count = overlay_items(app, items);
  PlayState *ps = &app->play;

  if (input_pressed(ACTION_UP)) {
    ps->cursor = (ps->cursor + count - 1) % count;
    assets_play(&app->assets, SFX_MOVE);
  }
  if (input_pressed(ACTION_DOWN)) {
    ps->cursor = (ps->cursor + 1) % count;
    assets_play(&app->assets, SFX_MOVE);
  }

  for (int i = 0; i < count; i++) {
    Rectangle r = overlay_button(app, i, count);
    if (CheckCollisionPointRec(ui_mouse(app), r)) {
      if (ps->cursor != i &&
          (GetMouseDelta().x != 0 || GetMouseDelta().y != 0)) {
        ps->cursor = i;
      }
      if (ui_clicked(app, r)) {
        apply_choice(app, items[i].choice);
        return;
      }
    }
  }

  if (input_pressed(ACTION_CONFIRM)) {
    apply_choice(app, items[ps->cursor].choice);
  } else if (ps->overlay == OVERLAY_PAUSE &&
             (input_pressed(ACTION_BACK) || input_pressed(ACTION_PAUSE))) {
    assets_play(&app->assets, SFX_RESUME);
    ps->overlay = OVERLAY_NONE;
  } else if (input_pressed(ACTION_RESTART)) {
    /* As in play: straight into another try. */
    apply_choice(app, CHOICE_RESTART);
  }
}

void play_update(App *app) {
  PlayState *ps = &app->play;
  float dt = app->dt;

  if (ps->overlay != OVERLAY_NONE) {
    /* A key pressed in a menu is not a press for the game. */
    ps->jump_down = true;
    ps->jump_queued = false;
    update_overlay(app);
    if (app->screen != SCREEN_PLAY) {
      return;
    }
  } else if (app->game.status == GAME_WON || app->game.status == GAME_OVER) {
    /* The run is recorded when the results appear; pausing or restarting
       before then would lose it. */
  } else if (input_pressed(ACTION_PAUSE) || app->focus_lost) {
    ps->overlay = OVERLAY_PAUSE;
    ps->cursor = 0;
    assets_play(&app->assets, SFX_PAUSE);
  } else if (input_pressed(ACTION_RESTART)) {
    play_start(app, app->level_index);
    return;
  }

  if (ps->overlay != OVERLAY_PAUSE) {
    GameInput input =
        ps->overlay == OVERLAY_NONE ? input_game() : (GameInput){0};
    /* The game finds presses itself, but only sees the frames it steps: a
       quick tap during a freeze would be over before it looked. */
    ps->jump_queued = ps->jump_queued || (input.jump && !ps->jump_down);
    ps->jump_down = input.jump;
    /* A freeze holds the game, and its clock, still; effects play on. */
    if (ps->freeze > 0) {
      ps->freeze -= dt;
    } else {
      ps->accumulator += dt;
    }
    int steps = 0;
    while (ps->accumulator >= GAME_DT && steps < MAX_STEPS) {
      float walked = app->game.player.walk_time;
      GameInput now = input;
      if (ps->jump_queued) {
        now.jump = true;
        app->game.player.jump_held = false;
        ps->jump_queued = false;
      }
      game_step(&app->game, &now);
      ghost_record(&app->ghost_run, &app->game);
      float walking = app->game.player.walk_time;
      if (walking > 0 &&
          floorf(walking / STEP_INTERVAL) != floorf(walked / STEP_INTERVAL)) {
        assets_play_step(&app->assets);
      }
      for (int i = 0; i < app->game.event_count; i++) {
        handle_event(app, &app->game.events[i]);
      }
      /* Dust off the wall the player slides down. */
      const Player *pl = &app->game.player;
      if (pl->wall_slide != 0 && GetRandomValue(0, 9) == 0) {
        float wx = pl->wall_slide > 0 ? pl->x + (float)PLAYER_WIDTH : pl->x;
        spawn_particles(ps, wx, pl->y + (float)PLAYER_HEIGHT - 4, 1,
                        (Color){235, 230, 225, 255}, 20, 15, 0);
      }
      ps->accumulator -= GAME_DT;
      steps++;
    }
    if (steps == MAX_STEPS) {
      ps->accumulator = 0;
    }

    update_effects(ps, dt);
    update_camera(app, dt);
    ps->shake = fmaxf(0, ps->shake - dt * 20.0f);
    ps->banner = fmaxf(0, ps->banner - dt);
    update_player_emote(app, dt);

    if (app->game.status == GAME_DEAD) {
      ps->fade =
          fminf(1.0f, fmaxf(0.0f, (app->game.status_time - 0.75f) * 2.5f));
    } else {
      ps->fade = fmaxf(0, ps->fade - dt * 3.0f);
    }

    if (app->game.status == GAME_WON && ps->overlay == OVERLAY_NONE &&
        app->game.status_time >= COMPLETE_DELAY) {
      ps->overlay = OVERLAY_COMPLETE;
      ps->cursor = 0;
      /* A playtest is of a draft that may change before it is saved, so it
         leaves no record or ghost behind. */
      ps->new_best = app->from_editor ? 0 : app_record_run(app);
      if ((ps->new_best & PROGRESS_BEST_TIME) != 0) {
        app_save_ghost(app);
      }
    }

    if (app->game.status == GAME_OVER && ps->overlay == OVERLAY_NONE &&
        app->game.status_time >= GAME_OVER_DELAY) {
      ps->overlay = OVERLAY_GAME_OVER;
      ps->cursor = 0;
    }
  }
}

/* ---- Drawing ---- */

/* A dark translucent plate behind HUD text, so it reads over any sky. */
static void hud_plate(float x, float y, float w, float h, float alpha) {
  DrawRectangleRounded((Rectangle){x, y, w, h}, 0.35f, 4,
                       (Color){20, 14, 30, (unsigned char)(150.0f * alpha)});
}

static void draw_hud(const App *app) {
  const Assets *a = &app->assets;
  const Game *g = &app->game;
  char text[64];

  /* Left: hearts, gems and keys, with coins (and lives, when limited)
     below. */
  float row =
      (float)GAME_MAX_HP * 17 + 6 + (float)(g->level.gem_count + g->keys) * 15;
  snprintf(text, sizeof(text), "x%d", g->coins);
  float coins = 22 + render_number_width(text, false, 1);
  char lives[16] = "";
  float lives_x = coins + 8;
  if (g->lives >= 0) {
    snprintf(lives, sizeof(lives), "x%d", g->lives);
    coins = lives_x + 21 + render_number_width(lives, false, 1);
  }
  hud_plate(1, 1, fmaxf(row, coins) + 6, 38, 1);

  for (int i = 0; i < GAME_MAX_HP; i++) {
    int sprite = i < g->player.hp ? SPRITE_HEART_FULL : SPRITE_HEART_EMPTY;
    /* The heart just lost breaks while the player blinks. */
    if (i == g->player.hp && g->player.invulnerable > 0.5f &&
        g->status == GAME_PLAYING) {
      sprite = SPRITE_HEART_HALF;
    }
    assets_draw(a, SHEET_TILES, sprite, 4 + (float)i * 17, 2, false, WHITE);
  }

  float x = 4 + GAME_MAX_HP * 17 + 4;
  for (int i = 0; i < g->level.gem_count; i++) {
    bool have = (g->gems & (1u << i)) != 0;
    assets_draw(a, SHEET_TILES, SPRITE_GEM, x, 2, false,
                have ? WHITE : (Color){255, 255, 255, 120});
    x += 15;
  }

  for (int i = 0; i < g->keys; i++) {
    assets_draw(a, SHEET_TILES, SPRITE_KEY, x + 2, 2, false, WHITE);
    x += 15;
  }

  assets_draw(a, SHEET_TILES, SPRITE_COIN, 4, 20, false, WHITE);
  render_number(a, text, 22, 20, false, 1, WHITE);
  if (lives[0] != '\0') {
    /* The astronaut's head, cut from its sprite so it fits the row. */
    Texture2D sheet = a->sheets[SHEET_CHARACTERS];
    int sprite = render_skin_sprite(app->settings.skin);
    Rectangle src = {(float)(sprite % 9 * 24) + 3, (float)(sprite / 9 * 24) + 3,
                     18, 16};
    DrawTexturePro(sheet, src, (Rectangle){lives_x, 21, 18, 16},
                   (Vector2){0, 0}, 0, WHITE);
    render_number(a, lives, lives_x + 20, 20, false, 1, WHITE);
  }

  /* Right: score, and the time under it. */
  char score[32];
  char time[32];
  snprintf(score, sizeof(score), "%06d", g->score);
  ui_format_time(time, sizeof(time), g->time);
  bool timer = app->settings.show_timer;
  float w = render_number_width(score, false, 1);
  if (timer) {
    w = fmaxf(w, render_number_width(time, false, 1));
  }

  float right = view_width(app) - 6;
  hud_plate(right - w - 5, 1, w + 10, timer ? 38 : 19, 1);
  render_number(a, score, right - render_number_width(score, false, 1), 1,
                false, 1, WHITE);
  if (timer) {
    render_number(a, time, right - render_number_width(time, false, 1), 19,
                  false, 1, (Color){255, 224, 140, 255});
  }
}

/* The boss's name and hit points, across the top while it fights. */
static void draw_boss_bar(const App *app) {
  const Game *g = &app->game;
  if (g->boss < 0) {
    return;
  }
  const Entity *boss = &g->entities[g->boss];
  if (!boss->alive) {
    return;
  }

  float cx = floorf(view_width(app) / 2);
  float w = 120;
  float alpha = boss->dying ? fmaxf(0, boss->timer / GAME_BOSS_DEFEAT) : 1;
  hud_plate(cx - w / 2 - 6, 1, w + 12, 30, alpha);
  ui_text_centered("STONE KING", cx, 3, 10,
                   (Color){255, 224, 140, (unsigned char)(255 * alpha)});
  float seg = (w - (float)(GAME_BOSS_HP - 1) * 3) / (float)GAME_BOSS_HP;
  for (int i = 0; i < GAME_BOSS_HP; i++) {
    Rectangle r = {cx - w / 2 + (float)i * (seg + 3), 18, seg, 8};
    DrawRectangleRec(r, (Color){40, 30, 50, (unsigned char)(220 * alpha)});
    if (i < boss->hp && !boss->dying) {
      DrawRectangleRec((Rectangle){r.x + 1, r.y + 1, r.width - 2, r.height - 2},
                       (Color){230, 70, 70, 255});
      DrawRectangleRec((Rectangle){r.x + 1, r.y + 1, r.width - 2, 2},
                       (Color){255, 150, 140, 255});
    }
  }
}

/* While a button keeps the switch blocks swapped, a bar running down
   under the left of the HUD. */
static void draw_switch_timer(const App *app) {
  const Game *g = &app->game;
  if (g->switch_timer <= 0) {
    return;
  }
  float k = g->switch_timer / GAME_BUTTON_TIME;
  float w = 60;
  bool hurry = g->switch_timer < 2.0f;
  bool blink = hurry && fmodf(g->switch_timer, 0.4f) < 0.2f;
  hud_plate(1, 41, w + 8, 10, 1);
  DrawRectangleRec((Rectangle){5, 44, w, 4}, (Color){40, 30, 50, 255});
  Color fill =
      g->swapped ? (Color){90, 150, 255, 255} : (Color){235, 80, 80, 255};
  if (blink) {
    fill = WHITE;
  }
  DrawRectangleRec((Rectangle){5, 44, floorf(w * k), 4}, fill);
}

static void draw_banner(const App *app) {
  const PlayState *ps = &app->play;
  if (ps->banner <= 0 || ps->overlay != OVERLAY_NONE) {
    return;
  }

  float alpha = fminf(1.0f, ps->banner / 0.5f);
  Color c = UI_TEXT;
  Color accent = UI_ACCENT;
  c.a = (unsigned char)(255.0f * alpha);
  accent.a = c.a;
  float cx = view_width(app) / 2;
  char heading[48];

  if (app->level_index >= 0) {
    snprintf(heading, sizeof(heading),
             levels_is_bonus(app->level_index) ? "BONUS LEVEL %d" : "LEVEL %d",
             levels_number(app->level_index));
  } else {
    snprintf(heading, sizeof(heading), "%s",
             app->from_editor ? "PLAYTEST" : "CUSTOM LEVEL");
  }
  float bottom = app->level_index == 0 ? 122 : 100;
  DrawRectangle(0, 50, (int)view_width(app), (int)bottom - 50,
                (Color){20, 14, 30, (unsigned char)(140.0f * alpha)});
  ui_text_centered(heading, cx, 58, 10, accent);
  ui_text_centered(app->level.title, cx, 72, 20, c);

  if (app->level_index == 0 && alpha >= 1.0f) {
    static const Prompt PROMPTS[] = {PROMPT_MOVE, PROMPT_JUMP, PROMPT_CLIMB,
                                     PROMPT_PAUSE};
    static const char *const LABELS[] = {"Move", "Jump", "Climb", "Pause"};
    float total = 0;
    for (int i = 0; i < 4; i++) {
      total += ui_hint_width(PROMPTS[i], LABELS[i], 1, 10) + (i > 0 ? 12 : 0);
    }
    float x = floorf(cx - total / 2);
    for (int i = 0; i < 4; i++) {
      x += ui_hint(&app->assets, PROMPTS[i], LABELS[i], x, 100, 1, 10, UI_TEXT,
                   false) +
           12;
    }
  }
}

/* Coins in the level, counting the one inside each box. */
static int coin_total(const Level *level) {
  int total = level->coin_count;
  for (int y = 0; y < level->height; y++) {
    for (int x = 0; x < level->width; x++) {
      total += level->tiles[y][x] == TILE_BOX;
    }
  }
  /* And the one each mimic lets out when it is beaten. */
  for (int i = 0; i < level->spawn_count; i++) {
    total += level->spawns[i].type == SPAWN_MIMIC;
  }
  return total;
}

/* A line of the results; a record is marked with a star. */
static void stat_line(const char *label, const char *value, Rectangle box,
                      float y, bool record) {
  ui_text(label, box.x + 32, y, 20, UI_INK);
  if (record) {
    ui_text("*", box.x + 40 + (float)ui_text_width(label, 20), y, 20,
            (Color){200, 120, 20, 255});
  }
  ui_text(value, box.x + box.width - 32 - (float)ui_text_width(value, 20), y,
          20, UI_INK);
}

void play_draw_ui(App *app) {
  PlayState *ps = &app->play;
  if (ps->overlay == OVERLAY_NONE) {
    return;
  }

  const Assets *a = &app->assets;
  const Game *g = &app->game;
  Rectangle panel = overlay_panel(app);
  float cx = panel.x + panel.width / 2;
  char text[64];

  DrawRectangle(-2000, -2000, 6000, 6000, (Color){10, 8, 20, 140});
  ui_panel(a, panel, UI_PANEL);

  if (ps->overlay == OVERLAY_PAUSE) {
    ui_text_centered("PAUSED", cx, panel.y + 36, 40, UI_TEXT);
  } else if (ps->overlay == OVERLAY_GAME_OVER) {
    ui_text_centered("GAME OVER", cx, panel.y + 36, 40, UI_ACCENT);
    ui_format_time(text, sizeof(text), g->time);
    char line[96];
    snprintf(line, sizeof(line), "Out of lives at %s", text);
    ui_text_centered(line, cx, panel.y + 96, 20, UI_TEXT);
  } else {
    ui_text_centered(g->secret_exit ? "SECRET EXIT!" : "LEVEL COMPLETE", cx,
                     panel.y + 34, 40, UI_ACCENT);

    /* This run's medal, beside the gems. */
    int par = app->level.par;
    int time_ms = (int)lroundf(g->time * 1000.0f);
    Medal medal = medal_for_time(par, time_ms);
    if (par > 0) {
      ui_medal(medal, panel.x + 48, panel.y + 90, 4);
    }

    for (int i = 0; i < g->level.gem_count; i++) {
      bool have = (g->gems & (1u << i)) != 0;
      float gx = cx - (float)g->level.gem_count * 32 + (float)i * 64 + 5;
      ui_sprite(a, SHEET_TILES, SPRITE_GEM, gx, panel.y + 92, 3,
                have ? WHITE : (Color){255, 255, 255, 70});
    }

    /* One line of results every 32 units; the last is the medal, if the
       level has a par time. */
    Rectangle box = {panel.x + 40, panel.y + 160, panel.width - 80, 190};
    ui_panel(a, box, UI_PANEL_INSET);
    float y = box.y + 24;
    bool first = (ps->new_best & PROGRESS_FIRST) != 0;
    ui_format_time(text, sizeof(text), g->time);
    stat_line("Time", text, box, y,
              !first && (ps->new_best & PROGRESS_BEST_TIME));
    int total = coin_total(&app->level);
    snprintf(text, sizeof(text), "%d / %d", g->coins, total);
    stat_line("Coins", text, box, y + 32,
              !first && (ps->new_best & PROGRESS_MOST_COINS));
    /* The share of coins found, in the big pixel digits, beside the
       panel. */
    if (total > 0) {
      char share[16];
      snprintf(share, sizeof(share), "%d%%", g->coins * 100 / total);
      render_number(a, share,
                    box.x + box.width - render_number_width(share, true, 2) - 8,
                    panel.y + 96, true, 2, WHITE);
    }
    snprintf(text, sizeof(text), "%d", g->deaths);
    stat_line("Deaths", text, box, y + 64,
              !first && (ps->new_best & PROGRESS_FEWEST_DEATHS));
    snprintf(text, sizeof(text), "%d", g->score);
    stat_line("Score", text, box, y + 96,
              !first && (ps->new_best & PROGRESS_BEST_SCORE));
    /* What this run won, and how fast gold is if it was not gold. */
    if (par > 0) {
      char goal[16];
      ui_format_time(goal, sizeof(goal), (float)par);
      if (medal == MEDAL_GOLD) {
        snprintf(text, sizeof(text), "Gold");
      } else {
        snprintf(text, sizeof(text), "%s (gold in %s)",
                 medal == MEDAL_NONE ? "None" : ui_medal_name(medal), goal);
      }
      stat_line("Medal", text, box, y + 128, false);
    }

    float bob = floorf(sinf(app->time * 6.0f) * 2.0f);
    if ((ps->new_best & PROGRESS_SECRET) != 0 && app->level_index >= 0 &&
        levels_secret_target(app->level_index) >= 0) {
      ui_text_centered("Bonus level unlocked!", cx,
                       box.y + box.height + 14 + bob, 20, UI_ACCENT);
    } else if (!first &&
               (ps->new_best & (PROGRESS_BEST_TIME | PROGRESS_BEST_SCORE |
                                PROGRESS_NEW_GEM)) != 0) {
      ui_text_centered("New best!", cx, box.y + box.height + 14 + bob, 20,
                       UI_ACCENT);
    }
  }

  MenuItem items[4];
  int count = overlay_items(app, items);
  for (int i = 0; i < count; i++) {
    ui_button(app, items[i].label, overlay_button(app, i, count),
              i == ps->cursor);
  }
}

void play_draw(App *app) {
  const PlayState *ps = &app->play;
  float vw = view_width(app);

  float sx = 0;
  float sy = 0;
  if (ps->shake > 0) {
    sx = random_float(-ps->shake, ps->shake);
    sy = random_float(-ps->shake, ps->shake);
  }

  View view = {floorf(ps->cam_x + sx), floorf(ps->cam_y + sy), vw,
               (float)VIEW_HEIGHT};
  render_background(&app->assets, app->game.level.theme, view,
                    level_height(app));

  Camera2D camera = {.target = {view.x, view.y}, .zoom = 1.0f};
  BeginMode2D(camera);
  float gx;
  float gy;
  unsigned gflags;
  if (ps->ghost_shown &&
      ghost_at(&app->ghost_best, app->game.time, &gx, &gy, &gflags)) {
    render_ghost(&app->assets, gx, gy, gflags, app->settings.skin, app->time);
  }
  render_world(&app->assets, &app->game, view, app->settings.skin, app->time);
  const Player *pl = &app->game.player;
  render_emote(&app->assets, (Emote)ps->emote, pl->x + (float)PLAYER_WIDTH / 2,
               pl->y - 3, ps->emote_age, app->time);
  draw_effects(app);
  EndMode2D();

  if (ps->fade > 0) {
    DrawRectangle(0, 0, (int)vw, VIEW_HEIGHT,
                  (Color){10, 8, 20, (unsigned char)(ps->fade * 255.0f)});
  }

  if (ps->overlay == OVERLAY_NONE) {
    draw_hud(app);
    draw_switch_timer(app);
    draw_boss_bar(app);
    draw_banner(app);
  }
}
