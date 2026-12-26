/* How a vehicle goes down: its count, what shows of it, and what it throws. */
#include <math.h>

#include "tracks_internal.h"

#define RISE_OUT 6      /* the count's fall out of the sea, a step */
#define MAX_THROWING 2  /* of the traffic */
#define OUT_OF_SIGHT 900.0f /* px from the camera's place */

float pc_get_sink_progress(const PC_SINKING *s)
{
    return (float)s->count / PC_SINK_STEPS;
}

float pc_get_sink_dip(float p, float along)
{
    const float u = 0.5f - along; /* 0 at the nose, 1 at the tail */

    return _pc_smooth(0.06f + 0.18f * u, 0.60f + 0.24f * u, p);
}

void pc_get_sink_cut(float p, int cut, PC_SINK_CUT *out)
{
    const float along = -0.5f + (float)cut / (PC_SINK_CUTS - 1);
    const float dip = pc_get_sink_dip(p, along);
    const float deep = _pc_smooth(0.0f, 0.6f, dip); /* the red goes first */

    out->along = along;
    out->x = along * (1.0f - 0.10f * dip) - 0.03f * dip;
    out->width = 1.0f - 0.16f * dip;
    out->red = _pc_mix(1.0f, 0.35f, deep);
    out->green = _pc_mix(1.0f, 0.66f, deep);
    out->blue = _pc_mix(1.0f, 0.78f, deep);
    out->alpha = 1.0f - _pc_smooth(0.45f, 1.0f, dip);
}

/* The froths where the water meets it, the bubbles, the box and the end. */
static void throw_up(PC_TRACKS *t, const PC_WORLD *w, PC_SINKING *s,
                     const PC_CRAFT *c, bool pizza)
{
    const float p = pc_get_sink_progress(s);
    PC_VEC2 at;

    if (p < 0.80f && t->step % 16 == 0) {
        float x = c->length * 0.5f;
        float y, side;
        PC_SPRAY_PUFF *puff;

        while (x > -c->length * 0.5f &&
               pc_get_sink_dip(p, x / c->length) > 0.45f) {
            x -= 2.0f;
        }
        y = 0.5f * c->width * _pc_get_tracks_random(t);
        _pc_place(c, x + 2.0f, y, at);
        puff = _pc_add_spray(t, w, PC_SPRAY_FROTH, at[0], at[1],
                             8.0f * _pc_get_tracks_random(t),
                             8.0f * _pc_get_tracks_random(t), 13.0f, 22.0f,
                             0.7f);
        puff->over = true;
        puff->shown = 0.4f;
        side = _pc_get_tracks_random(t) < 0.0f ? -1.0f : 1.0f;
        _pc_place(c, c->length * 0.5f * _pc_get_tracks_random(t),
                  side * c->width * 0.55f, at);
        _pc_add_spray(t, w, PC_SPRAY_FROTH, at[0], at[1],
                      -c->axis[1] * side * 9.0f, c->axis[0] * side * 9.0f,
                      10.0f, 18.0f, 0.8f)->shown = 0.3f;
    }
    if (p > 0.40f && p < 0.95f && t->step % 10 == 0) {
        const float in = 1.0f - 0.5f * p;
        const float x = c->length * 0.42f * in * _pc_get_tracks_random(t);

        _pc_place(c, x, c->width * 0.4f * in * _pc_get_tracks_random(t), at);
        _pc_add_spray(t, w, PC_SPRAY_BUBBLES, at[0], at[1], 0.0f, 0.0f, 13.0f,
                      20.0f, 0.9f)->over = true;
    }
    if (p > 0.82f && !s->shut) {
        PC_SPRAY_PUFF *puff;

        s->shut = true;
        puff = _pc_add_spray(t, w, PC_SPRAY_CHURN, c->at[0], c->at[1], 0.0f,
                             0.0f, 20.0f, 40.0f, 1.6f);
        puff->over = true;
        puff->shown = 0.25f;
        _pc_add_spray(t, w, PC_SPRAY_RING, c->at[0], c->at[1], 0.0f, 0.0f,
                      14.0f, 72.0f, 1.7f)->over = true;
    }
    if (p > 0.64f && !s->boxed && pizza) {
        PC_SPRAY_PUFF *puff;

        s->boxed = true;
        _pc_place(c, -c->length * 0.2f, c->width * 0.25f, at);
        puff = _pc_add_spray(t, w, PC_SPRAY_BOX, at[0], at[1],
                             5.0f * c->axis[0] - 3.0f * c->axis[1],
                             5.0f * c->axis[1] + 3.0f * c->axis[0], 17.0f,
                             17.0f, 3.6f);
        puff->over = true;
        puff->angle = atan2f(c->axis[1], c->axis[0]) + 0.5f;
        puff->drag = 0.6f;
    }
}

