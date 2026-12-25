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

/* A footprint as it is turned. */
typedef struct BOX {
    PC_VEC2 middle, half;
    PC_VEC2 axes[2]; /* unit vectors along its width and its height */
    float distance;  /* from the center to its nearest point */
} BOX;

static float dot(const PC_VEC2 a, const PC_VEC2 b)
{
    return a[0] * b[0] + a[1] * b[1];
}

static void set_box(BOX *box, const PC_BUILDING *b, const PC_VEC2 center)
{
    const float turn = b->angle * 0.017453293f;
    const float c = b->angle == 0.0f ? 1.0f : cosf(turn);
    const float s = b->angle == 0.0f ? 0.0f : sinf(turn);
    PC_VEC2 away;

    box->half[0] = b->width / 2.0f;
    box->half[1] = b->height / 2.0f;
    box->middle[0] = b->left + box->half[0];
    box->middle[1] = b->top + box->half[1];
    box->axes[0][0] = box->axes[1][1] = c;
    box->axes[0][1] = s;
    box->axes[1][0] = -s;
    away[0] = center[0] - box->middle[0];
    away[1] = center[1] - box->middle[1];
    box->distance = hypotf(
        fmaxf(fabsf(dot(away, box->axes[0])) - box->half[0], 0.0f),
        fmaxf(fabsf(dot(away, box->axes[1])) - box->half[1], 0.0f));
}

/* How far a box goes from its middle along a unit vector. */
static float get_reach(const BOX *box, const PC_VEC2 axis)
{
    return fabsf(dot(box->axes[0], axis)) * box->half[0] +
           fabsf(dot(box->axes[1], axis)) * box->half[1];
}

/*
 * 1 if a must be drawn before b, -1 if after, 0 if it does not matter. Between
 * two boxes apart there is a line along a side of either: the one on the
 * center's side of it covers the other. With the center between them, or with
 * two such lines that disagree, neither covers the other.
 */
static int compare(const BOX *a, const BOX *b, const PC_VEC2 center)
{
    int found = 0, i;

    for (i = 0; i < 4; i++) {
        const float *axis = (i < 2 ? a : b)->axes[i % 2];
        const float at = dot(center, axis);
        const float from_a = dot(a->middle, axis), from_b = dot(b->middle, axis);
        const float sign = from_a < from_b ? 1.0f : -1.0f;
        /* As if b were past the end of a */
        const float a_end = sign * from_a + get_reach(a, axis);
        const float b_start = sign * from_b - get_reach(b, axis);
        int now;

        if (a_end > b_start) {
            continue;
        }
        now = sign * at <= a_end ? -1 : (sign * at >= b_start ? 1 : 0);
        if (now == 0 || now == -found) {
            return 0;
        }
        found = now;
    }
    return found;
}

void pc_sort_buildings(const PC_BUILDING *buildings, const int *which,
                       int count, const PC_VEC2 center, int *order)
{
    BOX boxes[PC_MAX_BUILDINGS];
    int before[PC_MAX_BUILDINGS] = {0}; /* left to draw before it; -1: drawn */
    int n, i, j;

    for (i = 0; i < count; i++) {
        set_box(&boxes[i], &buildings[which[i]], center);
        for (j = 0; j < i; j++) {
            const int side = compare(&boxes[j], &boxes[i], center);

            before[i] += side > 0;
            before[j] += side < 0;
        }
    }
    for (n = 0; n < count; n++) {
        int next = -1, farthest = -1;

        for (i = 0; i < count && next < 0; i++) {
            if (before[i] == 0) {
                next = i;
            } else if (before[i] > 0 &&
                       (farthest < 0 ||
                        boxes[i].distance > boxes[farthest].distance)) {
                farthest = i;
            }
        }
        /* Buildings can be in each other's way in a ring: break it. */
        if (next < 0) {
            next = farthest;
        }
        before[next] = -1;
        order[n] = which[next];
        for (i = 0; i < count; i++) {
            if (before[i] > 0 && compare(&boxes[next], &boxes[i], center) > 0) {
                before[i]--;
            }
        }
    }
}
