/*
 * Over everything (DESIGN.md, "Delivery markers"): an arrow at the window's
 * edge while the stop that the guide leads to is out of sight, with its symbol
 * and the distance, and above the instrument the pizzas aboard and the money,
 * and over those the pizzas delivered.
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
#define DELIVERED_UP 22.0f /* the line over the counts, this much higher, */
#define PIZZAS_IN 150.0f /* and each picture's from its right one */
#define MONEY_IN 80.0f
#define TEXT_HALF 9.0f /* of the font's height */
#define PX_PER_M 9.0f
#define STEPS_PER_S 120

/* Of the 640 x 480 screen, as the instrument. */
static float get_scale(const _PC_SCOPE *scope)
{
    return fminf(scope->width / 640.0f, scope->height / 480.0f);
}

void _pc_draw_guide_text(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene, float x,
                         float y, float s, const char *text)
{
    if (scene->fonts[0] != NULL && scene->fonts[1] != NULL) {
        pc_draw_scaled_font_text(g, scene->fonts[1], x + 2.0f * s,
                                 y + 2.0f * s, s, text);
        pc_draw_scaled_font_text(g, scene->fonts[0], x, y, s, text);
    }
}

/* Beside the arrow, toward the middle; above it if that is taken. */
static void draw_distance(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                          const _PC_SCOPE *scope, float x, float y, float dx,
                          float dy, bool moved, const char *text)
{
    const float s = get_scale(scope);
    const float width = scene->fonts[0] != NULL
                            ? pc_get_font_width(scene->fonts[0], text) * s
                            : 0.0f;
    float left = x - (dx > 0.0f ? 64.0f : -20.0f) * s;
    float top = y - (dy > 0.0f ? 40.0f : -20.0f) * s;

    if (moved || _pc_clear_text(scene, scope, s, left, top, width,
                                2.0f * TEXT_HALF * s) != left) {
        top = y - 44.0f * s;
        left = _pc_clear_text(scene, scope, s, x - width / 2.0f, top, width,
                              2.0f * TEXT_HALF * s);
    }
    _pc_draw_guide_text(g, scene, left, top, s, text);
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
    const PC_PLAYER *p = &scene->world.players[0];
    const float s = get_scale(scope);
    const float middle_x = scope->width / 2.0f;
    const float middle_y = scope->height / 2.0f;
    const PC_DELIVERY *job = &p->delivery;
    const int order = pc_get_delivery_order(job);
    const PC_STOP_MARK kind =
        job->state == PC_JOB_TO_BASE ? PC_STOP_MARK_BASE
        : order < 0 ? PC_STOP_MARK_DOOR
                    : _pc_get_order_mark(&scene->world.stops,
                                         &job->orders[order]);
    float x = target[0], y = target[1];
    float dx, dy, k, edge, angle;
    PC_VEC2 from;
    char text[16];

    pc_transform_coordinates(&scope->view, &x, &y);
    if (x >= 0.0f && y >= 0.0f && x < scope->width && y < scope->height) {
        return;
    }
    dx = x - middle_x;
    dy = y - middle_y;
    edge = fminf((middle_x - EDGE * s) / fmaxf(fabsf(dx), 1e-3f),
                 (middle_y - EDGE * s) / fmaxf(fabsf(dy), 1e-3f));
    k = _pc_clear_ray(scene, scope, s, dx, dy, edge, ARROW_SIDE / 2.0f * s);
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
    pc_get_player_place(p, from);
    snprintf(text, sizeof(text), "%.0f M",
             hypotf(target[0] - from[0], target[1] - from[1]) / PX_PER_M);
    draw_distance(g, scene, scope, x, y, dx, dy, k < edge, text);
}

/* A count: its picture, or its word, and the number to the picture's right. */
static void draw_count(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                       const _PC_SCOPE *scope, int which, float in,
                       const char *number)
{
    const float s = get_scale(scope);
    const float x = scope->width - in * s;
    const float y = scope->height - COUNT_UP * s;

    draw_picture(g, scene->count_art[which], x, y, COUNT_SIDE * s, 0.0f);
    if (scene->count_art[which] == NULL) {
        _pc_draw_guide_text(g, scene, x - 24.0f * s, y - (TEXT_HALF + 20.0f) * s, s,
                  which == 0 ? "PIZZAS" : "MONEY");
    }
    _pc_draw_guide_text(g, scene, x + (COUNT_SIDE / 2.0f + 3.0f) * s,
              y - TEXT_HALF * s, s, number);
}

void _pc_draw_delivery_guide(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                             const _PC_SCOPE *scope)
{
    const PC_WORLD *w = &scene->world;
    const PC_PLAYER *p = &w->players[0];
    const PC_DELIVERY *d = &p->delivery;
    const int order = pc_get_delivery_order(d);
    PC_VEC2 target;
    char text[32];

    if (d->state == PC_JOB_NONE) {
        return;
    }
    if (pc_get_delivery_target(w, p, target)) {
        draw_arrow(g, scene, scope, target);
    }
    snprintf(text, sizeof(text), "%d/%d", d->pizzas,
             pc_get_van((PC_FLEET_KIND)p->car_damage.kind)->pizzas);
    draw_count(g, scene, scope, 0, PIZZAS_IN, text);
    snprintf(text, sizeof(text), "%d", d->money);
    draw_count(g, scene, scope, 1, MONEY_IN, text);
    if (d->delivered > 0) {
        const float s = get_scale(scope);

        snprintf(text, sizeof(text), "DELIVERED %d", d->delivered);
        _pc_draw_guide_text(
            g, scene, scope->width - (PIZZAS_IN + COUNT_SIDE / 2.0f) * s,
            scope->height - (COUNT_UP + DELIVERED_UP + TEXT_HALF) * s, s, text);
    }
    /* Without the instrument's counter. */
    if (scene->instrument.scale <= 0.0f && d->state == PC_JOB_DELIVERING &&
        order >= 0) {
        const int left = (d->orders[order].left + STEPS_PER_S - 1) / STEPS_PER_S;

        snprintf(text, sizeof(text), "TIME %d:%02d", left / 60, left % 60);
        const float s = get_scale(scope);

        _pc_draw_guide_text(g, scene, 12.0f * s, scope->height - 32.0f * s, s, text);
    }
}
