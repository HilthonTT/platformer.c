#ifndef PLATFORMER_MENUS_H
#define PLATFORMER_MENUS_H

#include "app.h"

/* The title screen, level select and settings. */

void menus_init(App *app);

void menus_update(App *app);

/* Draws the scrolling level behind the menus, into the pixel canvas. */
void menus_draw(App *app);

/* Draws the menus themselves, in the UI layer. */
void menus_draw_ui(App *app);

#endif
