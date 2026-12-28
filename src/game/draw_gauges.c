/* The arcs at the edge of the instrument's glass (DESIGN.md, "Instrument"). */
#include <math.h>

#include "drive_scene_internal.h"

#define DEG_TO_RAD (3.14159265358979323846f / 180.0f)
#define PIECES 16

/* Pixels of the 640 x 480 screen, from the instrument's middle. */
#define INNER 48.0f
#define OUTER 51.0f
#define RIM 0.8f /* of the dark band around it */

/* From left to right, degrees clockwise from straight up. */
#define HEALTH_FROM 220.0f
#define HEALTH_TO 140.0f
#define SAIL_FROM -40.0f
#define SAIL_TO 40.0f
#define ENDING 1200 /* steps: it blinks in the last ten seconds, */
#define BLINK 60    /* twice in one */

static void draw_arc(PC_GRAPHICS *g, float x, float y, float scale,
                     float from, float to, float rim, PC_COLOR color)
{
    PC_VERTEX v[2 * (PIECES + 1)];
    int indices[6 * PIECES];
    int i;

    for (i = 0; i <= PIECES; i++) {
        const float a = (from + (to - from) * (float)i / PIECES) * DEG_TO_RAD;
        const float near = (INNER - rim) * scale, far = (OUTER + rim) * scale;

        v[2 * i] = (PC_VERTEX){x + near * sinf(a), y - near * cosf(a), 0.0f,
                               0.0f, color};
        v[2 * i + 1] = (PC_VERTEX){x + far * sinf(a), y - far * cosf(a), 0.0f,
                                   0.0f, color};
    }
    for (i = 0; i < PIECES; i++) {
        int *out = &indices[6 * i];

        out[0] = 2 * i;
        out[1] = out[3] = 2 * i + 1;
        out[2] = out[5] = 2 * i + 2;
        out[4] = 2 * i + 3;
    }
    pc_draw_geometry(g, NULL, v, 2 * (PIECES + 1), indices, 6 * PIECES);
}

/* A dark band, and of it the share that is left. */
static void draw_gauge(PC_GRAPHICS *g, float x, float y, float scale,
                       float from, float to, float share, PC_COLOR color)
{
    static const PC_COLOR dark = {43, 38, 44, 255};
    const float end = copysignf(1.0f, to - from);

    draw_arc(g, x, y, scale, from - end, to + end, RIM, dark);
    if (share > 0.0f) {
        draw_arc(g, x, y, scale, from, from + (to - from) * share, 0.0f,
                 color);
    }
}

void _pc_draw_gauges(PC_GRAPHICS *g, const PC_WORLD *w, float x, float y,
                     float scale)
{
    const PC_PLAYER *p = &w->players[0];
    /* As the engine's dial. */
    static const PC_COLOR sound = {58, 199, 87, 255},
                          worn = {245, 179, 36, 255},
                          low = {232, 57, 50, 255},
                          water = {95, 200, 216, 255};
    const float health = pc_get_player_health(p);

    draw_gauge(g, x, y, scale, HEALTH_FROM, HEALTH_TO, health,
               health > 0.6f ? sound : health > 0.3f ? worn : low);
    if (p->sail_steps > 0) {
        const bool lit =
            p->sail_steps > ENDING || p->sail_steps / (BLINK / 2) % 2 == 0;

        draw_gauge(g, x, y, scale, SAIL_FROM, SAIL_TO,
                   lit ? (float)p->sail_steps / PC_SAIL_STEPS : 0.0f, water);
    }
}
