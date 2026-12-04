#include "ui.h"

#include "input.h"

#include <math.h>
#include <stdio.h>

/* UI units per canvas pixel. */
static const float UI_PER_PIXEL = (float)UI_HEIGHT / (float)VIEW_HEIGHT;

/* Icons on the input prompts sheet. */
enum {
  KEY_ICON_ESC = 17,
  KEY_ICON_R = 88,
  KEY_ICON_ENTER_LEFT = 134,
  KEY_ICON_ENTER_RIGHT = 135,
  KEY_ICON_SPACE = 153,
  KEY_ICON_UP = 166,
  KEY_ICON_RIGHT = 167,
  KEY_ICON_DOWN = 168,
  KEY_ICON_LEFT = 169,
  PAD_ICON_A = 4,
  PAD_ICON_B = 5,
  PAD_ICON_DPAD = 34,
  PAD_ICON_START = 617,
  PAD_ICON_SELECT = 616,
  NO_ICON = -1,
  /* Drawn specially: the sheet's Enter key is two rows tall. */
  ENTER_ICON = -2,
};

/* One part of a prompt: an icon, or a key name drawn as a key cap. */
typedef struct {
  int icon;
  char text[12];
} PromptPiece;

/* ---- Text ---- */

static Font font(void) {
  return GetFontDefault();
}

int ui_text_width(const char *text, int size) {
  return (int)MeasureTextEx(font(), text, (float)size, (float)(size / 10)).x;
}

static bool is_light(Color c) {
  return c.r + c.g + c.b > 3 * 150;
}

void ui_text(const char *text, float x, float y, int size, Color color) {
  float spacing = (float)(size / 10);
  /* Half a font pixel thick, so the outline does not fill the gaps between
     letters; one pixel for the smallest size. */
  float o = size >= 20 ? (float)size / 20.0f : 1.0f;
  Vector2 pos = {floorf(x), floorf(y)};

  /* Light text gets a dark outline and drop shadow, so it reads over any
     background. */
  if (is_light(color)) {
    static const float AROUND[][2] = {{-1, 0}, {1, 0},  {0, -1}, {-1, -1},
                                      {1, -1}, {-1, 1}, {1, 1},  {0, 2},
                                      {-1, 2}, {1, 2}};
    Color dark = UI_SHADOW;
    dark.a = color.a;
    for (size_t i = 0; i < sizeof(AROUND) / sizeof(AROUND[0]); i++) {
      DrawTextEx(font(), text,
                 (Vector2){pos.x + AROUND[i][0] * o, pos.y + AROUND[i][1] * o},
                 (float)size, spacing, dark);
    }
  }
  DrawTextEx(font(), text, pos, (float)size, spacing, color);
}

void ui_text_centered(const char *text, float cx, float y, int size,
                      Color color) {
  ui_text(text, cx - (float)ui_text_width(text, size) / 2, y, size, color);
}

void ui_format_time(char *out, int size, float seconds) {
  /* Rounded, so a run shows the same time here as its record in
     milliseconds does. */
  int hundredths = (int)lroundf(seconds * 100.0f);
  snprintf(out, (size_t)size, "%d:%02d.%02d", hundredths / 6000,
           hundredths / 100 % 60, hundredths % 100);
}

/* ---- Prompts ---- */

static PromptPiece key_piece(int key) {
  PromptPiece p = {.icon = NO_ICON};
  switch (key) {
  case KEY_ENTER:
    p.icon = ENTER_ICON;
    break;
  case KEY_ESCAPE:
    p.icon = KEY_ICON_ESC;
    break;
  case KEY_R:
    p.icon = KEY_ICON_R;
    break;
  case KEY_SPACE:
    p.icon = KEY_ICON_SPACE;
    break;
  case KEY_UP:
    p.icon = KEY_ICON_UP;
    break;
  case KEY_DOWN:
    p.icon = KEY_ICON_DOWN;
    break;
  case KEY_LEFT:
    p.icon = KEY_ICON_LEFT;
    break;
  case KEY_RIGHT:
    p.icon = KEY_ICON_RIGHT;
    break;
  default:
    input_key_name(key, p.text, sizeof(p.text));
    break;
  }
  return p;
}

static PromptPiece button_piece(int button) {
  PromptPiece p = {.icon = NO_ICON};
  switch (button) {
  case GAMEPAD_BUTTON_RIGHT_FACE_DOWN:
    p.icon = PAD_ICON_A;
    break;
  case GAMEPAD_BUTTON_RIGHT_FACE_RIGHT:
    p.icon = PAD_ICON_B;
    break;
  case GAMEPAD_BUTTON_MIDDLE_RIGHT:
    p.icon = PAD_ICON_START;
    break;
  case GAMEPAD_BUTTON_MIDDLE_LEFT:
    p.icon = PAD_ICON_SELECT;
    break;
  default:
    input_button_name(button, p.text, sizeof(p.text));
    break;
  }
  return p;
}

