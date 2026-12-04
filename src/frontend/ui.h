#ifndef PLATFORMER_UI_H
#define PLATFORMER_UI_H

#include "app.h"

#include <raylib.h>
#include <stdbool.h>

/* Drawing happens in two layers:

   - the pixel canvas (VIEW_HEIGHT pixels tall) holds the world and the HUD,
     drawn with the pixel art sheets;
   - the UI layer (UI_HEIGHT units tall, drawn at window resolution) holds
     menus and overlays, drawn with the smooth RPG UI pack.

   Text uses raylib's built-in pixel font at multiples of its 10 pixel size
   in both. Text helpers draw in whatever space is active. */

enum { UI_HEIGHT = 720 };

#define UI_TEXT ((Color){255, 255, 255, 255})
#define UI_SHADOW ((Color){38, 28, 48, 255})
#define UI_DIM ((Color){214, 200, 170, 255})
#define UI_ACCENT ((Color){255, 214, 92, 255})
#define UI_GOOD ((Color){150, 230, 120, 255})
/* Dark brown for text on the beige parts of the UI pack. */
#define UI_INK ((Color){92, 62, 40, 255})
#define UI_INK_DIM ((Color){150, 118, 84, 255})

typedef enum {
  PROMPT_CONFIRM,
  PROMPT_BACK,
  PROMPT_JUMP,
  PROMPT_MOVE,
  PROMPT_CLIMB,
  PROMPT_CHANGE,
  PROMPT_PAUSE,
  PROMPT_RESTART,
  PROMPT_EDIT,
} Prompt;

int ui_text_width(const char *text, int size);

/* Draws text left-aligned at (x, y). Light colours get a drop shadow. */
void ui_text(const char *text, float x, float y, int size, Color color);

void ui_text_centered(const char *text, float cx, float y, int size,
                      Color color);

/* Formats seconds as m:ss.cc. */
void ui_format_time(char *out, int size, float seconds);

/* Draws the input prompt icons for prompt, as keys or gamepad buttons
   depending on what was used last, each scale times 16 pixels. Returns the
   width drawn. */
float ui_prompt(const Assets *assets, Prompt prompt, float x, float y,
                float scale, bool dark);

/* A prompt followed by a label. Returns the width drawn. */
float ui_hint(const Assets *assets, Prompt prompt, const char *label, float x,
              float y, float scale, int text_size, Color color, bool dark);

/* Width ui_hint would take. */
float ui_hint_width(Prompt prompt, const char *label, float scale,
                    int text_size);

/* ---- The UI layer ---- */

/* Width of the UI layer in units; its height is UI_HEIGHT. */
float ui_width(const App *app);

Vector2 ui_mouse(const App *app);

/* Starts and ends drawing in the UI layer, straight to the window. */
void ui_begin(const App *app);

void ui_end(void);

/* A nine-patch panel from the UI pack: UI_PANEL or UI_PANEL_INSET. */
void ui_panel(const Assets *assets, Rectangle rect, UiTexture texture);

/* A long button with a label. Selected buttons are light with an arrow.
   Returns true if the mouse is over it. */
bool ui_button(const App *app, const char *label, Rectangle rect,
               bool selected);

/* Notes where the left mouse button went down, for ui_clicked. Call once a
   frame, before the screens update. */
void ui_track_press(const App *app);

/* True when the left mouse button was released over rect this frame, having
   been pressed over it too, so letting go of a drag is not a click. */
bool ui_clicked(const App *app, Rectangle rect);

/* A horizontal bar filled to fraction (0 to 1). */
void ui_bar(const Assets *assets, Rectangle rect, float fraction);

/* Draws a UI pack texture with its top-left at (x, y). */
void ui_icon(const Assets *assets, UiTexture texture, float x, float y,
             float scale);

/* Draws a pixel art sprite scaled by a whole number. */
void ui_sprite(const Assets *assets, Sheet sheet, int index, float x, float y,
               float scale, Color tint);

/* Draws a medal, 12 by 16 pixels times scale, with its top-left at (x, y).
   MEDAL_NONE draws an empty outline, for a medal not yet won. */
void ui_medal(Medal medal, float x, float y, float scale);

/* The name of a medal, such as "Gold"; "" for MEDAL_NONE. */
const char *ui_medal_name(Medal medal);

/* The touch controls, over the whole window, outside the UI layer. */
void ui_touch_controls(void);

/* The mouse pointer, if show and the mouse is in use. */
void ui_cursor(const App *app, bool show);

#endif
