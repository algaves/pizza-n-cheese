/*
 * The signal's head: a box slanted to show its face to the driver and the sky,
 * so that each corner is seen by its own height.
 */
#include <math.h>

#include "draw_prop_internal.h"

#define FRAMES 4 /* headings along each side of the pictures */
#define LENSES 3
#define SIDES 4

/* Near left, near right, far left, far right: on the face, then behind. */
static const _PC_PART corners[8] = {
    {2.9f, 28.8f, 44.3f},  {2.9f, 19.2f, 44.3f},  {29.1f, 28.8f, 57.7f},
    {29.1f, 19.2f, 57.7f}, {5.3f, 28.8f, 39.5f},  {5.3f, 19.2f, 39.5f},
    {31.6f, 28.8f, 52.9f}, {31.6f, 19.2f, 52.9f}};
/*
 * The rows of signal_sides.png: near, far, left, right; each as its picture's
 * corners, from the top left, clockwise.
 */
static const int sides[SIDES][4] = {
    {0, 1, 5, 4}, {3, 2, 6, 7}, {2, 0, 4, 6}, {1, 3, 7, 5}};
/* The face's cell, which the lens shares: its corners in the same order. */
static const _PC_PART face[4] = {{-2.0f, 33.0f, 41.8f},
                                 {34.0f, 33.0f, 60.2f},
                                 {34.0f, 15.0f, 60.2f},
                                 {-2.0f, 15.0f, 41.8f}};

/* The cell of a grid on the four points, half a texel inside it. */
static void draw_quad(PC_GRAPHICS *g, const PC_TEXTURE *texture,
                      const PC_VEC2 *points, int column, int columns, int row,
                      int rows)
{
    static const int indices[6] = {0, 1, 2, 0, 2, 3};
    const PC_COLOR white = {255, 255, 255, 255};
    const float x = 0.5f / (float)pc_get_texture_width(texture);
    const float y = 0.5f / (float)pc_get_texture_height(texture);
    const float left = (float)column / (float)columns + x;
    const float right = (float)(column + 1) / (float)columns - x;
    const float top = (float)row / (float)rows + y;
    const float bottom = (float)(row + 1) / (float)rows - y;
    const PC_VERTEX quad[4] = {
        {points[0][0], points[0][1], left, top, white},
        {points[1][0], points[1][1], right, top, white},
        {points[2][0], points[2][1], right, bottom, white},
        {points[3][0], points[3][1], left, bottom, white}};

    pc_draw_geometry(g, texture, quad, 4, indices, 6);
}

/* Twice the area: positive if they go round as seen from outside. */
static float get_winding(const PC_VEC2 *p)
{
    float sum = 0.0f;
    int i;

    for (i = 0; i < 4; i++) {
        const int next = (i + 1) % 4;

        /* From the first one, not to lose the small area in far places. */
        sum += (p[i][0] - p[0][0]) * (p[next][1] - p[0][1]) -
               (p[next][0] - p[0][0]) * (p[i][1] - p[0][1]);
    }
    return sum;
}

void _pc_draw_signal_head(PC_GRAPHICS *g, const PC_POST_PARTS *art,
                          const PC_VEC2 foot, float degrees, int lit,
                          const PC_VEC2 eye)
{
    const int frame = (int)floorf(degrees / 22.5f + 0.5f) &
                      (FRAMES * FRAMES - 1);
    PC_VEC2 seen[8], points[4];
    int i, k;

    for (i = 0; i < 8; i++) {
        _pc_project_part(seen[i], foot, degrees, corners[i], eye);
    }
    for (i = 0; i < SIDES; i++) {
        for (k = 0; k < 4; k++) {
            points[k][0] = seen[sides[i][k]][0];
            points[k][1] = seen[sides[i][k]][1];
        }
        if (get_winding((const PC_VEC2 *)points) > 0.0f) {
            draw_quad(g, art->signal_sides, (const PC_VEC2 *)points, 0, 1, i,
                      SIDES);
        }
    }
    for (i = 0; i < 4; i++) {
        _pc_project_part(points[i], foot, degrees, face[i], eye);
    }
    draw_quad(g, art->signal_head, (const PC_VEC2 *)points, frame % FRAMES,
              FRAMES, frame / FRAMES, FRAMES);
    /* It makes its own light. */
    if (art->signal_lens != NULL) {
        draw_quad(g, art->signal_lens, (const PC_VEC2 *)points, lit, LENSES, 0,
                  1);
    }
}
