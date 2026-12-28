/*
 * Where the guide's arrow and distance must not go: the counts, the instrument
 * and the signs beside it, in the window's lower right.
 */
#include <math.h>

#include "drive_scene_internal.h"

/* From the window's right and lower edges, pixels of the 640 x 480 screen. */
#define DIAL_IN 172.0f /* the instrument and the counts over it, */
#define DIAL_UP 202.0f
#define COUNTS_DOWN 174.0f /* which end here without it */
#define SIGNS_IN 172.0f    /* and each sign's left side beyond it */
#define SIGN_WIDTH 68.0f
#define SIGN_UP 80.0f
#define GAP 2.0f /* between a text and what it keeps off */

typedef struct BOX {
    float left, top, bottom; /* up to the window's right side */
} BOX;

static int get_boxes(const PC_DRIVE_SCENE *scene, const _PC_SCOPE *scope,
                     float s, BOX boxes[2])
{
    const bool dial = scene->instrument.scale > 0.0f;
    const int signs = dial ? _pc_count_signs(&scene->world) : 0;
    const float right = scope->width, low = scope->height;

    boxes[0] = (BOX){right - DIAL_IN * s, low - DIAL_UP * s,
                     dial ? low : low - COUNTS_DOWN * s};
    boxes[1] = (BOX){right - (SIGNS_IN + SIGN_WIDTH * signs) * s,
                     low - SIGN_UP * s, low};
    return signs > 0 ? 2 : 1;
}

/* For which k is from + k * way at least edge: within *in and *out. */
static void clip(float from, float way, float edge, float *in, float *out)
{
    if (fabsf(way) < 1e-3f) {
        *out = from >= edge ? *out : -1.0f;
    } else if (way > 0.0f) {
        *in = fmaxf(*in, (edge - from) / way);
    } else {
        *out = fminf(*out, (edge - from) / way);
    }
}

float _pc_clear_ray(const PC_DRIVE_SCENE *scene, const _PC_SCOPE *scope,
                    float s, float dx, float dy, float k, float reach)
{
    BOX boxes[2];
    const int count = get_boxes(scene, scope, s, boxes);
    int i;

    for (i = 0; i < count; i++) {
        float in = 0.0f, out = k;

        clip(scope->width / 2.0f, dx, boxes[i].left - reach, &in, &out);
        clip(scope->height / 2.0f, dy, boxes[i].top - reach, &in, &out);
        clip(-scope->height / 2.0f, -dy, -boxes[i].bottom - reach, &in, &out);
        if (in > 0.0f && in <= out) {
            k = in;
        }
    }
    return k;
}

float _pc_clear_text(const PC_DRIVE_SCENE *scene, const _PC_SCOPE *scope,
                     float s, float left, float top, float width, float height)
{
    BOX boxes[2];
    const int count = get_boxes(scene, scope, s, boxes);
    int i;

    for (i = 0; i < count; i++) {
        if (left + width > boxes[i].left && top + height > boxes[i].top &&
            top < boxes[i].bottom) {
            left = boxes[i].left - width - GAP * s;
        }
    }
    return left;
}
