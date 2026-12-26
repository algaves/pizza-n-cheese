/* The boats' ways: a level's curve in equal steps, with the speed of each. */
#include <math.h>

#include "boat_internal.h"
#include "level_internal.h"

#define DEGREES 57.2957795f
#define BENDS 5.0f    /* m/s^2 sideways, that a boat's pilot takes in a bend */
#define SLOWS 1.0f    /* m/s^2, before it */
#define FASTEST 30.0f /* m/s */
#define MAX_TRACE 2560

void _pc_launch_boat(PC_BOATS *boats, PC_BOAT *b, float along)
{
    const PC_SEA_ROUTE *r = &boats->routes[b->route];
    const int i = (int)(along / PC_SEA_STEP);
    const PC_SEA_PLACE *p = _pc_get_sea_place(r, i);
    const PC_SEA_PLACE *next = _pc_get_sea_place(r, i + 1);
    const PC_VEC2 at = {p->x, p->y};

    _pc_place_boat(&b->vehicle, (PC_BOAT_KIND)b->kind, at,
                   atan2f(next->y - p->y, next->x - p->x) * DEGREES);
    b->along = along;
    b->target = fminf(_PC_BOAT_CRUISE * pc_boats[b->kind].top, p->speed);
    b->vehicle.velocity[0] = b->target * _PC_BOAT_PPM / b->vehicle.ppu;
    b->aside = 0.0f;
    b->mark = along;
    b->stalled = b->still = b->reversing = 0;
}

/* From its bends, and slowing down in time for those ahead. */
static void set_speeds(PC_SEA_ROUTE *r)
{
    int i;

    for (i = 0; i < r->count; i++) {
        const PC_SEA_PLACE *a = _pc_get_sea_place(r, i - 2);
        const PC_SEA_PLACE *c = _pc_get_sea_place(r, i + 2);
        PC_SEA_PLACE *b = &r->places[i];
        const float ux = b->x - a->x, uy = b->y - a->y;
        const float vx = c->x - b->x, vy = c->y - b->y;
        const float turn =
            fabsf(atan2f(ux * vy - uy * vx, ux * vx + uy * vy));
        const float radius = 2.0f * PC_SEA_STEP / fmaxf(turn, 1e-3f);

        b->speed = fminf(sqrtf(BENDS * radius / _PC_BOAT_PPM), FASTEST);
    }
    for (i = 2 * r->count; i >= 0; i--) { /* twice round: it is a ring */
        PC_SEA_PLACE *p = &r->places[i % r->count];
        const float ahead = _pc_get_sea_place(r, i + 1)->speed;

        p->speed = fminf(p->speed,
                         sqrtf(ahead * ahead +
                               2.0f * SLOWS * PC_SEA_STEP / _PC_BOAT_PPM));
    }
}

/* The same curve as a road's, cut into equal steps; false if too long. */
bool _pc_build_sea_route(PC_SEA_ROUTE *r, const PC_LEVEL_ROUTE *from)
{
    PC_ROAD_SAMPLE samples[MAX_TRACE];
    _PC_TRACE trace = {from->points, from->count, true, samples,
                       0,            MAX_TRACE,   8.0f};
    float length;
    int i, k = 0;

    for (i = 0; i < from->count; i++) {
        if (!_pc_trace_span(&trace, i)) {
            return false;
        }
    }
    length = samples[trace.count - 1].distance;
    r->count = (int)(length / PC_SEA_STEP);
    if (r->count < 8 || r->count > PC_MAX_SEA_PLACES) {
        return false;
    }
    for (i = 0; i < r->count; i++) {
        const float along = length * (float)i / (float)r->count;
        float t;

        while (k < trace.count - 2 && samples[k + 1].distance < along) {
            k++;
        }
        t = (along - samples[k].distance) /
            fmaxf(samples[k + 1].distance - samples[k].distance, 1e-3f);
        r->places[i].x = samples[k].x + t * (samples[k + 1].x - samples[k].x);
        r->places[i].y = samples[k].y + t * (samples[k + 1].y - samples[k].y);
    }
    set_speeds(r);
    return true;
}
