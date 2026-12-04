#include "web.h"

#include <stdlib.h>

#if WEB_BUILD
#include <emscripten.h>

/* web_init, web_persist, web_is_fullscreen, web_set_fullscreen,
   web_fullscreen_refused, web_set_typing, web_set_unsaved,
   web_cursor_on_page and web_touch_count, _x and _y are in
   web/library.js. */

static bool storage_ready = false;
static char *pasted = NULL;

EMSCRIPTEN_KEEPALIVE void web_storage_ready(void) {
  storage_ready = true;
}

bool web_storage_is_ready(void) {
  return storage_ready;
}

EMSCRIPTEN_KEEPALIVE void web_deliver_paste(char *text) {
  /* Only the latest paste is kept if several arrive in a frame. */
  free(pasted);
  pasted = text;
}

char *web_take_paste(void) {
  char *text = pasted;
  pasted = NULL;
  return text;
}
#else
void web_init(void) {
}

bool web_storage_is_ready(void) {
  return true;
}

void web_persist(void) {
}

bool web_is_fullscreen(void) {
  return false;
}

void web_set_fullscreen(bool on) {
  (void)on;
}

bool web_fullscreen_refused(void) {
  return false;
}

void web_set_typing(bool typing) {
  (void)typing;
}

void web_set_unsaved(bool unsaved) {
  (void)unsaved;
}

bool web_cursor_on_page(void) {
  return true;
}

int web_touch_count(void) {
  return 0;
}

float web_touch_x(int i) {
  (void)i;
  return 0;
}

float web_touch_y(int i) {
  (void)i;
  return 0;
}

char *web_take_paste(void) {
  return NULL;
}
#endif
