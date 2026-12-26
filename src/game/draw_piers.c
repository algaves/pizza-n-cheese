/*
 * What holds the wooden piers up: round posts down to the water along their
 * sides, the beam under each side of the deck, and the posts' heads over it.
 * All of it is seen from the eye, as the walls are.
 */
#include <math.h>

#include "pc/bake.h"
#include "pc/building_view.h"

#include "level_internal.h"
#include "relief_internal.h"

#define SPACING 44.0f
#define POST 6.0f   /* half its width */
#define BEAM 16.0f  /* how deep the side of the deck is */
#define HEAD 7.0f   /* how high a post stands over it */
#define SIDES 12

/* A place for a post if it stands in the sea. */
static bool is_in_sea(const PC_DRIVE_SCENE *scene, float x, float y)
{
    PC_SPOT spot;

    _pc_get_under(&spot, &scene->level, &scene->roads, x, y);
    return spot.shore < -POST;
}

static void add_post(PC_DRIVE_SCENE *scene, float x, float y)
{
    if (scene->post_count < PC_MAX_POSTS) {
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

                const float ox = (b->y - a->y) * across;
                const float oy = (b->x - a->x) * across;

                /* Both or neither, so that the pairs stay in step. */
                if (is_in_sea(scene, x - ox, y + oy) &&
                    is_in_sea(scene, x + ox, y - oy)) {
                    add_post(scene, x - ox, y + oy);
                    add_post(scene, x + ox, y - oy);
                }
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

static void draw_quad(PC_GRAPHICS *g, float p[4][2], PC_COLOR from,
                      PC_COLOR to)
{
    static const int indices[6] = {0, 1, 2, 0, 2, 3};
    const PC_VERTEX v[4] = {{p[0][0], p[0][1], 0.0f, 0.0f, from},
                            {p[1][0], p[1][1], 0.0f, 0.0f, from},
                            {p[2][0], p[2][1], 0.0f, 0.0f, to},
                            {p[3][0], p[3][1], 0.0f, 0.0f, to}};

    pc_draw_geometry(g, NULL, v, 4, indices, 6);
}

/* As wide as a post, from one point to another. */
static void draw_strip(PC_GRAPHICS *g, const float from[2], const float to[2],
                       float half, PC_COLOR a, PC_COLOR b)
{
    const float dx = to[0] - from[0], dy = to[1] - from[1];
    const float length = hypotf(dx, dy);
    float x, y;

    if (length < 0.1f) {
        return;
    }
    x = -dy / length * half;
    y = dx / length * half;
    {
        float p[4][2] = {{from[0] + x, from[1] + y},
                               {from[0] - x, from[1] - y},
                               {to[0] - x, to[1] - y},
                               {to[0] + x, to[1] + y}};

        draw_quad(g, p, a, b);
    }
}

/* Where a point at a height shows, seen from the eye. */
static void project(float out[2], const float at[2], const float eye[2],
                    float height)
{
    const float k = pc_get_height_scale(height);

    out[0] = eye[0] + (at[0] - eye[0]) * k;
    out[1] = eye[1] + (at[1] - eye[1]) * k;
}

/*
 * The side of the deck between two posts. Both sides are drawn: the deck,
 * drawn after, hides the one that faces away.
 */
static void draw_beam(PC_GRAPHICS *g, const float a[2], const float b[2],
                      const float eye[2])
{
    static const PC_COLOR top = {134, 94, 60, 255}, foot = {70, 49, 34, 255};
    float p[4][2];

    p[0][0] = a[0], p[0][1] = a[1];
    p[1][0] = b[0], p[1][1] = b[1];
    project(p[2], b, eye, -BEAM);
    project(p[3], a, eye, -BEAM);
    draw_quad(g, p, top, foot);
}

/*
 * Under the decks: each post's shadow, foam and side, and the beams. Over
 * them: the heads.
 */
void _pc_draw_posts(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene, float cx,
                    float cy, float radius, const float eye[2], bool heads)
{
    static const PC_COLOR shade = {0, 0, 0, 90}, gone = {0, 0, 0, 0},
                          foam = {220, 245, 245, 130},
                          wet = {56, 40, 30, 255}, dry = {112, 78, 50, 255},
                          rim = {74, 50, 32, 255}, top = {170, 126, 82, 255};
    const float drop = scene->world.heights.drop;
    const float sunk = pc_get_height_scale(-drop);
    const float reach = radius + 4.0f * drop;
    int i;

    if (heads) {
        for (i = 0; i < scene->post_count; i++) {
            const float *post = scene->posts[i];
            float head[2];

            if (hypotf(post[0] - cx, post[1] - cy) > reach) {
                continue;
            }
            project(head, post, eye, HEAD);
            draw_strip(g, post, head, POST, rim, dry);
            draw_disc(g, head[0], head[1], POST, rim);
            draw_disc(g, head[0] - 0.8f, head[1] - 0.8f, POST - 2.0f, top);
        }
        return;
    }
    /* On the water */
    for (i = 0; i < scene->post_count; i++) {
        const float *post = scene->posts[i];
        float foot[2], end[2];

        if (hypotf(post[0] - cx, post[1] - cy) > reach) {
            continue;
        }
        project(foot, post, eye, -drop);
        end[0] = foot[0] + 14.0f;
        end[1] = foot[1] + 14.0f;
        draw_disc(g, foot[0], foot[1], (POST + 3.5f) * sunk, foam);
        draw_strip(g, foot, end, POST * sunk, shade, gone);
    }
    /* Posts come in pairs, one a side: the next of a side is two on. */
    for (i = 0; i + 2 < scene->post_count; i++) {
        const float *a = scene->posts[i], *b = scene->posts[i + 2];

        if (hypotf(a[0] - cx, a[1] - cy) <= reach &&
            hypotf(b[0] - a[0], b[1] - a[1]) < 1.25f * SPACING) {
            draw_beam(g, a, b, eye);
        }
    }
    /* In front of the beams */
    for (i = 0; i < scene->post_count; i++) {
        const float *post = scene->posts[i];
        float foot[2];

        if (hypotf(post[0] - cx, post[1] - cy) > reach) {
            continue;
        }
        project(foot, post, eye, -drop);
        draw_strip(g, post, foot, POST * sunk, dry, wet);
        draw_disc(g, foot[0], foot[1], POST * sunk, wet);
    }
}
