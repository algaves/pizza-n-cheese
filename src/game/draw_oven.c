/*
 * What a pizzeria shows at its door (DESIGN.md, "The pizza and the oven"): the
 * oven while the batch cooks, then, to one with no pizzas, the stack of boxes,
 * turning. Upright, rectangle copies, but the stack's shadow, which lies on the
 * ground; no shadows on the CPU renderer.
 */
#include <math.h>
#include <string.h>

#include "drive_scene_internal.h"

#define SIDE 32.0f /* world pixels of a picture, */
#define SHADOW_SIDE 64.0f
#define LAMP_SIDE 8.0f
#define LAMP_AWAY 8.4f /* and of a lamp from the oven's middle */
#define LAMPS 12
#define FIRE_STEPS 30 /* the oven's two pictures change */
#define TURN_STEPS 6  /* for each of the shadow's 16 cells, */
#define TURN_CELL 5.625f /* that are these degrees apart; the stack's too */
#define SIGHT_CELL 22.5f /* a row of the stack's sheet: the camera's turn */
#define BOB_STEPS 240
#define BOB 1.5f

bool _pc_load_oven(PC_DRIVE_SCENE *scene, PC_GRAPHICS *g)
{
    const bool software = strcmp(pc_get_graphics_name(g), "software") == 0;
    bool broken = false;

    scene->stack_art =
        _pc_load_picture(g, "icons/item_pizza.png", 2, 1.0f, &broken);
    scene->oven_art[0] =
        _pc_load_picture(g, "icons/item_oven.png", 2, 1.0f, &broken);
    scene->oven_art[1] =
        _pc_load_picture(g, "icons/item_oven_lit.png", 2, 1.0f, &broken);
    scene->lamp_art =
        _pc_load_picture(g, "icons/item_oven_lamp.png", 2, 1.0f, &broken);
    if (!software) {
        scene->stack_shadow = _pc_load_picture(
            g, "icons/item_pizza_shadow.png", 1, 1.0f, &broken);
        scene->oven_shadow = _pc_load_picture(g, "icons/item_oven_shadow.png",
                                              1, 1.0f, &broken);
    }
    return !broken;
}

void _pc_unload_oven(PC_DRIVE_SCENE *scene)
{
    PC_TEXTURE **const all[] = {&scene->stack_art,   &scene->stack_shadow,
                                &scene->oven_art[0], &scene->oven_art[1],
                                &scene->oven_shadow, &scene->lamp_art};
    int i;

    for (i = 0; i < (int)(sizeof(all) / sizeof(all[0])); i++) {
        pc_destroy_texture(*all[i]);
        *all[i] = NULL;
    }
}

/* Cell `cell` of an n x n sheet, side window pixels about (x, y). */
static void copy(PC_GRAPHICS *g, const PC_TEXTURE *texture, int n, int cell,
                 float x, float y, float side)
{
    const float u = (float)(cell % n) / n, v = (float)(cell / n) / n;

    if (texture != NULL) {
        pc_copy_texture_part(g, texture, u, v, u + 1.0f / n, v + 1.0f / n,
                             x - side / 2.0f, y - side / 2.0f,
                             x + side / 2.0f, y + side / 2.0f);
    }
}

static void draw_oven(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene, float x,
                      float y, float zoom)
{
    const PC_DELIVERY *d = &scene->world.players[0].delivery;
    const int fire = (int)(scene->world.traffic.step / FIRE_STEPS % 2);
    const int lit = LAMPS * d->oven_age / d->oven_steps;
    int i;

    copy(g, scene->oven_shadow, 1, 0, x, y, SHADOW_SIDE * zoom);
    copy(g, scene->oven_art[fire], 1, 0, x, y, SIDE * zoom);
    for (i = 0; scene->oven_art[fire] != NULL && i < lit; i++) {
        const float a = (float)i / LAMPS * 6.2831853f;

        copy(g, scene->lamp_art, 1, 0, x + LAMP_AWAY * zoom * sinf(a),
             y - LAMP_AWAY * zoom * cosf(a), LAMP_SIDE * zoom);
    }
}

/* Flat on the ground, turned with the world; in the world's view. */
static void draw_stack_shadow(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                              const float *at)
{
    static const PC_COLOR white = {255, 255, 255, 255};
    static const int indices[6] = {0, 1, 2, 0, 2, 3};
    const int cell = (int)(scene->world.traffic.step / TURN_STEPS % 16);
    const float u = (float)(cell % 4) / 4.0f, v = (float)(cell / 4) / 4.0f;
    const float h = SHADOW_SIDE / 2.0f;
    const PC_VERTEX corners[4] = {
        {at[0] - h, at[1] - h, u, v, white},
        {at[0] + h, at[1] - h, u + 0.25f, v, white},
        {at[0] + h, at[1] + h, u + 0.25f, v + 0.25f, white},
        {at[0] - h, at[1] + h, u, v + 0.25f, white}};

    if (scene->stack_shadow != NULL) {
        pc_draw_geometry(g, scene->stack_shadow, corners, 4, indices, 6);
    }
}

/* t: degrees that the camera has turned the world, clockwise on the screen. */
static void draw_stack(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene, float x,
                       float y, float zoom, float t)
{
    const uint32_t step = scene->world.traffic.step;
    const float spin = (float)(step / TURN_STEPS % 16) * TURN_CELL;
    const int column = (int)lroundf((spin + t) / TURN_CELL) & 15;
    const int row = (int)lroundf(t / SIGHT_CELL) & 15;
    const float up =
        BOB * zoom * sinf((float)(step % BOB_STEPS) / BOB_STEPS * 6.2831853f);

    copy(g, scene->stack_art, 16, row * 16 + column, x, y - up, SIDE * zoom);
}

void _pc_draw_ovens(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                    const _PC_SCOPE *scope)
{
    const PC_DELIVERY *d = &scene->world.players[0].delivery;
    const bool cooks = d->oven_age < d->oven_steps;
    const float turn =
        atan2f(scope->view.b, scope->view.a) * 57.295779f;
    int i;

    if (d->state == PC_JOB_NONE || (!cooks && d->state != PC_JOB_TO_BASE)) {
        return;
    }
    for (i = 0; i < scene->world.stops.base_count; i++) {
        const float *at = scene->world.stops.bases[i].door;
        float x = at[0], y = at[1];

        if (!_pc_is_in_sight(scope, at, SHADOW_SIDE * 0.7072f)) {
            continue;
        }
        if (!cooks) {
            draw_stack_shadow(g, scene, at);
        }
        pc_transform_coordinates(&scope->view, &x, &y);
        pc_set_graphics_view(g, NULL);
        if (cooks) {
            draw_oven(g, scene, x, y, scope->zoom);
        } else {
            draw_stack(g, scene, x, y, scope->zoom, turn);
        }
        pc_set_graphics_view(g, &scope->view);
    }
}
