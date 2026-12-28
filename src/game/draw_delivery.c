/*
 * The round's guide (DESIGN.md, "Delivery markers"): a mark on the ground at
 * each stop to go to, its pictures loaded in delivery_art_load.c. Without
 * them, plain shapes. All upright.
 */
#include <math.h>
#include <string.h>

#include "pc/building_view.h"

#include "draw_prop_internal.h"
#include "mark_fade.h"

#define BASE_SIDE 48.0f /* world pixels of a mark's picture */
#define BREATH_STEPS 120 /* a second, from 1 to 1.1 of its size and back */
#define ROUND 24         /* sides of a plain ring */

const PC_COLOR _pc_stop_colors[PC_STOP_MARKS] = {
    [PC_STOP_MARK_BASE] = {0xD4, 0x24, 0x1C, 255},
    [PC_STOP_MARK_DOOR] = {0xFF, 0xB9, 0x30, 255},
    [PC_STOP_MARK_BEACH] = {0x00, 0x80, 0x8A, 255},
    [PC_STOP_MARK_PARK] = {0x3C, 0x8C, 0x28, 255},
};

PC_STOP_MARK _pc_get_order_mark(const PC_STOPS *stops, const PC_ORDER *order)
{
    return !order->beach                          ? PC_STOP_MARK_DOOR
           : pc_get_order_stop(stops, order)->park ? PC_STOP_MARK_PARK
                                                   : PC_STOP_MARK_BEACH;
}

/* A band between two radii about (x, y), in window pixels. */
static void draw_ring(PC_GRAPHICS *g, float x, float y, float inner,
                      float outer, PC_COLOR color)
{
    int i;

    for (i = 0; i < ROUND; i++) {
        const float a = (float)i / ROUND * 6.2831853f;
        const float b = (float)(i + 1) / ROUND * 6.2831853f;
        const PC_VERTEX v[4] = {
            {x + inner * cosf(a), y + inner * sinf(a), 0, 0, color},
            {x + outer * cosf(a), y + outer * sinf(a), 0, 0, color},
            {x + outer * cosf(b), y + outer * sinf(b), 0, 0, color},
            {x + inner * cosf(b), y + inner * sinf(b), 0, 0, color}};
        static const int indices[6] = {0, 1, 2, 0, 2, 3};

        pc_draw_geometry(g, NULL, v, 4, indices, 6);
    }
}

/* The mark's picture or plain rings, shown from 0 to 1 of itself. */
static void draw_shape(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                       PC_STOP_MARK kind, float x, float y, float size,
                       float shown)
{
    PC_TEXTURE *texture = scene->mark_art[kind];
    PC_COLOR color = {255, 255, 255, 255};

    if (texture == NULL) {
        color = _pc_stop_colors[kind];
        color.a = (uint8_t)(shown * 255.0f);
        draw_ring(g, x, y, 0.32f * size, 0.42f * size, color);
        draw_ring(g, x, y, 0.0f, 0.14f * size, color);
        return;
    }
    if (strcmp(pc_get_graphics_name(g), "software") != 0) {
        color.a = (uint8_t)(shown * 255.0f);
    } else if (shown <= 0.25f) {
        return;
    } else if (shown <= 0.75f && scene->mark_faded_art[kind] != NULL) {
        texture = scene->mark_faded_art[kind];
    }
    {
        const float half = 0.5f * size;
        const PC_VERTEX v[4] = {{x - half, y - half, 0, 0, color},
                                {x + half, y - half, 1, 0, color},
                                {x + half, y + half, 1, 1, color},
                                {x - half, y + half, 0, 1, color}};
        static const int indices[6] = {0, 1, 2, 0, 2, 3};

        pc_draw_geometry(g, texture, v, 4, indices, 6);
    }
}

/* at: a door's place, or the lane's in the van. */
static void draw_mark(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                      const _PC_SCOPE *scope, const float *at, float side,
                      PC_STOP_MARK kind, float shown, _PC_MARKS which)
{
    const bool door =
        kind == PC_STOP_MARK_BASE || pc_is_on_foot(&scene->world);
    /* On the sand it is lower, and seen from the eye. */
    const float low =
        kind == PC_STOP_MARK_BEACH
            ? pc_get_height_scale(
                  pc_get_height(&scene->world.heights, at[0], at[1]))
            : 1.0f;
    const float breath =
        1.05f - 0.05f * cosf((float)(scene->world.traffic.step % BREATH_STEPS) /
                             BREATH_STEPS * 6.2831853f);
    const float size = side * breath * scope->zoom * low;
    float x = at[0], y = at[1];

    if (shown <= 0.0f || door == (which == _PC_MARKS_GROUND) ||
        !_pc_is_in_sight(scope, at, side)) {
        return;
    }
    if (door && (which == _PC_MARKS_BEHIND) !=
                    (_pc_get_hidden_height(scene, at,
                                           _pc_get_eye(scope)->position) >
                     0.0f)) {
        return;
    }
    pc_transform_coordinates(&scope->view, &x, &y);
    if (low != 1.0f) {
        const float *eye = _pc_get_eye(scope)->position;
        float eye_x = eye[0], eye_y = eye[1];

        pc_transform_coordinates(&scope->view, &eye_x, &eye_y);
        x = eye_x + low * (x - eye_x);
        y = eye_y + low * (y - eye_y);
    }
    pc_set_graphics_view(g, NULL);
    draw_shape(g, scene, kind, x, y, size, shown);
    pc_set_graphics_view(g, &scope->view);
}

void _pc_draw_delivery_marks(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                             const _PC_SCOPE *scope, _PC_MARKS which)
{
    const PC_DELIVERY *d = &scene->world.delivery;
    const PC_STOPS *stops = &scene->world.stops;
    int i;

    /* The oven or the stack, then on a box of its own, marks the pizzeria. */
    if (d->state == PC_JOB_TO_BASE &&
        (d->oven_age < d->oven_steps ? scene->oven_art[0]
                                     : scene->stack_art) == NULL) {
        for (i = 0; i < stops->base_count; i++) {
            draw_mark(g, scene, scope, stops->bases[i].door, BASE_SIDE,
                      PC_STOP_MARK_BASE, 1.0f, which);
        }
    } else if (d->state == PC_JOB_DELIVERING) {
        for (i = 0; i < d->order_count; i++) {
            if (d->orders[i].open) {
                float side;
                const float *at = _pc_place_order_mark(&scene->world,
                                                       &d->orders[i], &side);

                draw_mark(g, scene, scope, at, side,
                          _pc_get_order_mark(stops, &d->orders[i]),
                          1.0f - (float)scene->mark_faded[i] / _PC_FADE_STEPS,
                          which);
            }
        }
    }
}
