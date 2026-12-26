/*
 * The player's car on the heights: it falls off a wall, slides down sand and
 * ramps, and cannot climb a wall from below.
 */
#include <math.h>

#include "pc/body.h"
#include "pc/timestep.h"
#include "pc/vehicle_body.h"

#include "world_internal.h"

#define GRAVITY 88.0f /* pixels/s2: 9 pixels are a metre */
#define STEP_UP 2.0f  /* more than this above the car is a wall */

/* True while the car is off the ground: nothing then pushes its tyres. */
bool _pc_is_airborne(const PC_WORLD *w)
{
    return w->heights.drop > 0.0f &&
           w->car_z > pc_get_height(&w->heights, w->car.collider.center[0],
                                    w->car.collider.center[1]) + STEP_UP;
}

static bool is_higher(const PC_WORLD *w, float x, float y)
{
    return pc_get_height(&w->heights, x, y) > w->car_z + STEP_UP + 2.0f;
}

/*
 * Whether the move from before drives into a wall. A car that fell may land
 * with a part still over the land: only what goes higher than it was counts,
 * so that it can always drive away.
 */
static bool hits_wall(const PC_WORLD *w, const PC_VEHICLE *before)
{
    const PC_POLYGON *p = &w->car.collider, *old = &before->collider;
    int i;

    if (is_higher(w, p->center[0], p->center[1])) {
        return true;
    }
    for (i = 0; i < p->count; i++) {
        if (is_higher(w, p->x[i], p->y[i]) &&
            !is_higher(w, old->x[i], old->y[i])) {
            return true;
        }
    }
    return false;
}

/*
 * On a ramp, or just past its foot, where the front is already up it: the
 * car's middle may be half a car's length out.
 */
static bool is_at_ramp(const PC_WORLD *w)
{
    const PC_POLYGON *p = &w->car.collider;
    float reach = 0.0f;
    int i;

    for (i = 0; i < p->count; i++) {
        reach = fmaxf(reach, hypotf(p->x[i] - p->center[0],
                                    p->y[i] - p->center[1]));
    }
    for (i = 0; i < w->heights.ramp_count; i++) {
        const PC_RAMP *r = &w->heights.ramps[i];
        const float dx = p->center[0] - r->top[0];
        const float dy = p->center[1] - r->top[1];
        const float down = dx * r->axis[0] + dy * r->axis[1];
        const float across = dy * r->axis[0] - dx * r->axis[1];

        if (down >= 0.0f && down <= r->length + reach &&
            fabsf(across) <= r->half_width + (r->sand ? reach : 0.0f)) {
            return true;
        }
    }
    return false;
}

/* Back where it was, turned as it was, bouncing off softly. */
static void put_back(PC_WORLD *w, const PC_VEHICLE *before)
{
    PC_VEHICLE *car = &w->car;

    car->chassis = before->chassis;
    car->collider = before->collider;
    car->velocity[0] = -0.2f * before->velocity[0];
    car->velocity[1] = -0.2f * before->velocity[1];
    car->angular_velocity = 0.0;
}

void _pc_step_fall(PC_WORLD *w, const PC_HANDLING *handling, float dt,
                   const PC_VEHICLE *before)
{
    const float *at = w->car.collider.center;
    const float ground = pc_get_height(&w->heights, at[0], at[1]);
    const bool airborne = w->car_z > ground + STEP_UP;
    PC_BODY loaded, body;

    if (w->heights.drop <= 0.0f) {
        return;
    }
    pc_load_vehicle_body(&loaded, &w->car, handling);
    body = loaded;
    if (airborne) { /* carried on by its own speed alone */
        pc_translate_polygon(&body.shape,
                             (PC_VEC2){body.velocity[0] * dt,
                                       body.velocity[1] * dt});
    } else {
        PC_VEC2 downhill;

        pc_get_slope(&w->heights, at[0], at[1], downhill);
        body.velocity[0] += downhill[0] * GRAVITY * dt;
        body.velocity[1] += downhill[1] * GRAVITY * dt;
    }
    pc_store_vehicle_body(&body, &loaded, &w->car, handling);

    /* Below the land it may not drive into a wall. */
    if (w->car_z < -STEP_UP && !is_at_ramp(w) && hits_wall(w, before)) {
        put_back(w, before);
    }

    if (airborne) {
        w->car_vz -= GRAVITY * dt;
        w->car_z += w->car_vz * dt;
    }
    if (!airborne || w->car_z <= ground) {
        w->car_z = fmaxf(pc_get_height(&w->heights, at[0], at[1]), ground);
        if (!airborne) {
            w->car_z = pc_get_height(&w->heights, at[0], at[1]);
        }
        w->car_vz = 0.0f;
    }
}
