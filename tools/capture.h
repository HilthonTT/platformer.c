#ifndef PLATFORMER_CAPTURE_H
#define PLATFORMER_CAPTURE_H

/* Scripted input and screen capture for recording the README media. Only
   built with `make CAPTURE=1`; `make media` runs the scripts in
   tools/media. */

#include <stdbool.h>

/* Handles a script command capture does not know itself. Returns false if
   the command is unknown too. */
typedef bool (*CaptureHandler)(const char *command, const char *args);

bool capture_start(const char *script_path, CaptureHandler handler);

/* Runs script commands up to the next wait and injects their input. Sets
 *dt to a fixed frame time. Returns false when the script has finished. */
bool capture_step(float *dt);

/* Whether the script wants the mouse pointer drawn. */
bool capture_cursor(void);

/* Grabs the frame being drawn, if a screenshot or recording wants it. Call
   just before EndDrawing. */
void capture_frame(void);

#endif
