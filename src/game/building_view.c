#include "pc/building_view.h"

#include <math.h>

float pc_get_height_scale(float height)
{
    return PC_EYE_HEIGHT / (PC_EYE_HEIGHT - height);
}

void pc_project_point(PC_VEC2 out, const PC_VEC2 point, const PC_VEC2 center,
                      float scale)
{
    out[0] = center[0] + (point[0] - center[0]) * scale;
    out[1] = center[1] + (point[1] - center[1]) * scale;
}

bool pc_is_wall_visible(const PC_BUILDING *b, PC_WALL_SIDE side,
                        const PC_VEC2 center)
{
    switch (side) {
    case PC_WALL_NORTH:
        return center[1] < b->top;
    case PC_WALL_EAST:
        return center[0] > b->left + b->width;
    case PC_WALL_SOUTH:
        return center[1] > b->top + b->height;
    default:
        return center[0] < b->left;
    }
}

void pc_get_wall_ends(const PC_BUILDING *b, PC_WALL_SIDE side, PC_VEC2 from,
                      PC_VEC2 to)
{
    const float right = b->left + b->width, bottom = b->top + b->height;

    from[0] = side == PC_WALL_EAST ? right : b->left;
    from[1] = side == PC_WALL_SOUTH ? bottom : b->top;
    to[0] = side == PC_WALL_WEST ? b->left : right;
    to[1] = side == PC_WALL_NORTH ? b->top : bottom;
}

/*
 * On one axis, with b past the end of a: -1 if a covers b (the center is on
 * a's side), 1 if b covers a, 0 if they lean apart.
 */
static int compare_axis(float a_end, float b_start, float center)
{
    if (center <= a_end) {
        return -1;
    }
    return center >= b_start ? 1 : 0;
}

/* 1 if a must be drawn before b, -1 if after, 0 if it does not matter. */
static int compare(const PC_BUILDING *a, const PC_BUILDING *b,
                   const PC_VEC2 center)
{
    int x = 0, y = 0;

    if (a->left + a->width <= b->left) {
        x = compare_axis(a->left + a->width, b->left, center[0]);
    } else if (b->left + b->width <= a->left) {
        x = -compare_axis(b->left + b->width, a->left, center[0]);
    }
    if (a->top + a->height <= b->top) {
        y = compare_axis(a->top + a->height, b->top, center[1]);
    } else if (b->top + b->height <= a->top) {
        y = -compare_axis(b->top + b->height, a->top, center[1]);
    }
    /*
     * With the center between them on an axis they lean apart: neither covers
     * the other, whatever the other axis says.
     */
    if ((x == 0 && (a->left + a->width <= b->left ||
                    b->left + b->width <= a->left)) ||
        (y == 0 && (a->top + a->height <= b->top ||
                    b->top + b->height <= a->top))) {
        return 0;
    }
    /* Opposite answers: neither can cover the other. */
    return x * y < 0 ? 0 : (x != 0 ? x : y);
}

/* Distance from center to the building's nearest point. */
static float get_distance(const PC_BUILDING *b, const PC_VEC2 center)
{
    const float x = fmaxf(fmaxf(b->left - center[0],
                                center[0] - b->left - b->width), 0.0f);
    const float y = fmaxf(fmaxf(b->top - center[1],
                                center[1] - b->top - b->height), 0.0f);

    return hypotf(x, y);
}

void pc_sort_buildings(const PC_BUILDING *buildings, const int *which,
                       int count, const PC_VEC2 center, int *order)
{
    bool done[PC_MAX_BUILDINGS] = {false};
    int n, i, j;

    for (n = 0; n < count; n++) {
        int next = -1, farthest = -1;

        for (i = 0; i < count && next < 0; i++) {
            if (done[i]) {
                continue;
            }
            if (farthest < 0 ||
                get_distance(&buildings[which[i]], center) >
                    get_distance(&buildings[which[farthest]], center)) {
                farthest = i;
            }
            /* Free to draw if nothing left has to go before it. */
            for (j = 0; j < count; j++) {
                if (j != i && !done[j] &&
                    compare(&buildings[which[j]], &buildings[which[i]],
                            center) > 0) {
                    break;
                }
            }
            if (j == count) {
                next = i;
            }
        }
        /* Buildings can be in each other's way in a ring: break it. */
        if (next < 0) {
            next = farthest;
        }
        done[next] = true;
        order[n] = which[next];
    }
}