static bool is_dpad(int button) {
  return button >= GAMEPAD_BUTTON_LEFT_FACE_UP &&
         button <= GAMEPAD_BUTTON_LEFT_FACE_LEFT;
}

/* The pieces for prompt with the current bindings. Returns how many. */
static int prompt_pieces(Prompt prompt, PromptPiece out[2]) {
  bool pad = input_gamepad_active();
  Bind pair[2] = {BIND_LEFT, BIND_RIGHT};

  switch (prompt) {
  case PROMPT_CONFIRM:
    if (pad) {
      out[0] = button_piece(GAMEPAD_BUTTON_RIGHT_FACE_DOWN);
      return 1;
    }
    out[0] = key_piece(KEY_ENTER);
    return 1;
  case PROMPT_BACK:
    out[0] = pad ? button_piece(GAMEPAD_BUTTON_RIGHT_FACE_RIGHT)
                 : key_piece(KEY_ESCAPE);
    return 1;
  case PROMPT_CHANGE:
    if (pad) {
      out[0] = (PromptPiece){.icon = PAD_ICON_DPAD};
      return 1;
    }
    out[0] = key_piece(KEY_LEFT);
    out[1] = key_piece(KEY_RIGHT);
    return 2;
  case PROMPT_JUMP:
  case PROMPT_PAUSE:
  case PROMPT_RESTART: {
    Bind b = prompt == PROMPT_JUMP    ? BIND_JUMP
             : prompt == PROMPT_PAUSE ? BIND_PAUSE
                                      : BIND_RESTART;
    out[0] = pad ? button_piece(input_bound_button(b))
                 : key_piece(input_prompt_key(b));
    return 1;
  }
  case PROMPT_CLIMB:
    pair[0] = BIND_UP;
    pair[1] = BIND_DOWN;
    /* fall through */
  case PROMPT_MOVE:
    if (pad) {
      int a = input_bound_button(pair[0]);
      int b = input_bound_button(pair[1]);
      if (is_dpad(a) && is_dpad(b)) {
        out[0] = (PromptPiece){.icon = PAD_ICON_DPAD};
        return 1;
      }
      out[0] = button_piece(a);
      out[1] = button_piece(b);
      return 2;
    }
    out[0] = key_piece(input_prompt_key(pair[0]));
    out[1] = key_piece(input_prompt_key(pair[1]));
    return 2;
  case PROMPT_EDIT:
    out[0] =
        pad ? button_piece(GAMEPAD_BUTTON_RIGHT_FACE_UP) : key_piece(KEY_E);
    return 1;
  }
  return 0;
}

static int cap_text_size(float scale) {
  return scale >= 2 ? 20 : 10;
}

static float piece_width(const PromptPiece *p, float scale) {
  if (p->icon == ENTER_ICON) {
    return 32 * scale;
  }
  if (p->icon != NO_ICON) {
    return 16 * scale;
  }
  return (float)ui_text_width(p->text, cap_text_size(scale)) + 8 * scale;
}

/* The Enter key, one row tall: the bottom half of the sheet's L-shaped key
   without the stub of its upper part, closed with a top edge like the other
   keys have. */
static void draw_enter(const Assets *assets, float x, float y, float scale,
                       bool dark) {
  Texture2D sheet = assets->sheets[dark ? SHEET_PROMPTS_DARK : SHEET_PROMPTS];
  int columns = sheet.width / 16;
  int halves[2] = {KEY_ICON_ENTER_LEFT, KEY_ICON_ENTER_RIGHT};
  for (int i = 0; i < 2; i++) {
    Rectangle src = {(float)(halves[i] % columns * 16),
                     (float)(halves[i] / columns * 16) + 1, 16, 15};
    Rectangle dest = {floorf(x) + (float)i * 16 * scale, floorf(y) + scale,
                      16 * scale, 15 * scale};
    DrawTexturePro(sheet, src, dest, (Vector2){0, 0}, 0, WHITE);
  }

  Color ink = dark ? BLACK : WHITE;
  DrawRectangleRec(
      (Rectangle){floorf(x) + 2 * scale, floorf(y) + scale, 28 * scale, scale},
      ink);
  DrawRectangleRec(
      (Rectangle){floorf(x) + scale, floorf(y) + 2 * scale, 30 * scale, scale},
      ink);
}

