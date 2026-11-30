#ifndef PLATFORMER_PLAY_H
#define PLATFORMER_PLAY_H

#include "app.h"

/* Starts built-in level index, or the custom level when index is -1.
   Returns false if the level text does not parse. */
bool play_start(App *app, int index);

void play_update(App *app);

/* Draws the level and HUD into the pixel canvas. */
void play_draw(App *app);

/* Draws the pause or level complete overlay in the UI layer. */
void play_draw_ui(App *app);

/* Places the camera on the player straight away. */
void play_snap_camera(App *app);

#endif
