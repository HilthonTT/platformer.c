#ifndef PLATFORMER_WEB_H
#define PLATFORMER_WEB_H

/* Browser support for the web build. In other builds web_init reports the
   storage ready at once and the rest do nothing. The browser side lives in
   web/library.js. */

#include <stdbool.h>

#if defined(__EMSCRIPTEN__)
#define WEB_BUILD 1
#else
#define WEB_BUILD 0
#endif

/* Mounts the browser's storage over the data folder and starts loading it;
   web_storage_is_ready says when it has. Also starts listening for pasted
   text. */
void web_init(void);

/* True once saved files can be read from the data folder. */
bool web_storage_is_ready(void);

/* Writes the data folder through to the browser's storage, so that what
   was saved there survives a reload. */
void web_persist(void);

/* Whether the page is shown fullscreen. The player can leave fullscreen
   with Escape without the game knowing, so this asks the browser. */
bool web_is_fullscreen(void);

/* Shows the page fullscreen, or leaves fullscreen. */
void web_set_fullscreen(bool on);

/* Whether the browser refused a request to go fullscreen since the last
   call. */
bool web_fullscreen_refused(void);

/* Whether the player is typing text, so the page lets through keys it
   would otherwise keep from the browser. */
void web_set_typing(bool typing);

/* Whether the browser should warn before the page is closed or reloaded,
   as the desktop game does with unsaved work in the editor. */
void web_set_unsaved(bool unsaved);

/* Whether the mouse pointer is over the page. raylib only learns this when
   the pointer enters the page, which it never does if it was already there
   when the page loaded. */
bool web_cursor_on_page(void);

/* The fingers on the screen: how many, and where each is in window
   pixels. None outside the browser. */
int web_touch_count(void);
float web_touch_x(int i);
float web_touch_y(int i);

/* Text pasted into the page since the last call, which the caller frees,
   or NULL if there is none. Browsers only hand a page the clipboard
   through a paste event, so this takes the place of GetClipboardText. */
char *web_take_paste(void);

#if WEB_BUILD
/* Called by the browser side, which hands over text allocated with
   malloc. */
void web_deliver_paste(char *text);

void web_storage_ready(void);
#endif

#endif