float ui_prompt(const Assets *assets, Prompt prompt, float x, float y,
                float scale, bool dark) {
  PromptPiece pieces[2];
  int count = prompt_pieces(prompt, pieces);
  float w = 0;

  for (int i = 0; i < count; i++) {
    const PromptPiece *p = &pieces[i];
    if (p->icon == ENTER_ICON) {
      draw_enter(assets, x + w, y, scale, dark);
    } else if (p->icon != NO_ICON) {
      ui_sprite(assets, dark ? SHEET_PROMPTS_DARK : SHEET_PROMPTS, p->icon,
                x + w, y, scale, WHITE);
    } else {
      int size = cap_text_size(scale);
      float pw = piece_width(p, scale);
      Color ink = dark ? (Color){0, 0, 0, 255} : WHITE;
      Rectangle cap = {x + w + scale, y + scale, pw - 2 * scale, 14 * scale};
      DrawRectangleRoundedLinesEx(cap, 0.3f, 4, scale, ink);
      DrawText(p->text, (int)(cap.x + 3 * scale),
               (int)(cap.y + (cap.height - (float)size) / 2 + scale / 2), size,
               ink);
    }
    w += piece_width(p, scale);
  }

  return w;
}

float ui_hint_width(Prompt prompt, const char *label, float scale,
                    int text_size) {
  PromptPiece pieces[2];
  int count = prompt_pieces(prompt, pieces);
  float w = 0;
  for (int i = 0; i < count; i++) {
    w += piece_width(&pieces[i], scale);
  }
  return w + 4 * scale + (float)ui_text_width(label, text_size);
}

float ui_hint(const Assets *assets, Prompt prompt, const char *label, float x,
              float y, float scale, int text_size, Color color, bool dark) {
  float w = ui_prompt(assets, prompt, x, y, scale, dark);
  float text_y = y + (16 * scale - (float)text_size) / 2;
  ui_text(label, x + w + 4 * scale, text_y, text_size, color);
  return ui_hint_width(prompt, label, scale, text_size);
}

/* ---- The UI layer ---- */

float ui_width(const App *app) {
  return (float)app->view_width * UI_PER_PIXEL;
}

static float ui_zoom(const App *app) {
  return app->scale / UI_PER_PIXEL;
}

Vector2 ui_mouse(const App *app) {
  Vector2 m = GetMousePosition();
  float zoom = ui_zoom(app);
  return (Vector2){(m.x - app->offset.x) / zoom, (m.y - app->offset.y) / zoom};
}

void ui_begin(const App *app) {
  Camera2D camera = {
      .offset = app->offset,
      .zoom = ui_zoom(app),
  };
  BeginMode2D(camera);
}

void ui_end(void) {
  EndMode2D();
}

static void nine_patch(const Assets *assets, UiTexture texture, Rectangle r,
                       int border) {
  Texture2D t = assets->ui[texture];
  NPatchInfo info = {
      .source = {0, 0, (float)t.width, (float)t.height},
      .left = border,
      .top = border,
      .right = border,
      .bottom = border,
      .layout = NPATCH_NINE_PATCH,
  };
  DrawTextureNPatch(t, info, r, (Vector2){0, 0}, 0, WHITE);
}

void ui_panel(const Assets *assets, Rectangle rect, UiTexture texture) {
  nine_patch(assets, texture, rect, 24);
}

bool ui_button(const App *app, const char *label, Rectangle r, bool selected) {
  const Assets *a = &app->assets;
  bool hover = CheckCollisionPointRec(ui_mouse(app), r);
  bool pressed = hover && IsMouseButtonDown(MOUSE_BUTTON_LEFT);

  /* The pressed art is shorter: the button sinks into its shadow. */
  UiTexture texture = selected
                          ? (pressed ? UI_BUTTON_PRESSED : UI_BUTTON)
                          : (pressed ? UI_BUTTON_DARK_PRESSED : UI_BUTTON_DARK);
  Rectangle drawn = r;
  if (pressed) {
    drawn.y += 4;
    drawn.height -= 4;
  }
  nine_patch(a, texture, drawn, 16);

  int size = 20;
  float text_y = drawn.y + (drawn.height - 4 - (float)size) / 2;
  ui_text_centered(label, r.x + r.width / 2, text_y, size,
                   selected ? UI_INK : UI_TEXT);

  if (selected) {
    float bob = floorf(sinf(app->time * 8.0f) * 3.0f);
    Texture2D arrow = a->ui[UI_ARROW_RIGHT];
    ui_icon(a, UI_ARROW_RIGHT, r.x - (float)arrow.width - 8 + bob,
            r.y + (r.height - 4 - (float)arrow.height) / 2, 1);
  }

  return hover;
}

