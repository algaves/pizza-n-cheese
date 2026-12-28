/*
 * The pizza boxes thrown from the van (delivery_toss.c): each on an arc from it
 * to the customer's hands, seen larger the higher it is, over its shadow
 * (DESIGN.md, "The box in flight"). In world axes, over everything.
 */
#include <math.h>
#include <string.h>

#include "pc/building_view.h"
#include "pc/customer.h"

#include "drive_scene_internal.h"

#define SIDE 7.0f       /* world px of the box in the hands, at both ends */
#define CELL 1.5f       /* of the sheet, in sides of the box */
#define COLUMNS 16      /* of the way gone */
#define ROWS 8          /* headings */
#define TWICE 100       /* steps of a flight in which it spins twice */
#define ARC 45.0f       /* px high at the middle of the way */
#define SPINS 2.0f      /* turns on the way, of the flat picture */
#define SHADOW 10.0f    /* px of its shadow, */
#define SOUTH_EAST 2.5f /* and how far from under it, at the ends */
#define AWAY 6.0f       /* and more in the middle */
#define DEGREES (180.0f / 3.14159265f)

/* A square, u0 to u1 of the texture; angle in radians. */
static void draw_quad(PC_GRAPHICS *g, const PC_TEXTURE *texture,
                      const PC_VEC2 at, float side, float angle, float u0,
                      float v0, float u1, float v1)
{
    static const PC_COLOR white = {255, 255, 255, 255};
    static const int indices[6] = {0, 1, 2, 0, 2, 3};
    const float c = cosf(angle) * side / 2.0f, s = sinf(angle) * side / 2.0f;
    const PC_VERTEX v[4] = {{at[0] - c + s, at[1] - s - c, u0, v0, white},
                            {at[0] + c + s, at[1] + s - c, u1, v0, white},
                            {at[0] + c - s, at[1] + s + c, u1, v1, white},
                            {at[0] - c - s, at[1] - s + c, u0, v1, white}};

    pc_draw_geometry(g, texture, v, 4, indices, 6);
}

/* On the CPU renderer, which loads no picture for it, a diamond. */
static void draw_shadow(PC_GRAPHICS *g, const PC_TEXTURE *texture,
                        const PC_VEC2 at, float side)
{
    static const PC_COLOR shade = {0, 0, 0, 90};
    static const int indices[6] = {0, 1, 2, 0, 2, 3};
    const float half = side / 2.0f;
    const PC_VERTEX v[4] = {{at[0] - half, at[1], 0, 0, shade},
                            {at[0], at[1] - half, 0, 0, shade},
                            {at[0] + half, at[1], 0, 0, shade},
                            {at[0], at[1] + half, 0, 0, shade}};

    if (texture != NULL) {
        draw_quad(g, texture, at, side, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f);
    } else {
        pc_draw_geometry(g, NULL, v, 4, indices, 6);
    }
}

static void draw_box(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                     const _PC_SCOPE *scope, const PC_VEC2 at, float side,
                     float heading, float t, int steps)
{
    const bool software = strcmp(pc_get_graphics_name(g), "software") == 0;
    const float seen =
        software ? _pc_turn_heading(&scope->view, heading) : heading;
    const float step = 360.0f / ROWS;
    const int turn = (int)lroundf(seen / step);
    const int column = steps >= TWICE
                           ? (int)(2.0f * COLUMNS * t) % COLUMNS
                           : (int)fminf(COLUMNS * t, COLUMNS - 1.0f);
    const float u = (float)column / COLUMNS;
    const float v = (float)((turn % ROWS + ROWS) % ROWS) / ROWS;

    if (scene->flight_art == NULL) {
        if (scene->toss_art != NULL) {
            draw_quad(g, scene->toss_art, at, side, t * SPINS * 6.2831853f,
                      0.0f, 0.0f, 1.0f, 1.0f);
        }
    } else if (software) {
        pc_draw_upright_part(g, scene->flight_art, at[0], at[1], CELL * side,
                             u, v, u + 1.0f / COLUMNS, v + 1.0f / ROWS);
    } else {
        draw_quad(g, scene->flight_art, at, CELL * side,
                  (heading - step * (float)turn) / DEGREES, u, v,
                  u + 1.0f / COLUMNS, v + 1.0f / ROWS);
    }
}

void _pc_draw_tosses(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene, float alpha,
                     const _PC_SCOPE *scope)
{
    const float *eye = _pc_get_eye(scope)->position;
    int i;

    for (i = 0; i < PC_MAX_PIZZAS; i++) {
        const PC_TOSS *toss = &scene->world.delivery.tosses[i];
        const float dx = toss->to[0] - toss->from[0];
        const float dy = toss->to[1] - toss->from[1];
        /* Into the hands, not to the feet. */
        const float way =
            1.0f - fminf(PC_CUSTOMER_REACH / fmaxf(hypotf(dx, dy), 1.0f), 1.0f);
        float t, z, k, up, away;
        PC_VEC2 under, shadow, at;

        if (toss->steps == 0) {
            continue;
        }
        t = fminf(((float)toss->age + alpha) / (float)toss->steps, 1.0f);
        up = 4.0f * t * (1.0f - t);
        under[0] = toss->from[0] + t * way * dx;
        under[1] = toss->from[1] + t * way * dy;
        /* Its shadow, on the way from one ground to the other. */
        z = toss->from_z + t * (toss->to_z - toss->from_z);
        k = pc_get_height_scale(z);
        away = SOUTH_EAST + AWAY * up;
        shadow[0] = under[0] + away;
        shadow[1] = under[1] + away;
        pc_project_point(shadow, shadow, eye, k);
        draw_shadow(g, scene->walker_shadow, shadow, SHADOW * k);
        k = pc_get_height_scale(z + ARC * up);
        pc_project_point(at, under, eye, k);
        draw_box(g, scene, scope, at, SIDE * k * (1.0f + 1.5f * up),
                 atan2f(dy, dx) * DEGREES, t, toss->steps);
    }
}
