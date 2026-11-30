#ifndef PLATFORMER_EDITOR_SCREEN_H
#define PLATFORMER_EDITOR_SCREEN_H

#include "app.h"

/* The level editor screen. */

/* Opens the editor on a new level. */
void editor_open_new(App *app);

/* Opens the editor on level text, which saves back to path (NULL or "" to
   save as a new file in the levels folder). Returns false, with a message,
   if text is not a level. */
bool editor_open_text(App *app, const char *text, const char *path);

/* Comes back from a playtest. */
void editor_resume(App *app);

void editor_update(App *app);

/* Draws the map into the pixel canvas. */
void editor_draw(App *app);

/* Draws the palette, the status bar and the menu in the UI layer. */
void editor_draw_ui(App *app);

#endif
