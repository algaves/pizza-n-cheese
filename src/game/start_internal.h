#ifndef _PC_START_INTERNAL_H
#define _PC_START_INTERNAL_H

/* The start window's layout, shared by its input and its picture. */

#include "drive_scene_internal.h"

/* Its places in the 480 x 360 dots, the woman's and then the man's. */
#define _PC_PORTRAIT_X(man) ((man) ? 263 : 122)
#define _PC_PORTRAIT_Y 77
#define _PC_PORTRAIT_WIDTH 96
#define _PC_PORTRAIT_HEIGHT 108
#define _PC_LAMP_X(man) ((man) ? 251 : 110)
#define _PC_KEY_X(man) ((man) ? 275 : 134)
#define _PC_KEY_Y 202
#define _PC_KEY_WIDTH 87
#define _PC_KEY_HEIGHT 20

/* The pictures of assets/ui that it shows. */
extern const char *const _pc_start_pieces[PC_START_PIECES];

/* The dots' size, and the dot in the window's corner, negated. */
typedef struct _PC_DOTS {
    int k, left, top;
} _PC_DOTS;

_PC_DOTS _pc_get_dots(int width, int height);
/*
 * The dim street and the pieces, in dots, for a window this large; NULL on
 * failure.
 */
PC_IMAGE *_pc_compose_start(const PC_START *start, const char *rules,
                            int width, int height);

/* Frees what was composed and lettered: the next frame makes it again. */
void _pc_forget_start_picture(PC_START *start);

#endif
