/*
 * Over everything (DESIGN.md, "Delivery markers"): an arrow at the window's
 * edge while the stop that the guide leads to is out of sight, with its symbol
 * and the distance, and above the instrument the pizzas aboard and the money.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "pc/van.h"

#include "drive_scene_internal.h"

#define ARROW_SIDE 48.0f /* pixels of the 640 x 480 screen */
#define EDGE 40.0f       /* and from the window's edge to its middle */
#define COUNT_SIDE 24.0f
#define COUNT_UP 188.0f /* a count's middle from the window's lower edge, */
#define PIZZAS_IN 150.0f /* and each picture's from its right one */
#define MONEY_IN 80.0f
#define TEXT_HALF 9    /* of the font's height */
#define PX_PER_M 9.0f
#define STEPS_PER_S 120

static void draw_text(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene, float x,
                      float y, const char *text)
{
    if (scene->fonts[0] != NULL && scene->fonts[1] != NULL) {
        pc_draw_font_text(g, scene->fonts[1], (int)x + 2, (int)y + 2, text);
        pc_draw_font_text(g, scene->fonts[0], (int)x, (int)y, text);
    }
}

static void draw_picture(PC_GRAPHICS *g, const PC_TEXTURE *texture, float x,
                         float y, float side, float angle)
{
    const PC_SPRITE sprite = {texture, side, side};

    if (texture != NULL) {
        pc_draw_sprite(g, &sprite, x, y, angle);
    }
}

/* At the edge of the window, on the line from its middle to the target. */
static void draw_arrow(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                       const _PC_SCOPE *scope, const PC_VEC2 target)
{
    const float s = fminf(scope->width / 640.0f, scope->height / 480.0f);
    const float middle_x = scope->width / 2.0f;
    const float middle_y = scope->height / 2.0f;
    const PC_DELIVERY *job = &scene->world.delivery;
    const int order = pc_get_delivery_order(job);
    const PC_STOP_MARK kind = job->state == PC_JOB_TO_BASE ? PC_STOP_MARK_BASE
                              : order >= 0 && job->orders[order].beach
                                  ? PC_STOP_MARK_BEACH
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
        draw_picture(g, scene->arrow_art, x, y, ARROW_SIDE * s, angle);
    } else {
        const PC_COLOR color = _pc_stop_colors[kind];
        const float r = 0.45f * ARROW_SIDE * s;
        const float c = cosf(angle), n = sinf(angle);
        const PC_VERTEX v[3] = {
            {x + r * c, y + r * n, 0, 0, color},
            {x - r * c + 0.7f * r * n, y - r * n - 0.7f * r * c, 0, 0, color},
            {x - r * c - 0.7f * r * n, y - r * n + 0.7f * r * c, 0, 0, color}};

        pc_draw_geometry(g, NULL, v, 3, NULL, 0);
    }
    draw_picture(g, scene->symbol_art[kind], x, y, ARROW_SIDE * s, 0.0f);
    pc_get_player_place(&scene->world, from);
    snprintf(text, sizeof(text), "%.0f M",
             hypotf(target[0] - from[0], target[1] - from[1]) / PX_PER_M);
    draw_text(g, scene, x - (dx > 0.0f ? 64.0f : -20.0f) * s,
              y - (dy > 0.0f ? 40.0f : -20.0f) * s, text);
}

/* A count: its picture, or its word, and the number to the picture's right. */
static void draw_count(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                       const _PC_SCOPE *scope, int which, float in,
                       const char *number)
{
    const float s = fminf(scope->width / 640.0f, scope->height / 480.0f);
    const float x = scope->width - in * s;
    const float y = scope->height - COUNT_UP * s;

    draw_picture(g, scene->count_art[which], x, y, COUNT_SIDE * s, 0.0f);
    if (scene->count_art[which] == NULL) {
        draw_text(g, scene, x - 24.0f * s, y - TEXT_HALF - 20.0f,
                  which == 0 ? "PIZZAS" : "MONEY");
    }
    draw_text(g, scene, x + (COUNT_SIDE / 2.0f + 3.0f) * s, y - TEXT_HALF,
              number);
}

void _pc_draw_delivery_guide(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                             const _PC_SCOPE *scope)
{
    const PC_WORLD *w = &scene->world;
    const PC_DELIVERY *d = &w->delivery;
    const int order = pc_get_delivery_order(d);
    PC_VEC2 target;
    char text[32];

    if (d->state == PC_JOB_NONE) {
        return;
    }
    if (pc_get_delivery_target(w, target)) {
        draw_arrow(g, scene, scope, target);
    }
    snprintf(text, sizeof(text), "%d/%d", d->pizzas,
             pc_get_van((PC_FLEET_KIND)w->car_damage.kind)->pizzas);
    draw_count(g, scene, scope, 0, PIZZAS_IN, text);
    snprintf(text, sizeof(text), "%d", d->money);
    draw_count(g, scene, scope, 1, MONEY_IN, text);
    /* Without the instrument's counter. */
    if (scene->instrument.scale <= 0.0f && d->state == PC_JOB_DELIVERING &&
        order >= 0) {
        const int left = (d->orders[order].left + STEPS_PER_S - 1) / STEPS_PER_S;

        snprintf(text, sizeof(text), "TIME %d:%02d", left / 60, left % 60);
        draw_text(g, scene, 12.0f, scope->height - 32.0f, text);
    }
}
