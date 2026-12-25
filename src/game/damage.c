/* What hits do to a vehicle. */
#include "pc/damage.h"

#include <math.h>

#include "pc/handling.h"
#include "pc/polygon.h"

/* The tuning. A wall dents at about 20 km/h and wrecks at about 43. */
#define HARMLESS 2.5f     /* m/s */
#define FULL_DAMAGE 20.0f /* m/s more than that take a zone from 0 to 1 */
#define FRONT_TO_ENGINE 0.6f
#define SIDE_TO_ENGINE 0.15f /* and the rear */
#define LEAST_POWER 0.4f     /* of a dead engine: the player never stops */

#define CRASH_TIME 0.045f  /* s from a crash's first contact: six steps */
#define QUIET_TIME 0.25f   /* s until a hit is a new one */
#define SHORT_SEGMENT 1.0f /* pixels along the vehicle: not worth sharing */

void pc_init_damage(PC_DAMAGE *d, PC_FLEET_KIND kind)
{
    const PC_DAMAGE intact = {0};

    *d = intact;
    d->kind = kind;
}

PC_DAMAGE_LOOK pc_get_zone_look(const PC_DAMAGE *d, PC_DAMAGE_ZONE zone)
{
    const float amount = d->zones[zone];

    return amount >= PC_WRECKED_FROM  ? PC_WRECKED
           : amount >= PC_DENTED_FROM ? PC_DENTED
                                      : PC_INTACT;
}

void pc_step_damage(PC_DAMAGE *d, float dt)
{
    int i;

    d->window = fmaxf(d->window - dt, 0.0f);
    for (i = 0; i < PC_DAMAGE_ZONES; i++) {
        d->taken[i] = d->window > 0.0f ? d->taken[i] : 0.0f;
        d->quiet[i] += dt;
        if (d->quiet[i] >= QUIET_TIME) {
            d->quiet[i] = QUIET_TIME; /* or it would grow for ever */
            d->burst[i] = 0.0f;
        }
    }
}

void pc_apply_damage(PC_HANDLING *out, const PC_HANDLING *h,
                     const PC_DAMAGE *d)
{
    *out = *h;
    if (d->engine > PC_WEAK_ENGINE_FROM) {
        const float lost = (d->engine - PC_WEAK_ENGINE_FROM) /
                           (1.0f - PC_WEAK_ENGINE_FROM) * (1.0f - LEAST_POWER);

        out->engine_force *= 1.0f - lost;
        out->engine_power *= 1.0f - lost;
    }
}

/* From world pixels to the vehicle's frame. */
static void to_vehicle(const PC_POLYGON *shape, const PC_VEC2 point,
                       PC_VEC2 out)
{
    const float angle = shape->angle * 3.14159265358979323846f / 180.0f;
    const float dx = point[0] - shape->center[0];
    const float dy = point[1] - shape->center[1];

    out[0] = cosf(angle) * dx + sinf(angle) * dy;
    out[1] = cosf(angle) * dy - sinf(angle) * dx;
}

static PC_DAMAGE_ZONE find_zone(float cut, float x, float y)
{
    return x > cut    ? PC_ZONE_FRONT
           : x < -cut ? PC_ZONE_REAR
           : y < 0.0f ? PC_ZONE_LEFT
                      : PC_ZONE_RIGHT;
}

/* The part of the segment from a to b in each zone, by its length along x. */
static void share_segment(float cut, const PC_VEC2 a, const PC_VEC2 b,
                          float shares[PC_DAMAGE_ZONES])
{
    const float *rear = a[0] < b[0] ? a : b;
    const float *front = a[0] < b[0] ? b : a;
    const float length = front[0] - rear[0];
    float from, to, y;

    if (length < SHORT_SEGMENT) {
        shares[find_zone(cut, (a[0] + b[0]) / 2.0f, (a[1] + b[1]) / 2.0f)] =
            1.0f;
        return;
    }
    shares[PC_ZONE_REAR] =
        fmaxf(fminf(front[0], -cut) - rear[0], 0.0f) / length;
    shares[PC_ZONE_FRONT] =
        fmaxf(front[0] - fmaxf(rear[0], cut), 0.0f) / length;
    from = fmaxf(rear[0], -cut);
    to = fminf(front[0], cut);
    if (to > from) {
        /* Where the middle of that part is. */
        y = rear[1] + (front[1] - rear[1]) *
                          ((from + to) / 2.0f - rear[0]) / length;
        shares[y < 0.0f ? PC_ZONE_LEFT : PC_ZONE_RIGHT] = (to - from) / length;
    }
}

/* Raises a zone's damage in the current burst to given. */
static void damage_zone(PC_DAMAGE *d, int zone, float given)
{
    const float added = fmaxf(given - d->burst[zone], 0.0f);

    d->quiet[zone] = 0.0f;
    d->burst[zone] += added;
    d->zones[zone] = fminf(d->zones[zone] + added, 1.0f);
    d->engine = fminf(d->engine + added * (zone == PC_ZONE_FRONT
                                               ? FRONT_TO_ENGINE
                                               : SIDE_TO_ENGINE),
                      1.0f);
}

PC_DAMAGE_ZONE pc_add_damage(PC_DAMAGE *d, const PC_POLYGON *shape,
                             const PC_VEC2 from, const PC_VEC2 to,
                             float severity)
{
    float shares[PC_DAMAGE_ZONES] = {0.0f};
    float total = 0.0f;
    int most = 0, i;
    PC_VEC2 a, b;

    to_vehicle(shape, from, a);
    to_vehicle(shape, to, b);
    share_segment(pc_fleet[d->kind].cut, a, b, shares);

    if (d->window <= 0.0f) {
        d->window = CRASH_TIME;
    }
    for (i = 0; i < PC_DAMAGE_ZONES; i++) {
        most = shares[i] > shares[most] ? i : most;
        d->taken[i] += severity * shares[i];
        total += d->taken[i];
    }
    /* The harmless part is taken once from the whole crash, not per contact. */
    for (i = 0; i < PC_DAMAGE_ZONES && total > HARMLESS; i++) {
        if (d->taken[i] > 0.0f) {
            damage_zone(d, i, (total - HARMLESS) / FULL_DAMAGE *
                                  d->taken[i] / total);
        }
    }
    return (PC_DAMAGE_ZONE)most;
}
