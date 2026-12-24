#ifndef PC_WINDOW_H
#define PC_WINDOW_H

#include <stdbool.h>

typedef struct PC_WINDOW PC_WINDOW;

/* Resizable, down to 320 x 240. NULL on failure. */
PC_WINDOW *pc_create_window(const char *title, int width, int height);
void pc_destroy_window(PC_WINDOW *window);

/*
 * Fullscreen covers the display without changing its mode. The change may
 * happen later. Not for the browser, where a refused request leaves the canvas
 * stuck at one size.
 */
void pc_set_window_fullscreen(PC_WINDOW *window, bool fullscreen);
bool pc_is_window_fullscreen(const PC_WINDOW *window);

#endif
