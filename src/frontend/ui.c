#include "ui.h"

#include "input.h"

#include <math.h>
#include <stdio.h>

/* UI units per canvas pixel. */
static const float UI_PER_PIXEL = (float)UI_HEIGHT / (float)VIEW_HEIGHT;

/* Prompt icons on the input prompts sheet, up to two per prompt. */
typedef struct {
  int keys[2];
  int pad[2];
} PromptIcons;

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
};

static const PromptIcons PROMPTS[] = {
    [PROMPT_CONFIRM] = {{KEY_ICON_ENTER_LEFT, KEY_ICON_ENTER_RIGHT},
                        {PAD_ICON_A, NO_ICON}},
    [PROMPT_BACK] = {{KEY_ICON_ESC, NO_ICON}, {PAD_ICON_B, NO_ICON}},
    [PROMPT_JUMP] = {{KEY_ICON_SPACE, NO_ICON}, {PAD_ICON_A, NO_ICON}},
    [PROMPT_MOVE] = {{KEY_ICON_LEFT, KEY_ICON_RIGHT}, {PAD_ICON_DPAD, NO_ICON}},
    [PROMPT_CLIMB] = {{KEY_ICON_UP, KEY_ICON_DOWN}, {PAD_ICON_DPAD, NO_ICON}},
    [PROMPT_CHANGE] = {{KEY_ICON_LEFT, KEY_ICON_RIGHT},
                       {PAD_ICON_DPAD, NO_ICON}},
    [PROMPT_PAUSE] = {{KEY_ICON_ESC, NO_ICON}, {PAD_ICON_START, NO_ICON}},
    [PROMPT_RESTART] = {{KEY_ICON_R, NO_ICON}, {PAD_ICON_SELECT, NO_ICON}},
};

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
  int hundredths = (int)(seconds * 100.0f);
  snprintf(out, (size_t)size, "%d:%02d.%02d", hundredths / 6000,
           hundredths / 100 % 60, hundredths % 100);
}

/* ---- Prompts ---- */

static const int *prompt_icons(Prompt prompt) {
  return input_gamepad_active() ? PROMPTS[prompt].pad : PROMPTS[prompt].keys;
}

float ui_prompt(const Assets *assets, Prompt prompt, float x, float y,
                float scale, bool dark) {
  const int *icons = prompt_icons(prompt);
  float size = 16 * scale;
  float w = 0;

  for (int i = 0; i < 2 && icons[i] != NO_ICON; i++) {
    ui_sprite(assets, dark ? SHEET_PROMPTS_DARK : SHEET_PROMPTS, icons[i],
              x + w, y, scale, WHITE);
    w += size;
  }

  return w;
}

float ui_hint_width(Prompt prompt, const char *label, float scale,
                    int text_size) {
  const int *icons = prompt_icons(prompt);
  int count = icons[1] == NO_ICON ? 1 : 2;
  return (float)count * 16 * scale + 4 * scale +
         (float)ui_text_width(label, text_size);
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

bool ui_clicked(const App *app, Rectangle rect) {
  return IsMouseButtonReleased(MOUSE_BUTTON_LEFT) &&
         CheckCollisionPointRec(ui_mouse(app), rect);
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

void ui_cursor(const App *app, bool show) {
  if (!show || input_gamepad_active()) {
    return;
  }

  Vector2 m = ui_mouse(app);
  ui_icon(&app->assets, UI_CURSOR, m.x - 4, m.y - 2, 1);
}
