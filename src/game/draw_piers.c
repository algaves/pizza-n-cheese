/*
 * What holds the wooden piers up: round posts down to the water along their
 * sides, each with its foam and its shadow, so that a deck does not float.
 */
#include <math.h>

#include "pc/bake.h"

#include "level_internal.h"
#include "relief_internal.h"

#define SPACING 44.0f
#define POST 6.0f  /* half its width */
#define LEAN 9.0f  /* how far each way its foot shows past the deck */
#define SIDES 12

/* A place for a post if it stands in the sea. */
static void add_post(PC_DRIVE_SCENE *scene, float x, float y)
{
    PC_SPOT spot;

    _pc_get_under(&spot, &scene->level, &scene->roads, x, y);
    if (spot.shore < -POST && scene->post_count < PC_MAX_POSTS) {
        scene->posts[scene->post_count][0] = x;
        scene->posts[scene->post_count][1] = y;
        scene->post_count++;
    }
}

void _pc_place_posts(PC_DRIVE_SCENE *scene)
{
    const PC_ROAD_NETWORK *n = &scene->roads;
    int i, k;

    scene->post_count = 0;
    for (i = 0; i < n->cover_count; i++) {
        const PC_SHAPE_CURVE *c = &n->covers[i];
        float next = SPACING / 4.0f; /* along it, to the next pair */

        if (c->surface != PC_SURFACE_PLANKS || c->half <= 0.0f) {
            continue;
        }
        for (k = c->first; k + 1 < c->first + c->count; k++) {
            const PC_ROAD_SAMPLE *a = &n->samples[k], *b = a + 1;
            const float length = hypotf(b->x - a->x, b->y - a->y);

            while (length > 0.0f && next <= b->distance) {
                const float t = fmaxf(next - a->distance, 0.0f) / length;
                const float x = a->x + (b->x - a->x) * t;
                const float y = a->y + (b->y - a->y) * t;
                const float across = (c->half - 1.0f) / length;

                add_post(scene, x - (b->y - a->y) * across,
                         y + (b->x - a->x) * across);
                add_post(scene, x + (b->y - a->y) * across,
                         y - (b->x - a->x) * across);
                next += SPACING;
            }
        }
    }
}

static void draw_disc(PC_GRAPHICS *g, float x, float y, float radius,
                      PC_COLOR color)
{
    PC_VERTEX v[SIDES];
    int indices[(SIDES - 2) * 3], i;

    for (i = 0; i < SIDES; i++) {
        const float turn = i * 6.2831853f / SIDES;

        v[i] = (PC_VERTEX){x + radius * cosf(turn), y + radius * sinf(turn),
                           0.0f, 0.0f, color};
    }
    for (i = 0; i < SIDES - 2; i++) {
        indices[3 * i] = 0;
        indices[3 * i + 1] = i + 1;
        indices[3 * i + 2] = i + 2;
    }
    pc_draw_geometry(g, NULL, v, SIDES, indices, (SIDES - 2) * 3);
}

/* A strip as wide as a post, going south east as the light does. */
static void draw_strip(PC_GRAPHICS *g, float x, float y, float length,
                       PC_COLOR from, PC_COLOR to)
{
    static const int indices[6] = {0, 1, 2, 0, 2, 3};
    const float w = POST * 0.7071f;
    const PC_VERTEX v[4] = {
        {x + w, y - w, 0.0f, 0.0f, from},
        {x + w + length, y - w + length, 0.0f, 0.0f, to},
        {x - w + length, y + w + length, 0.0f, 0.0f, to},
        {x - w, y + w, 0.0f, 0.0f, from}};

    pc_draw_geometry(g, NULL, v, 4, indices, 6);
}

/* Under the decks: each post's shadow, foam and side. Over them: its head. */
void _pc_draw_posts(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene, float cx,
                    float cy, float radius, bool heads)
{
    static const PC_COLOR shade = {0, 0, 0, 90}, gone = {0, 0, 0, 0},
                          foam = {220, 245, 245, 130},
                          wet = {56, 40, 30, 255}, dry = {112, 78, 50, 255},
                          rim = {74, 50, 32, 255}, top = {170, 126, 82, 255};
    int i;

    for (i = 0; i < scene->post_count; i++) {
        const float x = scene->posts[i][0], y = scene->posts[i][1];

        if (hypotf(x - cx, y - cy) > radius + 3.0f * LEAN) {
            continue;
        }
        if (heads) {
            draw_disc(g, x, y, POST, rim);
            draw_disc(g, x - 0.8f, y - 0.8f, POST - 2.0f, top);
            continue;
        }
        draw_disc(g, x + LEAN, y + LEAN, POST + 3.5f, foam);
        draw_strip(g, x + LEAN, y + LEAN, 14.0f, shade, gone);
        draw_strip(g, x, y, LEAN, dry, wet);
        draw_disc(g, x + LEAN, y + LEAN, POST, wet);
    }
}
