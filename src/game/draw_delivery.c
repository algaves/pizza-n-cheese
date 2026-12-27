/*
 * The round's guide (DESIGN.md, "Delivery markers"): a mark on the ground at
 * each stop to go to, an arrow at the window's edge while the nearest is out of
 * sight, and the counts. Without its pictures, plain shapes. All upright.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "pc/system.h"

#include "drive_scene_internal.h"

#define BASE_SIDE 48.0f /* world pixels of a mark's picture */
#define ORDER_SIDE 32.0f
#define BREATH_STEPS 120 /* a second, from 1 to 1.1 of its size and back */
#define ARROW_SIDE 48.0f /* pixels of the 640 x 480 screen */
#define EDGE 40.0f       /* and from the window's edge to its middle */
#define ROUND 24         /* sides of a plain ring */
#define PX_PER_M 9.0f
#define STEPS_PER_S 120

static const PC_COLOR colors[PC_STOP_MARKS] = {
    [PC_STOP_MARK_BASE] = {0xD4, 0x24, 0x1C, 255},
    [PC_STOP_MARK_DOOR] = {0xFF, 0xB9, 0x30, 255},
};

bool _pc_load_delivery(PC_DRIVE_SCENE *scene, PC_GRAPHICS *g)
{
    static const PC_COLOR ink = {255, 255, 255, 255};
    static const PC_COLOR shadow = {0, 0, 0, 255};
    static const char *const marks[PC_STOP_MARKS] = {"icons/mark_base.png",
                                                "icons/mark_door.png"};
    char path[1024];
    bool broken = false;
    int i;

    for (i = 0; i < PC_STOP_MARKS; i++) {
        scene->mark_art[i] = _pc_load_picture(g, marks[i], 1, 1.0f, &broken);
    }
    scene->arrow_art = _pc_load_picture(g, "hud/arrow.png", 1, 1.0f, &broken);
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
    pc_destroy_texture(scene->arrow_art);
    scene->arrow_art = NULL;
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
                      PC_STOP_MARK kind)
{
    /* On foot it is the door that counts. */
    const float *at = kind == PC_STOP_MARK_BASE || pc_is_on_foot(&scene->world)
                          ? stop->door
                          : stop->at;
    const float side = kind == PC_STOP_MARK_BASE ? BASE_SIDE : ORDER_SIDE;
    const float breath =
        1.05f - 0.05f * cosf((float)(scene->world.traffic.step % BREATH_STEPS) /
                             BREATH_STEPS * 6.2831853f);
    const float size = side * breath * scope->zoom;
    float x = at[0], y = at[1];

    if (!_pc_is_in_sight(scope, at, side)) {
        return;
    }
    pc_transform_coordinates(&scope->view, &x, &y);
    pc_set_graphics_view(g, NULL);
    if (scene->mark_art[kind] != NULL) {
        const PC_SPRITE sprite = {scene->mark_art[kind], size, size};

        pc_draw_sprite(g, &sprite, x, y, 0.0f);
    } else {
        draw_ring(g, x, y, 0.32f * size, 0.42f * size, colors[kind]);
        draw_ring(g, x, y, 0.0f, 0.14f * size, colors[kind]);
    }
    pc_set_graphics_view(g, &scope->view);
}

void _pc_draw_delivery_marks(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                             const _PC_SCOPE *scope)
{
    const PC_DELIVERY *d = &scene->world.delivery;
    const PC_STOPS *stops = &scene->world.stops;
    int i;

    if (d->state == PC_JOB_TO_BASE) {
        for (i = 0; i < stops->base_count; i++) {
            draw_mark(g, scene, scope, &stops->bases[i], PC_STOP_MARK_BASE);
        }
    } else if (d->state == PC_JOB_DELIVERING) {
        for (i = 0; i < d->order_count; i++) {
            if (d->orders[i].open) {
                draw_mark(g, scene, scope,
                          &stops->addresses[d->orders[i].address],
                          PC_STOP_MARK_DOOR);
            }
        }
    }
}

