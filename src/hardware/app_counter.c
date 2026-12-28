/*
 * Frames per second and the time each takes to make, in the top left, in the
 * interface font, or in SDL's 8 x 8 one if its files are missing.
 */
#include <stdio.h>

#include "app_internal.h"
#include "pc/system.h"

#define PERIOD 0.5 /* seconds the numbers are averaged over */
#define SCALE 2
#define FONT "fonts/tactical_18"

/* Loaded when first needed: the letters and their shadow. */
static PC_FONT *fonts[2];
static bool sought;

void _pc_unload_counter(void)
{
    pc_destroy_font(fonts[0]);
    pc_destroy_font(fonts[1]);
    fonts[0] = fonts[1] = NULL;
    sought = false;
}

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
    if (!sought) {
        char path[1024];

        sought = true;
        if (pc_get_asset_path(path, sizeof(path), FONT)) {
            fonts[0] = pc_load_font(g, path, ink);
            fonts[1] = pc_load_font(g, path, shadow);
        }
    }
    if (fonts[0] != NULL && fonts[1] != NULL) {
        pc_draw_font_text(g, fonts[1], 8 + SCALE, 8 + SCALE, text);
        pc_draw_font_text(g, fonts[0], 8, 8, text);
    } else {
        pc_draw_debug_text(g, 8 + SCALE, 8 + SCALE, SCALE, text, shadow);
        pc_draw_debug_text(g, 8, 8, SCALE, text, ink);
    }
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