/* Where the left button last went down, in UI units. */
static Vector2 press_at = {-1e9f, -1e9f};

void ui_track_press(const App *app) {
  if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
    press_at = ui_mouse(app);
  }
}

bool ui_clicked(const App *app, Rectangle rect) {
  return IsMouseButtonReleased(MOUSE_BUTTON_LEFT) &&
         CheckCollisionPointRec(ui_mouse(app), rect) &&
         CheckCollisionPointRec(press_at, rect);
}

void ui_bar(const Assets *assets, Rectangle r, float fraction) {
  const Texture2D *ui = assets->ui;
  float cap = (float)ui[UI_BAR_BACK_LEFT].width * r.height /
              (float)ui[UI_BAR_BACK_LEFT].height;

  Rectangle left = {r.x, r.y, cap, r.height};
  Rectangle mid = {r.x + cap, r.y, r.width - 2 * cap, r.height};
  Rectangle right = {r.x + r.width - cap, r.y, cap, r.height};
  Rectangle full[3] = {left, mid, right};
  UiTexture back[3] = {UI_BAR_BACK_LEFT, UI_BAR_BACK_MID, UI_BAR_BACK_RIGHT};
  UiTexture fill[3] = {UI_BAR_LEFT, UI_BAR_MID, UI_BAR_RIGHT};

  for (int i = 0; i < 3; i++) {
    Texture2D t = ui[back[i]];
    DrawTexturePro(t, (Rectangle){0, 0, (float)t.width, (float)t.height},
                   full[i], (Vector2){0, 0}, 0, WHITE);
  }

  if (fraction <= 0) {
    return;
  }

  float width = 2 * cap + (r.width - 2 * cap) * fminf(1.0f, fraction);
  Rectangle filled[3] = {
      left,
      {r.x + cap, r.y, width - 2 * cap, r.height},
      {r.x + width - cap, r.y, cap, r.height},
  };
  for (int i = 0; i < 3; i++) {
    Texture2D t = ui[fill[i]];
    DrawTexturePro(t, (Rectangle){0, 0, (float)t.width, (float)t.height},
                   filled[i], (Vector2){0, 0}, 0, WHITE);
  }
}

void ui_icon(const Assets *assets, UiTexture texture, float x, float y,
             float scale) {
  Texture2D t = assets->ui[texture];
  DrawTextureEx(t, (Vector2){floorf(x), floorf(y)}, 0, scale, WHITE);
}

void ui_sprite(const Assets *assets, Sheet sheet, int index, float x, float y,
               float scale, Color tint) {
  float size = (float)assets_tile_size(sheet);
  Texture2D t = assets->sheets[sheet];
  int columns = (int)((float)t.width / size);
  Rectangle src = {(float)(index % columns) * size,
                   (float)(index / columns) * size, size, size};
  DrawTexturePro(t, src,
                 (Rectangle){floorf(x), floorf(y), size * scale, size * scale},
                 (Vector2){0, 0}, 0, tint);
}

/* ---- Medals ---- */

/* A medal on a ribbon: o outline, M metal, H highlight, D shade, R and B
   the ribbon. */
static const char *const MEDAL_ART[16] = {
    ".RRR....BBB.", ".RRR....BBB.", "..RRR..BBB..", "..RRR..BBB..",
    "...RRRBBB...", "....RRBB....", "...oooooo...", "..oMMMMMMo..",
    ".oMHHMMMMDo.", ".oMHMMMMMDo.", ".oMMMMMMMDo.", ".oMMMMMMMDo.",
    ".oMMMMMMDDo.", "..oMDDDDDo..", "...oooooo...", "............",
};

