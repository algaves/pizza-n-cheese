#ifndef _PC_START_CANVAS_H
#define _PC_START_CANVAS_H

/* What the start window is composed on: start_compose.c and start_bulbs.c. */

#include "start_internal.h"
#include "ui_internal.h"

/* In the order of start->pieces: see start_window.c. */
enum {
    SHADOW, WINDOW, GLOW, BULB, PLATE, WELL, GLASS, WOMAN, MAN, LAMP_ON,
    LAMP_OFF, KEY, KEY_LIT, FOCUS, LINE, CAP
};

typedef struct _PC_CANVAS {
    PC_IMAGE *image;
    const PC_START *start;
    _PC_PIECE_RULE rules[PC_START_PIECES];
    int left, top; /* of the 480 x 360 */
} _PC_CANVAS;

/* A piece at (x, y) of the 480 x 360, and one of one size by its middle. */
void _pc_put_start_piece(const _PC_CANVAS *c, int piece, int x, int y,
                         int width, int height);
void _pc_put_start_about(const _PC_CANVAS *c, int piece, float x, float y);
/* Around the window, leaving the nameplate's width at the top. */
void _pc_put_start_bulbs(const _PC_CANVAS *c, int left, int top, int width,
                         int height, int nameplate);

#endif
