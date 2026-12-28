/*
 * Where the decks' posts stand: in pairs along the wooden piers, and along each
 * rail of a bridge. Found once, at load. Sizes in pixels.
 */
#include <math.h>

#include "pc/bake.h"

#include "level_internal.h"
#include "relief_internal.h"

#define SPACING 44.0f
#define ROOM 20.0f  /* from a bridge's post to the wall that it lands on */
#define INSET 13.0f /* its place under the deck: out of sight from over it */
#define ANCHOR 8.0f /* of a rail on the land, as in level_bridges.c */
#define BEAM 16.0f  /* how deep the side of a deck is */
#define MIDDLE 12.0f /* a clear span's, */
#define END 30.0f    /* which is deeper where it rests on the land */

/* True if the sea goes on that far around a place. */
static bool is_in_sea(const PC_DRIVE_SCENE *scene, float x, float y,
                      float room)
{
    PC_SPOT spot;

    _pc_get_under(&spot, &scene->level, &scene->roads, x, y);
    return spot.shore < -room;
}

/* before: the index of the one that a beam joins it to, or -1. */
static void add_post(PC_DRIVE_SCENE *scene, const PC_VEC2 at,
                     const PC_VEC2 foot, int before, bool concrete)
{
    if (scene->post_count < PC_MAX_POSTS) {
        PC_POST *post = &scene->posts[scene->post_count++];

        post->at[0] = at[0];
        post->at[1] = at[1];
        post->foot[0] = foot[0];
        post->foot[1] = foot[1];
        post->before = before;
        post->concrete = concrete;
        post->depth = BEAM;
        post->stands = !concrete || is_in_sea(scene, foot[0], foot[1], ROOM);
    }
}

/* Pairs, one a side: the last of a side is two before. */
static void place_pier(PC_DRIVE_SCENE *scene, const PC_SHAPE_CURVE *c)
{
    const PC_ROAD_NETWORK *n = &scene->roads;
    float next = SPACING / 4.0f; /* along it, to the next pair */
    bool joined = false;
    int k;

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
            const int before = joined ? scene->post_count - 2 : -1;

            /* Both or neither, so that the pairs stay in step. */
            joined = is_in_sea(scene, x - ox, y + oy, _PC_POST_HALF) &&
                     is_in_sea(scene, x + ox, y - oy, _PC_POST_HALF);
            if (joined) {
                const PC_VEC2 left = {x - ox, y + oy}, right = {x + ox, y - oy};

                add_post(scene, left, left, before, false);
                add_post(scene, right, right, before < 0 ? -1 : before + 1,
                         false);
            }
            next += SPACING;
        }
    }
}

/*
 * One side of a bridge, as long as there is water at its foot. Where another
 * road joins it there is neither a rail nor a beam.
 */
static void place_side(PC_DRIVE_SCENE *scene, const PC_ROAD_PATH *path,
                       const PC_BRIDGE *bridge, int side)
{
    const float from = bridge->rails[side][0] + ANCHOR;
    const float length = bridge->rails[side][1] - ANCHOR - from;
    const float half = path->width / 2.0f + PC_RAIL_WIDTH - 1.0f;
    const int count = (int)ceilf(length / SPACING);
    int i, before = -1;

    for (i = 0; i <= count && length > 0.0f; i++) {
        const float along = from + length * (float)i / (float)count;
        const float way = side == 0 ? -1.0f : 1.0f;
        PC_ROAD_HIT road;
        PC_VEC2 at, foot;

        _pc_get_road_place(path, along, way * half, at);
        _pc_get_road_place(path, along, way * (half - INSET), foot);
        pc_find_road(&road, &scene->roads, at[0], at[1]);
        if (road.roads > 0) {
            before = -1;
            continue;
        }
        add_post(scene, at, foot, before, true);
        if (bridge->clear && scene->post_count > 0) { /* only its beam */
            const float off = 2.0f * (float)i / (float)count - 1.0f;
            PC_POST *post = &scene->posts[scene->post_count - 1];

            post->stands = false;
            post->depth = MIDDLE + (END - MIDDLE) * off * off;
        }
        before = scene->post_count - 1;
    }
}

void _pc_place_posts(PC_DRIVE_SCENE *scene)
{
    const PC_ROAD_NETWORK *n = &scene->roads;
    int i, k;

    scene->post_count = 0;
    for (i = 0; i < n->cover_count; i++) {
        const PC_SHAPE_CURVE *c = &n->covers[i];

        if (c->surface == PC_SURFACE_PLANKS && c->half > 0.0f) {
            place_pier(scene, c);
        }
    }
    for (i = 0; i < n->count; i++) {
        for (k = 0; k < n->paths[i].bridge_count; k++) {
            place_side(scene, &n->paths[i], &n->paths[i].bridges[k], 0);
            place_side(scene, &n->paths[i], &n->paths[i].bridges[k], 1);
        }
    }
}
