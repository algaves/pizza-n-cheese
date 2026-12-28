/* How a boat moves: its propeller, the water's drag, and what it runs into. */
#include <math.h>

#include "boat_internal.h"

#define DEGREES 57.2957795f
#define ASTERN 0.5f    /* of its push, going back */
#define COASTING 0.08f /* 1/s, what the water takes at any speed */
#define HELD 0.8f      /* 1/s more with the handbrake: the engine astern */
#define GRIP 4.0f      /* 1/s: how soon it stops slipping sideways */
#define HEELING 8.0f   /* m/s^2 sideways, at most, in a turn */
#define RUDDER 4.0f    /* 1/s: how soon it turns as told */
#define WASH 1.0f      /* m/s: its propeller pushes the stern standing */
#define APART 20.0f    /* px, between two points of its side that are looked at */
#define FENDER 7.0f    /* px it stops short of a quay, for the bow to show */
#define BOW 4          /* its corner of the hull, as boat_place.c makes it */
#define FLOAT 0.5f     /* px over the sea that are still water */

void _pc_get_boat_handling(PC_HANDLING *h, PC_BOAT_KIND kind)
{
    const PC_BOAT_LOOK *look = &pc_boats[kind];
    const float length = look->length / _PC_BOAT_PPM;
    const float width = look->width / _PC_BOAT_PPM;

    pc_init_handling(h);
    h->mass = look->mass;
    h->inertia = look->mass * (length * length + width * width) / 12.0f;
}

float _pc_get_boat_turn(const PC_BOAT_LOOK *look, float f, float throttle)
{
    const float way = f + WASH * throttle;
    const float most = HEELING / fmaxf(fabsf(f), 1.0f);

    return fmaxf(fminf(way * _PC_BOAT_PPM / look->bend, most), -most);
}

void _pc_drive_boat(PC_VEHICLE *v, PC_BOAT_KIND kind,
                    const PC_CONTROLS *controls, float dt)
{
    const PC_BOAT_LOOK *look = &pc_boats[kind];
    const float units = _PC_BOAT_PPM / v->ppu; /* world units a metre */
    const float push = look->push * controls->throttle *
                       (controls->throttle < 0.0f ? ASTERN : 1.0f);
    float f = v->velocity[0] / units, r = v->velocity[1] / units;
    float yaw = (float)v->angular_velocity, turn, c, s, along;
    PC_VEC2 position;

    f += (push - look->push * f * fabsf(f) / (look->top * look->top)) * dt;
    f *= 1.0f - (COASTING + (controls->handbrake ? HELD : 0.0f)) * dt;
    r *= 1.0f - GRIP * dt;
    yaw += (controls->steering *
                _pc_get_boat_turn(look, f, controls->throttle) -
            yaw) * RUDDER * dt;

    /* It turns, and what it had of speed keeps its way in the world. */
    turn = yaw * dt;
    c = cosf(turn);
    s = sinf(turn);
    along = f * c + r * s;
    r = r * c - f * s;
    f = along;
    v->velocity[0] = f * units;
    v->velocity[1] = r * units;
    v->angular_velocity = yaw;
    v->chassis.angle -= turn * DEGREES; /* it grows to the left */
    v->knock = fmaxf(v->knock - dt, 0.0f);

    c = cosf((float)v->chassis.angle / DEGREES);
    s = -sinf((float)v->chassis.angle / DEGREES);
    v->chassis.position[0] += (c * v->velocity[0] - s * v->velocity[1]) * dt;
    v->chassis.position[1] += (s * v->velocity[0] + c * v->velocity[1]) * dt;
    position[0] = v->chassis.position[0] * v->ppu;
    position[1] = v->chassis.position[1] * v->ppu;
    pc_set_polygon_angle(&v->collider, (float)-v->chassis.angle);
    pc_set_polygon_position(&v->collider, position);
}

/*
 * Not water: the shore, or a deck on supports. What a slipway paves past its foot is at the
 * sea's height, and still water.
 */
bool _pc_is_ashore(const PC_WORLD *w, const PC_TERRAIN_MAP *map, float x,
                   float y)
{
    const PC_TERRAIN_TYPE under = pc_get_terrain_at(map, x, y);

    return under != PC_TERRAIN_WATER && under != PC_TERRAIN_SEA &&
           pc_get_height_below(&w->heights, x, y) > FLOAT - w->heights.drop;
}

/* Whether a point of a boat's side, or one that far out from it, is ashore. */
static bool is_aground(const PC_WORLD *w, const PC_TERRAIN_MAP *map,
                       const PC_POLYGON *p, int i, float t, float out)
{
    const int j = (i + 1) % p->count;
    const float x = p->x[i] + t * (p->x[j] - p->x[i]);
    const float y = p->y[i] + t * (p->y[j] - p->y[i]);
    const float dx = x - p->center[0], dy = y - p->center[1];
    const float more = out / fmaxf(hypotf(dx, dy), 1.0f);

    return _pc_is_ashore(w, map, x + dx * more, y + dy * more);
}

void _pc_keep_afloat(const PC_WORLD *w, PC_VEHICLE *v,
                     const PC_VEHICLE *before)
{
    const PC_TERRAIN_MAP map = pc_get_world_map(w);
    const PC_POLYGON *p = &v->collider, *old = &before->collider;
    int i, k;

    for (i = 0; i < p->count; i++) {
        const int j = (i + 1) % p->count;
        const float dx = p->x[j] - p->x[i], dy = p->y[j] - p->y[i];
        const int parts = 1 + (int)(hypotf(dx, dy) / APART);

        for (k = 0; k < parts; k++) {
            const float t = (float)k / (float)parts;
            const bool fended = i == BOW && k == 0 && v->velocity[0] > 0.0;
            const float out = fended ? FENDER : 0.0f;

            /*
             * Only what was free before: so it can always leave. The bow itself
             * too, for one that lies nearer than its fender. Going astern it
             * has none, or in a narrow berth it could not turn out.
             */
            if ((is_aground(w, &map, p, i, t, out) &&
                 !is_aground(w, &map, old, i, t, out)) ||
                (fended && is_aground(w, &map, p, i, t, 0.0f) &&
                 !is_aground(w, &map, old, i, t, 0.0f))) {
                v->chassis = before->chassis;
                v->collider = before->collider;
                v->velocity[0] = -0.2f * before->velocity[0];
                v->velocity[1] = -0.2f * before->velocity[1];
                v->angular_velocity = 0.0;
                return;
            }
        }
    }
}

void pc_get_boat_velocity(const PC_VEHICLE *v, PC_VEC2 out)
{
    const float angle = v->collider.angle / DEGREES;
    const float c = cosf(angle), s = sinf(angle);

    out[0] = (c * v->velocity[0] - s * v->velocity[1]) * v->ppu;
    out[1] = (s * v->velocity[0] + c * v->velocity[1]) * v->ppu;
}
