/*
 * The player's car on the heights: gravity pulls it off a wall and down sand
 * and ramps, a climb it leaves fast throws it into the air, and it cannot drive
 * up a wall from below.
 */
#include <math.h>

#include "pc/body.h"
#include "pc/timestep.h"
#include "pc/vehicle_body.h"

#include "world_internal.h"

#define GRAVITY 88.0f /* pixels/s2: 9 pixels are a metre */
#define STEP_UP 2.0f  /* more than this above the car is a wall */
#define STEEPEST 0.3f /* the most of its speed a climb turns upward */
#define DEGREES 57.2957795f /* in a radian */

/* The height of what is under the car, which may itself be under a span. */
static float get_ground(const PC_WORLD *w, const PC_PLAYER *p, const PC_VEC2 at)
{
    return pc_get_world_height(w, at[0], at[1], pc_is_player_low(w, p));
}

/* True while the car is off the ground: nothing then pushes its tyres. */
bool _pc_is_airborne(const PC_WORLD *w, const PC_PLAYER *p)
{
    return w->heights.drop > 0.0f &&
           p->car_z > get_ground(w, p, p->car.collider.center) + STEP_UP;
}

/* A mound is no wall, from any side. */
static bool is_higher(const PC_WORLD *w, const PC_PLAYER *p, float x, float y)
{
    float along;
    const PC_RAMP *r = pc_find_ramp(&w->heights, x, y, &along);

    if (r != NULL && r->sand) {
        return false;
    }
    return get_ground(w, p, (PC_VEC2){x, y}) >
           p->car_z + STEP_UP + 2.0f;
}

/*
 * Whether the move from before drives into a wall. A car that fell may land
 * with a part still over the land: only what goes higher than it was counts,
 * so that it can always drive away.
 */
static bool hits_wall(const PC_WORLD *w, const PC_PLAYER *player,
                      const PC_VEHICLE *before)
{
    const PC_POLYGON *p = &player->car.collider, *old = &before->collider;
    int i;

    if (is_higher(w, player, p->center[0], p->center[1])) {
        return true;
    }
    for (i = 0; i < p->count; i++) {
        if (is_higher(w, player, p->x[i], p->y[i]) &&
            !is_higher(w, player, old->x[i], old->y[i])) {
            return true;
        }
    }
    return false;
}

/*
 * On a ramp, or just past its foot, where the front is already up it: the
 * car's middle may be half a car's length out.
 */
static bool is_at_ramp(const PC_WORLD *w, const PC_PLAYER *player)
{
    const PC_POLYGON *p = &player->car.collider;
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
            fabsf(across) <= r->half_width) {
            return true;
        }
    }
    return false;
}

/*
 * Whether the car's middle came in through the side of a built ramp, from
 * below it: that side is a wall too.
 */
static bool enters_side(const PC_WORLD *w, const PC_PLAYER *p,
                        const PC_VEHICLE *before)
{
    const float *at = p->car.collider.center,
                *was = before->collider.center;
    float along;
    const PC_RAMP *r = pc_find_ramp(&w->heights, at[0], at[1], &along);

    return r != NULL && !r->sand && is_higher(w, p, at[0], at[1]) &&
           pc_find_ramp(&w->heights, was[0], was[1], &along) != r;
}

/* Back where it was, turned as it was, bouncing off softly. */
static void put_back(PC_PLAYER *p, const PC_VEHICLE *before)
{
    PC_VEHICLE *car = &p->car;

    car->chassis = before->chassis;
    car->collider = before->collider;
    car->velocity[0] = -0.2f * before->velocity[0];
    car->velocity[1] = -0.2f * before->velocity[1];
    car->angular_velocity = 0.0;
}

/*
 * Up and down, after the move. On the ground the car rises and falls as fast
 * as the ground under it does, so that where a climb ends it flies on.
 */
static void step_height(PC_WORLD *w, PC_PLAYER *p, const PC_HANDLING *handling,
                        float dt)
{
    const float *at = p->car.collider.center;
    float ground;

    p->car_vz -= GRAVITY * dt;
    p->car_z += p->car_vz * dt;
    ground = get_ground(w, p, at);
    if (p->car_z <= ground) {
        PC_BODY body;
        PC_VEC2 downhill;

        pc_load_vehicle_body(&body, &p->car, handling);
        pc_get_slope(&w->heights, at[0], at[1], pc_is_player_low(w, p),
                     downhill);
        p->car_z = ground;
        /*
         * From the slope, not the last step: a wall's edge would throw it. No
         * steeper than a ramp: a mound's side would throw it sky high.
         */
        p->car_vz = fminf(-(downhill[0] * body.velocity[0] +
                            downhill[1] * body.velocity[1]),
                          STEEPEST * hypotf(body.velocity[0],
                                            body.velocity[1]));
    }
}

void _pc_step_fall(PC_WORLD *w, PC_PLAYER *p, const PC_HANDLING *handling,
                   float dt, const PC_VEHICLE *before)
{
    const float *at = p->car.collider.center;
    /*
     * As world_step saw it, from before the drive: else what the drive carried
     * off the ground would move a second time.
     */
    const bool airborne =
        p->car_z > get_ground(w, p, before->collider.center) + STEP_UP;
    PC_BODY loaded, body;

    if (w->heights.drop <= 0.0f) {
        return;
    }
    pc_load_vehicle_body(&loaded, &p->car, handling);
    body = loaded;
    if (airborne) { /* carried on by its own speed and spin alone */
        pc_translate_polygon(&body.shape,
                             (PC_VEC2){body.velocity[0] * dt,
                                       body.velocity[1] * dt});
        pc_set_polygon_angle(&body.shape,
                             body.shape.angle +
                                 body.angular_velocity * DEGREES * dt);
    } else if (p->car_z < 0.0f) { /* the land is flat */
        PC_VEC2 downhill;

        pc_get_slope(&w->heights, at[0], at[1], pc_is_player_low(w, p),
                     downhill);
        body.velocity[0] += downhill[0] * GRAVITY * dt;
        body.velocity[1] += downhill[1] * GRAVITY * dt;
    }
    pc_store_vehicle_body(&body, &loaded, &p->car, handling);

    /* Below the land it may not drive into a wall. */
    if (p->car_z < -STEP_UP &&
        ((!is_at_ramp(w, p) && hits_wall(w, p, before)) ||
         enters_side(w, p, before))) {
        put_back(p, before);
    }
    step_height(w, p, handling, dt);
}
