/* The pieces that the posts and the trees are drawn with. */
#include <math.h>

#include "pc/building_view.h"

#include "draw_prop_internal.h"

#define DEG_TO_RAD 0.017453293f
#define SHORTEST 0.1f /* world pixels: a shorter strip is not drawn */

void _pc_place_part(PC_VEC2 out, const PC_VEC2 foot, float degrees,
                    _PC_PART part)
{
    const float c = cosf(degrees * DEG_TO_RAD);
    const float s = sinf(degrees * DEG_TO_RAD);

    out[0] = foot[0] + c * part.along + s * part.left;
    out[1] = foot[1] + s * part.along - c * part.left;
}

float _pc_project_prop(PC_VEC2 out, const PC_VEC2 ground, float height,
                       const PC_VEC2 eye)
{
    const float k = pc_get_height_scale(height);

    pc_project_point(out, ground, eye, k);

    return k;
}

void _pc_project_part(PC_VEC2 out, const PC_VEC2 foot, float degrees,
                      _PC_PART part, const PC_VEC2 eye)
{
    PC_VEC2 ground;

    _pc_place_part(ground, foot, degrees, part);
    _pc_project_prop(out, ground, part.up, eye);
}

void _pc_draw_above(PC_GRAPHICS *g, const PC_TREE_PICTURE *art,
                    const PC_VEC2 middle, float side, int cell, int cells,
                    float opacity)
{
    static const int indices[6] = {0, 1, 2, 0, 2, 3};
    static const float corners[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
    const PC_COLOR white = {255, 255, 255,
                            (uint8_t)(opacity * 255.0f + 0.5f)};
    PC_VERTEX quad[4];
    int i;

    if (art->texture == NULL) {
        return;
    }
    for (i = 0; i < 4; i++) {
        const float u = corners[i][0] > 0.0f ? art->right : art->left;
        const float v = corners[i][1] > 0.0f ? art->bottom : art->top;

        quad[i].x = middle[0] + (u - 0.5f) * side;
        quad[i].y = middle[1] + (v - 0.5f) * side;
        quad[i].u = ((float)cell + u) / (float)cells;
        quad[i].v = v;
        quad[i].color = white;
    }
    pc_draw_geometry(g, art->texture, quad, 4, indices, 6);
}

void _pc_draw_at_height(PC_GRAPHICS *g, const PC_TEXTURE *texture,
                        const PC_VEC2 ground, float height, float side,
                        const PC_VEC2 eye)
{
    const PC_TREE_PICTURE whole = {(PC_TEXTURE *)texture, 0.0f, 0.0f, 1.0f,
                                   1.0f};
    PC_VEC2 middle;
    const float k = _pc_project_prop(middle, ground, height, eye);

    _pc_draw_above(g, &whole, middle, side * k, 0, 1, 1.0f);
}

/* The way from one point to another, or nothing if they are too near. */
static void find_way(PC_VEC2 way, const PC_VEC2 from, const PC_VEC2 to)
{
    const float x = to[0] - from[0], y = to[1] - from[1];
    const float length = hypotf(x, y);

    way[0] = length < SHORTEST ? 0.0f : x / length;
    way[1] = length < SHORTEST ? 0.0f : y / length;
}

void _pc_draw_strip(PC_GRAPHICS *g, const PC_TEXTURE *texture,
                    const PC_VEC2 *points, const float *v, int count,
                    float width)
{
    static const int indices[12] = {0, 1, 3, 0, 3, 2, 2, 3, 5, 2, 5, 4};
    const PC_COLOR white = {255, 255, 255, 255};
    PC_VERTEX strip[6];
    PC_VEC2 ways[2] = {{0.0f, 0.0f}, {0.0f, 0.0f}};
    int i;

    if (count < 2 || count > 3) {
        return;
    }
    for (i = 0; i < count - 1; i++) {
        find_way(ways[i], points[i], points[i + 1]);
    }
    for (i = 0; i < count; i++) {
        /* At a bend the two parts share their corners. */
        const float *before = ways[i > 0 ? i - 1 : 0];
        const float *after = ways[i < count - 1 ? i : count - 2];
        float x = before[0] + after[0], y = before[1] + after[1];
        const float length = hypotf(x, y);

        if (length < SHORTEST) {
            return;
        }
        x *= width / 2.0f / length;
        y *= width / 2.0f / length;
        strip[2 * i] = (PC_VERTEX){points[i][0] + y, points[i][1] - x, 0.0f,
                                   v[i], white};
        strip[2 * i + 1] = (PC_VERTEX){points[i][0] - y, points[i][1] + x,
                                       1.0f, v[i], white};
    }
    pc_draw_geometry(g, texture, strip, 2 * count, indices, 6 * (count - 1));
}
