/* What lies around a hull that floats, without memory: foam and ripples. */
#include <string.h>

#include "tracks_internal.h"

#define TOUCH 4.0f /* px between the water and what floats on it */

/* The three vans', clockwise from the rear left corner. */
static const PC_VEC2 van[PC_OUTLINE] = {
    {-20.8f, -5.0f}, {-18.8f, -7.7f}, {-10.0f, -8.1f}, {0.0f, -8.0f},
    {9.0f, -8.0f},   {15.5f, -7.5f},  {19.0f, -5.3f},  {20.9f, -1.9f},
    {20.9f, 1.9f},   {19.0f, 5.3f},   {15.5f, 7.5f},   {9.0f, 8.0f},
    {0.0f, 8.0f},    {-10.0f, 8.1f},  {-18.8f, 7.7f},  {-20.8f, 5.0f}};

/* A point of a hull's: a boat's is the vans' at its size, with a sharp bow. */
static void get_point(const PC_HULL *hull, int i, PC_VEC2 p)
{
    const float bow = fmaxf((van[i][0] - 4.0f) / 17.0f, 0.0f);

    p[0] = van[i][0];
    p[1] = van[i][1];
    if (!hull->van) {
        p[0] *= (p[0] < 0.0f ? -hull->stern : hull->stem) / 20.9f;
        p[1] *= hull->shoulder_y / 8.1f * (1.0f - 0.75f * bow * sqrtf(bow));
    }
}

/* The unit vector out of the hull at a point, in the hull's axes. */
static void get_normal(const PC_HULL *hull, int i, PC_VEC2 n)
{
    PC_VEC2 a, b;
    float dx, dy, length;

    get_point(hull, (i + PC_OUTLINE - 1) % PC_OUTLINE, a);
    get_point(hull, (i + 1) % PC_OUTLINE, b);
    dx = b[0] - a[0];
    dy = b[1] - a[1];
    length = hypotf(dx, dy);
    n[0] = dy / length;
    n[1] = -dx / length;
}

/*
 * The point out px along its normal, in the world; side gets the vector that
 * puts the strip's top outwards.
 */
static void place_point(const PC_HULL *hull, const PC_CRAFT *c, int i,
                        float out, PC_VEC2 at, PC_VEC2 side)
{
    PC_VEC2 p, n;

    get_point(hull, i, p);
    get_normal(hull, i, n);
    _pc_place(c, p[0] + n[0] * out, p[1] + n[1] * out, at);
    side[0] = -(c->axis[0] * n[0] - c->axis[1] * n[1]);
    side[1] = -(c->axis[1] * n[0] + c->axis[0] * n[1]);
}

/* Each piece from a point to the next. */
static void join(const PC_QUAD *points, int row, PC_QUAD *out)
{
    int i;

    for (i = 0; i < PC_OUTLINE; i++) {
        const PC_QUAD *a = &points[i], *b = &points[(i + 1) % PC_OUTLINE];

        memset(&out[i], 0, sizeof(out[i]));
        memcpy(out[i].at[0], a->at[0], sizeof(PC_VEC2));
        memcpy(out[i].at[1], b->at[0], sizeof(PC_VEC2));
        memcpy(out[i].side[0], a->side[0], sizeof(PC_VEC2));
        memcpy(out[i].side[1], b->side[0], sizeof(PC_VEC2));
        out[i].width[0] = a->width[0];
        out[i].width[1] = b->width[0];
        out[i].strength[0] = a->strength[0];
        out[i].strength[1] = b->strength[0];
        out[i].row = row;
        out[i].column = i & 3;
    }
}

/* On the water, not over it in the air nor past the edge of a pier above. */
static bool is_afloat(const PC_WORLD *w, const PC_HULL *hull, float x,
                      float y)
{
    const PC_PLAYER *p = &w->players[0];

    if (!hull->van) { /* a boat is always at the sea's height */
        return _pc_is_wet(w, x, y, true);
    }
    return _pc_is_wet(w, x, y, pc_is_player_low(w, p)) &&
           fabsf(pc_get_world_height(w, x, y, pc_is_player_low(w, p)) -
                 p->car_z) < TOUCH;
}

float pc_get_collar(const PC_WORLD *w, const PC_HULL *hull, const PC_CRAFT *c,
                    uint32_t step, PC_QUAD out[PC_OUTLINE])
{
    const float way = c->f < 0.0f ? -1.0f : 1.0f;
    const float pace = _pc_smooth(1.0f, 8.0f, fabsf(c->f));
    PC_QUAD points[PC_OUTLINE];
    float wet = 0.0f;
    int i;

    for (i = 0; i < PC_OUTLINE; i++) {
        const float beat = sinf((float)step / 24.0f + 2.4f * (float)i);
        PC_VEC2 on, n, p;
        float width;
        bool in;

        get_point(hull, i, p);
        get_normal(hull, i, n);
        _pc_place(c, p[0], p[1], on);
        in = is_afloat(w, hull, on[0], on[1]);
        wet += in ? 1.0f / PC_OUTLINE : 0.0f;
        width = (4.5f + pace * (1.5f + 2.5f * fmaxf(n[0] * way, 0.0f))) *
                (1.0f + 0.18f * beat); /* it swells in front with speed */
        place_point(hull, c, i, width / 2.0f - 1.8f, points[i].at[0],
                    points[i].side[0]);
        points[i].width[0] = width;
        points[i].strength[0] =
            in ? fminf(_pc_mix(0.45f, 0.9f, pace) * (1.0f + 0.25f * beat),
                       1.0f)
               : 0.0f;
    }
    join(points, PC_TRACK_FOAM, out);
    return wet;
}

void pc_get_ripples(const PC_HULL *hull, const PC_CRAFT *c, uint32_t step,
                    PC_QUAD out[2 * PC_OUTLINE])
{
    PC_QUAD points[PC_OUTLINE];
    int i, k;

    for (k = 0; k < 2; k++) {
        const float phase = (float)step / 312.0f + 0.5f * (float)k;
        const float t = phase - floorf(phase);
        const float strength =
            1.1f * sinf(3.14159265f * fminf(1.6f * t, 0.5f + t / 2.0f)) *
            (1.0f - t);

        for (i = 0; i < PC_OUTLINE; i++) {
            place_point(hull, c, i, 1.0f + 8.0f * t, points[i].at[0],
                        points[i].side[0]);
            points[i].width[0] = 5.0f;
            points[i].strength[0] = fminf(strength, 1.0f);
        }
        join(points, PC_TRACK_RIPPLE, &out[k * PC_OUTLINE]);
    }
}
