/* Frames per second and the time each takes to make, in the top left. */
#include <stdio.h>

#include "app_internal.h"

#define PERIOD 0.5 /* seconds the numbers are averaged over */
#define SCALE 2

void _pc_draw_counter(PC_GRAPHICS *g)
{
    static const PC_COLOR ink = {255, 255, 255, 255};
    static const PC_COLOR shadow = {0, 0, 0, 255};
    const struct _PC_COUNTER *c = &_pc_program.counter;
    char text[48];

    if (c->fps <= 0.0) {
        return;
    }
    snprintf(text, sizeof(text), "%.0f FPS  %.1f MS", c->fps, c->ms);
    pc_draw_debug_text(g, 8 + SCALE, 8 + SCALE, SCALE, text, shadow);
    pc_draw_debug_text(g, 8, 8, SCALE, text, ink);
}

void _pc_count_frame(double start, double end)
{
    struct _PC_COUNTER *c = &_pc_program.counter;
    double elapsed;

    if (c->since <= 0.0) {
        c->since = start;
    }
    c->frames++;
    c->work += end - start;
    elapsed = start - c->since;
    if (elapsed >= PERIOD) {
        c->fps = (c->frames - 1) / elapsed;
        c->ms = c->work * 1000.0 / c->frames;
        c->since = start;
        c->frames = 1;
        c->work = end - start;
    }
}