static void draw_text(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene, float x,
                      float y, const char *text)
{
    if (scene->fonts[0] != NULL && scene->fonts[1] != NULL) {
        pc_draw_font_text(g, scene->fonts[1], (int)x + 2, (int)y + 2, text);
        pc_draw_font_text(g, scene->fonts[0], (int)x, (int)y, text);
    }
}

/* At the edge of the window, on the line from its middle to the target. */
static void draw_arrow(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                       const _PC_SCOPE *scope, const PC_VEC2 target)
{
    const float s = fminf(scope->width / 640.0f, scope->height / 480.0f);
    const float middle_x = scope->width / 2.0f;
    const float middle_y = scope->height / 2.0f;
    const PC_STOP_MARK kind = scene->world.delivery.state == PC_JOB_TO_BASE
                                  ? PC_STOP_MARK_BASE
                                  : PC_STOP_MARK_DOOR;
    float x = target[0], y = target[1];
    float dx, dy, k, angle;
    PC_VEC2 from;
    char text[16];

    pc_transform_coordinates(&scope->view, &x, &y);
    if (x >= 0.0f && y >= 0.0f && x < scope->width && y < scope->height) {
        return;
    }
    dx = x - middle_x;
    dy = y - middle_y;
    k = fminf((middle_x - EDGE * s) / fmaxf(fabsf(dx), 1e-3f),
              (middle_y - EDGE * s) / fmaxf(fabsf(dy), 1e-3f));
    x = middle_x + k * dx;
    y = middle_y + k * dy;
    angle = atan2f(dy, dx);
    if (scene->arrow_art != NULL) {
        const PC_SPRITE sprite = {scene->arrow_art, ARROW_SIDE * s,
                                  ARROW_SIDE * s};

        pc_draw_sprite(g, &sprite, x, y, angle);
    } else {
        const float r = 0.45f * ARROW_SIDE * s;
        const float c = cosf(angle), n = sinf(angle);
        const PC_VERTEX v[3] = {
            {x + r * c, y + r * n, 0, 0, colors[kind]},
            {x - r * c + 0.7f * r * n, y - r * n - 0.7f * r * c, 0, 0,
             colors[kind]},
            {x - r * c - 0.7f * r * n, y - r * n + 0.7f * r * c, 0, 0,
             colors[kind]}};

        pc_draw_geometry(g, NULL, v, 3, NULL, 0);
    }
    pc_get_player_place(&scene->world, from);
    snprintf(text, sizeof(text), "%.0f M",
             hypotf(target[0] - from[0], target[1] - from[1]) / PX_PER_M);
    draw_text(g, scene, x - (dx > 0.0f ? 64.0f : -20.0f) * s,
              y - (dy > 0.0f ? 40.0f : -20.0f) * s, text);
}

void _pc_draw_delivery_guide(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                             const _PC_SCOPE *scope)
{
    const PC_DELIVERY *d = &scene->world.delivery;
    const int order = pc_get_delivery_order(d);
    PC_VEC2 target;
    char text[64];

    if (d->state == PC_JOB_NONE) {
        return;
    }
    if (pc_get_delivery_target(&scene->world, target)) {
        draw_arrow(g, scene, scope, target);
    }
    snprintf(text, sizeof(text), "PIZZAS %d  MONEY %d", d->pizzas, d->money);
    /* Without the instrument's counter. */
    if (scene->instrument.scale <= 0.0f && d->state == PC_JOB_DELIVERING &&
        order >= 0) {
        const int left = (d->orders[order].left + STEPS_PER_S - 1) / STEPS_PER_S;
        const size_t used = strlen(text);

        snprintf(text + used, sizeof(text) - used, "  TIME %d:%02d", left / 60,
                 left % 60);
    }
    draw_text(g, scene, 12.0f, scope->height - 32.0f, text);
}