void ui_medal(Medal medal, float x, float y, float scale) {
  /* Metal, highlight and shade for bronze, silver and gold. */
  static const Color METAL[4][3] = {
      {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
      {{205, 127, 50, 255}, {240, 182, 120, 255}, {150, 86, 36, 255}},
      {{198, 208, 220, 255}, {255, 255, 255, 255}, {136, 148, 166, 255}},
      {{255, 200, 60, 255}, {255, 245, 180, 255}, {200, 138, 30, 255}},
  };
  const Color outline = {60, 40, 30, 255};
  const Color empty = {92, 62, 40, 90};
  const Color ribbon_r = {214, 72, 72, 255};
  const Color ribbon_b = {72, 120, 214, 255};

  x = floorf(x);
  y = floorf(y);
  for (int row = 0; row < 16; row++) {
    for (int col = 0; col < 12; col++) {
      char c = MEDAL_ART[row][col];
      Color color;
      if (c == '.') {
        continue;
      } else if (medal == MEDAL_NONE) {
        /* Only the outline of the disc. */
        if (c != 'o') {
          continue;
        }
        color = empty;
      } else if (c == 'o') {
        color = outline;
      } else if (c == 'M') {
        color = METAL[medal][0];
      } else if (c == 'H') {
        color = METAL[medal][1];
      } else if (c == 'D') {
        color = METAL[medal][2];
      } else {
        color = c == 'R' ? ribbon_r : ribbon_b;
      }
      DrawRectangle((int)(x + (float)col * scale),
                    (int)(y + (float)row * scale), (int)scale, (int)scale,
                    color);
    }
  }
}

const char *ui_medal_name(Medal medal) {
  switch (medal) {
  case MEDAL_GOLD:
    return "Gold";
  case MEDAL_SILVER:
    return "Silver";
  case MEDAL_BRONZE:
    return "Bronze";
  case MEDAL_NONE:
    break;
  }
  return "";
}

static const Color TOUCH_FILL = {38, 28, 48, 90};
static const Color TOUCH_HELD = {255, 255, 255, 110};
static const Color TOUCH_EDGE = {255, 255, 255, 150};
static const Color TOUCH_MARK = {255, 255, 255, 200};

/* A triangle pointing from centre in direction (dx, dy), size across. */
static void touch_arrow(Vector2 c, float dx, float dy, float size) {
  Vector2 tip = {c.x + dx * size * 0.55f, c.y + dy * size * 0.55f};
  Vector2 a = {c.x - dx * size * 0.35f - dy * size * 0.5f,
               c.y - dy * size * 0.35f + dx * size * 0.5f};
  Vector2 b = {c.x - dx * size * 0.35f + dy * size * 0.5f,
               c.y - dy * size * 0.35f - dx * size * 0.5f};
  /* raylib wants the corners counter-clockwise; either order draws. */
  DrawTriangle(tip, a, b, TOUCH_MARK);
  DrawTriangle(tip, b, a, TOUCH_MARK);
}

static void touch_button(Vector2 c, float r, bool held) {
  DrawCircleV(c, r, held ? TOUCH_HELD : TOUCH_FILL);
  DrawRing(c, r - 3, r, 0, 360, 48, TOUCH_EDGE);
}

void ui_touch_controls(void) {
  int w = GetScreenWidth();
  int h = GetScreenHeight();
  Vector2 c;
  float r;

  input_touch_pad(w, h, &c, &r);
  DrawCircleV(c, r, TOUCH_FILL);
  DrawRing(c, r - 3, r, 0, 360, 64, TOUCH_EDGE);

  static const struct {
    TouchControl control;
    float dx, dy;
  } ARROWS[] = {
      {TOUCH_LEFT, -1, 0},
      {TOUCH_RIGHT, 1, 0},
      {TOUCH_UP, 0, -1},
      {TOUCH_DOWN, 0, 1},
  };
  for (size_t i = 0; i < sizeof(ARROWS) / sizeof(ARROWS[0]); i++) {
    input_touch_place(ARROWS[i].control, w, h, &c, &r);
    if (input_touch_held(ARROWS[i].control)) {
      DrawCircleV(c, r, TOUCH_HELD);
    }
    touch_arrow(c, ARROWS[i].dx, ARROWS[i].dy, r);
  }

  input_touch_place(TOUCH_JUMP, w, h, &c, &r);
  touch_button(c, r, input_touch_held(TOUCH_JUMP));
  touch_arrow(c, 0, -1, r * 0.9f);

  input_touch_place(TOUCH_PAUSE, w, h, &c, &r);
  touch_button(c, r, input_touch_held(TOUCH_PAUSE));
  float bar_w = r * 0.22f;
  float bar_h = r * 0.9f;
  DrawRectangleRec(
      (Rectangle){c.x - bar_w * 1.6f, c.y - bar_h / 2, bar_w, bar_h},
      TOUCH_MARK);
  DrawRectangleRec(
      (Rectangle){c.x + bar_w * 0.6f, c.y - bar_h / 2, bar_w, bar_h},
      TOUCH_MARK);
}

void ui_cursor(const App *app, bool show) {
  if (!show || input_gamepad_active() || input_touch_shown()) {
    return;
  }

  Vector2 m = ui_mouse(app);
  ui_icon(&app->assets, UI_CURSOR, m.x - 4, m.y - 2, 1);
}