static void make_craft(const PC_WORLD_VEHICLE *v, PC_CRAFT *c)
{
    const float angle = v->shape->angle * 3.14159265358979323846f / 180.0f;

    c->at[0] = v->shape->center[0];
    c->at[1] = v->shape->center[1];
    c->axis[0] = cosf(angle);
    c->axis[1] = sinf(angle);
    c->f = (v->velocity[0] * c->axis[0] + v->velocity[1] * c->axis[1]) /
           _PC_PPM;
    c->r = (v->velocity[1] * c->axis[0] - v->velocity[0] * c->axis[1]) /
           _PC_PPM;
    c->length = pc_fleet[v->kind].length;
    c->width = pc_fleet[v->kind].width;
}

/* Counts one vehicle's way down, and throws up its water if it may. */
static void step_one(PC_TRACKS *t, const PC_WORLD *w, int index,
                     PC_HIT_REF ref, bool in_sea, bool throwing, float share)
{
    PC_SINKING *s = &t->sinking[index];
    PC_WORLD_VEHICLE v;
    PC_CRAFT c;
    bool plunging;

    if (!pc_get_world_vehicle(w, ref, &v)) {
        return;
    }
    if (hypotf(v.shape->center[0] - s->last[0],
               v.shape->center[1] - s->last[1]) > _PC_JUMP ||
        (index == 0 && w->sunk)) {
        s->count = 0;
    }
    s->last[0] = v.shape->center[0];
    s->last[1] = v.shape->center[1];
    plunging = in_sea && s->count == 0;
    if (in_sea) {
        s->count += s->count < PC_SINK_STEPS;
    } else {
        s->count = s->count > RISE_OUT ? s->count - RISE_OUT : 0;
    }
    if (s->count == 0) {
        s->shut = s->boxed = false;
    }
    if (!throwing || !in_sea) {
        return;
    }
    make_craft(&v, &c);
    if (plunging) {
        _pc_splash(t, w, &c, true, share);
    }
    throw_up(t, w, s, &c,
             v.kind >= PC_FLEET_DELIVERY_A && v.kind <= PC_FLEET_DELIVERY_C);
}

void _pc_step_sinking(PC_TRACKS *t, const PC_WORLD *w)
{
    const PC_HIT_REF car = {PC_HIT_CAR, 0};
    const float *eye = w->view.position;
    float nearest[MAX_THROWING] = {OUT_OF_SIGHT, OUT_OF_SIGHT};
    int chosen[MAX_THROWING] = {-1, -1};
    int i;

    step_one(t, w, 0, car, w->sea_steps > 0, true, 1.0f);
    for (i = 0; i < w->traffic.count; i++) {
        const float *at = w->traffic.cars[i].vehicle.collider.center;
        const float away = hypotf(at[0] - eye[0], at[1] - eye[1]);

        if (w->traffic.cars[i].sea_steps <= 0) {
            continue;
        }
        if (away < nearest[0]) {
            nearest[1] = nearest[0];
            chosen[1] = chosen[0];
            nearest[0] = away;
            chosen[0] = i;
        } else if (away < nearest[1]) {
            nearest[1] = away;
            chosen[1] = i;
        }
    }
    for (i = 0; i < w->traffic.count; i++) {
        const PC_HIT_REF ref = {PC_HIT_TRAFFIC, (int16_t)i};

        step_one(t, w, 1 + i, ref, w->traffic.cars[i].sea_steps > 0,
                 i == chosen[0] || i == chosen[1], 0.5f);
    }
}
