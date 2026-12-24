#include "pc/shape.h"

#include <math.h>
#include <stddef.h>

#include "sdl_internal.h"

void pc_draw_filled_polygon(PC_GRAPHICS *g, const float *x, const float *y,
                            int count, PC_COLOR color)
{
    PC_VERTEX vertices[PC_MAX_DRAW_VERTICES];
    int indices[(PC_MAX_DRAW_VERTICES - 2) * 3];
    int i;

    if (count < 3 || count > PC_MAX_DRAW_VERTICES) {
        return;
    }
    for (i = 0; i < count; i++) {
        vertices[i].x = x[i];
        vertices[i].y = y[i];
        vertices[i].u = 0.0f;
        vertices[i].v = 0.0f;
        vertices[i].color = color;
    }
    /* A fan fills any convex polygon, whatever its winding. */
    for (i = 0; i < count - 2; i++) {
        indices[3 * i] = 0;
        indices[3 * i + 1] = i + 1;
        indices[3 * i + 2] = i + 2;
    }
    pc_draw_geometry(g, NULL, vertices, count, indices, (count - 2) * 3);
}

void pc_draw_filled_rectangle(PC_GRAPHICS *g, float left, float top,
                              float right, float bottom, PC_COLOR color)
{
    const float x[4] = {left, right, right, left};
    const float y[4] = {top, top, bottom, bottom};

    pc_draw_filled_polygon(g, x, y, 4, color);
}

void pc_draw_line(PC_GRAPHICS *g, float x1, float y1, float x2, float y2,
                  PC_COLOR color, float thickness)
{
    const float length = hypotf(x2 - x1, y2 - y1);
    float nx, ny;

    if (length <= 0.0f ||
        _pc_draw_thin_line(g, x1, y1, x2, y2, color, thickness)) {
        return;
    }
    nx = (y1 - y2) / length * thickness / 2.0f;
    ny = (x2 - x1) / length * thickness / 2.0f;
    {
        const float x[4] = {x1 + nx, x2 + nx, x2 - nx, x1 - nx};
        const float y[4] = {y1 + ny, y2 + ny, y2 - ny, y1 - ny};

        pc_draw_filled_polygon(g, x, y, 4, color);
    }
}
