#ifndef PC_COLOR_H
#define PC_COLOR_H

#include <stdint.h>

/* Straight (not premultiplied) RGBA. */
typedef struct PC_COLOR {
    uint8_t r, g, b, a;
} PC_COLOR;

/* A corner of a triangle. u and v are 0 to 1, and unused without texture. */
typedef struct PC_VERTEX {
    float x, y;
    float u, v;
    PC_COLOR color;
} PC_VERTEX;

#endif
