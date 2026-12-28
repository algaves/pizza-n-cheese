/*
 * The round's guide (DESIGN.md, "Delivery markers"): a mark on the ground at
 * each stop to go to, and the pictures and fonts that draw_guide.c uses too.
 * Without its pictures, plain shapes. All upright.
 */
#include <math.h>

#include "pc/building_view.h"
#include "pc/system.h"

#include "draw_prop_internal.h"

#define BASE_SIDE 48.0f /* world pixels of a mark's picture */
#define ORDER_SIDE 32.0f
#define THROW_SIDE 85.0f /* on the lane: its ring is the reach of a throw */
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

bool _pc_load_delivery(PC_DRIVE_SCENE *scene, PC_GRAPHICS *g)
{
    static const PC_COLOR ink = {255, 255, 255, 255};
    static const PC_COLOR shadow = {0, 0, 0, 255};
    static const char *const marks[PC_STOP_MARKS] = {
        "icons/mark_base.png", "icons/mark_door.png", "icons/mark_beach.png",
        "icons/mark_park.png"};
    char path[1024];
    bool broken = false;
    int i;

    for (i = 0; i < PC_STOP_MARKS; i++) {
        scene->mark_art[i] = _pc_load_picture(g, marks[i], 1, 1.0f, &broken);
    }
    scene->arrow_art = _pc_load_picture(g, "hud/arrow.png", 1, 1.0f, &broken);
    scene->symbol_art[PC_STOP_MARK_BASE] =
        _pc_load_picture(g, "hud/arrow_base.png", 2, 1.0f, &broken);
    scene->symbol_art[PC_STOP_MARK_DOOR] =
        _pc_load_picture(g, "hud/arrow_door.png", 2, 1.0f, &broken);
    scene->symbol_art[PC_STOP_MARK_BEACH] =
        _pc_load_picture(g, "hud/arrow_beach.png", 2, 1.0f, &broken);
    scene->symbol_art[PC_STOP_MARK_PARK] =
        _pc_load_picture(g, "hud/arrow_park.png", 2, 1.0f, &broken);
    scene->toss_art =
        _pc_load_picture(g, "effects/pizza_toss.png", 2, 1.0f, &broken);
    scene->count_art[0] =
        _pc_load_picture(g, "hud/count_pizza.png", 2, 1.0f, &broken);
    scene->count_art[1] =
        _pc_load_picture(g, "hud/count_money.png", 2, 1.0f, &broken);
    if (pc_get_asset_path(path, sizeof(path), "fonts/tactical_18")) {
        scene->fonts[0] = pc_load_font(g, path, ink);
        scene->fonts[1] = pc_load_font(g, path, shadow);
    }
    return !broken;
}

void _pc_unload_delivery(PC_DRIVE_SCENE *scene)
{
    int i;

    for (i = 0; i < PC_STOP_MARKS; i++) {
        pc_destroy_texture(scene->mark_art[i]);
        scene->mark_art[i] = NULL;
    }
    pc_destroy_texture(scene->toss_art);
    scene->toss_art = NULL;
    pc_destroy_texture(scene->arrow_art);
    scene->arrow_art = NULL;
    for (i = 0; i < PC_STOP_MARKS; i++) {
        pc_destroy_texture(scene->symbol_art[i]);
        scene->symbol_art[i] = NULL;
    }
    for (i = 0; i < 2; i++) {
        pc_destroy_texture(scene->count_art[i]);
        scene->count_art[i] = NULL;
    }
    for (i = 0; i < 2; i++) {
        pc_destroy_font(scene->fonts[i]);
        scene->fonts[i] = NULL;
    }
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

static void draw_mark(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                      const _PC_SCOPE *scope, const PC_STOP *stop,
                      PC_STOP_MARK kind, _PC_MARKS which)
{
    /* On foot it is the door, or the place on the sand, that counts. */
    const bool door =
        kind == PC_STOP_MARK_BASE || pc_is_on_foot(&scene->world.players[0]);
    const float *at = door ? stop->door : stop->at;
    /* On the sand it is lower, and seen from the eye. */
    const float low =
        kind == PC_STOP_MARK_BEACH
            ? pc_get_height_scale(
                  pc_get_height(&scene->world.heights, at[0], at[1]))
            : 1.0f;
    const float side = kind == PC_STOP_MARK_BASE ? BASE_SIDE
                       : door                     ? ORDER_SIDE
                                                  : THROW_SIDE;
    const float breath =
        1.05f - 0.05f * cosf((float)(scene->world.traffic.step % BREATH_STEPS) /
                             BREATH_STEPS * 6.2831853f);
    const float size = side * breath * scope->zoom * low;
    float x = at[0], y = at[1];

    if (door == (which == _PC_MARKS_GROUND) ||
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
    if (scene->mark_art[kind] != NULL) {
        const PC_SPRITE sprite = {scene->mark_art[kind], size, size};

        pc_draw_sprite(g, &sprite, x, y, 0.0f);
    } else {
        draw_ring(g, x, y, 0.32f * size, 0.42f * size, _pc_stop_colors[kind]);
        draw_ring(g, x, y, 0.0f, 0.14f * size, _pc_stop_colors[kind]);
    }
    pc_set_graphics_view(g, &scope->view);
}

void _pc_draw_delivery_marks(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                             const _PC_SCOPE *scope, _PC_MARKS which)
{
    const PC_DELIVERY *d = &scene->world.players[0].delivery;
    const PC_STOPS *stops = &scene->world.stops;
    int i;

    /* The oven or the stack, then on a box of its own, marks the pizzeria. */
    if (d->state == PC_JOB_TO_BASE &&
        (d->oven_age < d->oven_steps ? scene->oven_art[0]
                                     : scene->stack_art) == NULL) {
        for (i = 0; i < stops->base_count; i++) {
            draw_mark(g, scene, scope, &stops->bases[i], PC_STOP_MARK_BASE,
                      which);
        }
    } else if (d->state == PC_JOB_DELIVERING) {
        for (i = 0; i < d->order_count; i++) {
            if (d->orders[i].open) {
                draw_mark(g, scene, scope,
                          pc_get_order_stop(stops, &d->orders[i]),
                          _pc_get_order_mark(stops, &d->orders[i]),
                          which);
            }
        }
    }
}
