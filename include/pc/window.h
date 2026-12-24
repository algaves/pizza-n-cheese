#ifndef PC_WINDOW_H
#define PC_WINDOW_H

typedef struct PC_WINDOW PC_WINDOW;

/* NULL on failure. */
PC_WINDOW *pc_create_window(const char *title, int width, int height);
void pc_destroy_window(PC_WINDOW *window);

#endif
