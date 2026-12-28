/*
 * A crate as a solid, turned as its body is: its top and the sides that face
 * the eye, from props/crate.png or heavy_crate.png, which has them once for
 * each of 16 lights (DESIGN.md "Crates and cones").
 */
#include <math.h>
#include <stddef.h>

#include "draw_solid_internal.h"

#define LIGHTS 16
#define COLUMNS 8 /* of blocks in a picture */
#define TEXELS 3.0f     /* in a px */
#define UPRIGHT 1.5f    /* up the sides, which are seen aslant */

const _PC_CRATE *_pc_get_crate(int body)
{
    static const _PC_CRATE crates[2] = {{16.0f, 26.0f}, {28.0f, 36.0f}};

    if (body == PC_WORLD_CRATE) {
        return &crates[0];
    }
    return body == PC_WORLD_HEAVY_CRATE ? &crates[1] : NULL;
}

static float mix(float a, float b, float t)
{
    return a + (b - a) * t;
}

/* The point at (s, t) of a face, from its corners, clockwise from top left. */
static _PC_CORNER get_point(const _PC_CORNER c[4], float s, float t)
{
#define AT(m) mix(mix(c[0].m, c[1].m, s), mix(c[3].m, c[2].m, s), t)
    return (_PC_CORNER){AT(x), AT(y), AT(up), AT(u), AT(v)};
#undef AT
}

/*
 * In parts x parts: SDL's software renderer draws nothing of a face that is
 * too large on the screen for its picture's size (texture.h).
 */
static void add_face(_PC_FACES *f, const _PC_CORNER c[4], int parts,
                     float du, float dv)
{
    int i, j;

    for (i = 0; i < parts; i++) {
        for (j = 0; j < parts; j++) {
            const float s = (float)i / parts, t = (float)j / parts;
            const float s1 = (float)(i + 1) / parts;
            const float t1 = (float)(j + 1) / parts;
            const _PC_CORNER part[4] = {
                get_point(c, s, t), get_point(c, s1, t),
                get_point(c, s1, t1), get_point(c, s, t1)};

            _pc_add_face(f, part, 4, 0.0f, du, dv);
        }
    }
}

void _pc_draw_crate(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene, int body,
                    const PC_POSE *pose, const PC_VEC2 eye, float zoom)
{
    const _PC_CRATE *crate = _pc_get_crate(body);
    const PC_TEXTURE *art = scene->crate_art[body - PC_WORLD_CRATE];
    const float k = crate->half, h = crate->height;
    const float wide = 2.0f * k * TEXELS, high = floorf(h * UPRIGHT);
    const float low = wide + 3.0f; /* where the side's picture starts */
    const _PC_CORNER top[4] = {{-k, k, h, 1, 1},
                               {k, k, h, 1 + wide, 1},
                               {k, -k, h, 1 + wide, 1 + wide},
                               {-k, -k, h, 1, 1 + wide}};
    /* Each side's ends, left to right as seen from outside. */
    static const float ends[4][4] = {
        {1, -1, 1, 1}, {1, 1, -1, 1}, {-1, 1, -1, -1}, {-1, -1, 1, -1}};
    static const float turns[4] = {0.0f, 90.0f, 180.0f, -90.0f};
    /* The top leans out, so it is a little larger than the footprint. */
    const int parts = _pc_count_parts(art, 2.2f * k * zoom);
    _PC_FACES f;
    int i;

    _pc_begin_faces(&f, g, art, pose->position, pose->angle, eye);
    for (i = -1; i < 4; i++) {
        const float side = i < 0 ? 0.0f : turns[i];
        const int block =
            (int)floorf((pose->angle - side) * LIGHTS / 360.0f + 0.5f) &
            (LIGHTS - 1);
        const float du = (float)(block % COLUMNS) * (wide + 2.0f);
        const float dv = (float)(block / COLUMNS) * (low + high + 1.0f);

        if (i < 0) {
            add_face(&f, top, parts, du, dv);
        } else {
            const float *e = ends[i];
            const _PC_CORNER face[4] = {
                {k * e[0], k * e[1], h, 1, low},
                {k * e[2], k * e[3], h, 1 + wide, low},
                {k * e[2], k * e[3], 0.0f, 1 + wide, low + high},
                {k * e[0], k * e[1], 0.0f, 1, low + high}};

            add_face(&f, face, parts, du, dv);
        }
    }
    _pc_flush_faces(&f);
}
