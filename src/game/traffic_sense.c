/* What is in a vehicle's way, and how fast it may go because of it. */
#include <math.h>

#include "boat_internal.h"
#include "people_internal.h"
#include "world_internal.h"

#define HUNTING_BRAKING 80.0f /* pixels/s^2 */
#define HUNTING_SIGHT 800.0f /* pixels: it is faster than any road's speed */
#define SIDE_ROOM 2.0f  /* pixels left on each side */
#define KEPT 10.0f      /* pixels to what is ahead, when stopped */
#define KEPT_TIME 0.3f  /* s of travel more, when moving */
#define NEAR 60.0f      /* no body reaches farther from its center */

/* Where the polygon first covers the path, from its start; or _PC_NO_HIT. */
float _pc_sweep_path(const _PC_PIECE *pieces, int count, float from,
                     float half_width, const PC_POLYGON *shape,
                     const _PC_PIECE **hit)
{
    int i, k;

    for (i = 0; i < count; i++) {
        const _PC_PIECE *p = &pieces[i];
        const float first = fmaxf(from - p->start, 0.0f);
        float low = _PC_NO_HIT, high = -_PC_NO_HIT;
        float left = _PC_NO_HIT, right = -_PC_NO_HIT;

        for (k = 0; k < shape->count; k++) {
            const float dx = shape->x[k] - p->at[0];
            const float dy = shape->y[k] - p->at[1];
            const float along = dx * p->way[0] + dy * p->way[1];
            const float across = dy * p->way[0] - dx * p->way[1];

            low = fminf(low, along);
            high = fmaxf(high, along);
            left = fminf(left, across);
            right = fmaxf(right, across);
        }
        if (high >= first && low <= p->length && first <= p->length &&
            left < half_width && right > -half_width) {
            *hit = p;
            return p->start + fmaxf(low, first);
        }
    }
    return _PC_NO_HIT;
}

typedef struct LOOK {
    const _PC_MANNER *how;
    const PC_TRAFFIC_CAR *car;
    const _PC_PIECE *pieces;
    int count;
    float front, from, half_width, speed, sight;
    float allowed; /* the slowest so far */
} LOOK;

static bool is_in_sight(const LOOK *look, const PC_VEC2 center)
{
    const float *eye = look->car->vehicle.collider.center;
    const float dx = center[0] - eye[0], dy = center[1] - eye[1];

    return dx * dx + dy * dy < look->sight * look->sight;
}

/* Lowers the speed allowed so as to stop behind the shape, or follow it. */
static void look_at(LOOK *look, const PC_POLYGON *shape,
                    const PC_VEC2 velocity, float kept)
{
    const _PC_PIECE *hit = NULL;
    float gap, ahead;

    if (!is_in_sight(look, shape->center)) {
        return;
    }
    gap = _pc_sweep_path(look->pieces, look->count, look->from,
                         look->half_width, shape, &hit);
    if (hit == NULL) {
        return;
    }
    gap -= look->front + kept + look->how->kept_time * look->speed;
    ahead = fmaxf(velocity[0] * hit->way[0] + velocity[1] * hit->way[1], 0.0f);
    look->allowed = fminf(look->allowed,
                          _pc_get_firm_speed(look->how->braking, ahead, gap));
}

/* It does not brake for him, but for the harm: it hits him with ram. */
static void look_to_ram(LOOK *look, const PC_POLYGON *shape,
                        const PC_VEC2 velocity, float ram)
{
    const _PC_PIECE *hit = NULL;
    const float gap = _pc_sweep_path(look->pieces, look->count, look->from,
                                     look->half_width, shape, &hit);

    if (hit != NULL) {
        const float ahead =
            velocity[0] * hit->way[0] + velocity[1] * hit->way[1] + ram;

        look->allowed =
            fminf(look->allowed,
                  _pc_get_firm_speed(HUNTING_BRAKING, fmaxf(ahead, 0.0f),
                                     gap - look->front));
    }
}

/* The player also counts where he will be soon, unless he comes behind. */
static void look_at_player(LOOK *look, const PC_WORLD *w)
{
    const PC_POLYGON *own = &look->car->vehicle.collider;
    const float angle = own->angle / _PC_DEGREES;
    PC_POLYGON shape = w->car.collider;
    PC_BODY body;
    PC_VEC2 step;
    int i;

    if (_pc_is_player_below(w, own->center)) {
        return;
    }
    pc_load_vehicle_body(&body, &w->car, &w->handling);
    if (_pc_is_hunting(w, (int)(look->car - w->traffic.cars))) {
        look_to_ram(look, &shape, body.velocity, _pc_get_ram(w));
        return;
    }
    look_at(look, &shape, body.velocity, look->how->kept_player);
    if ((shape.center[0] - own->center[0]) * cosf(angle) +
            (shape.center[1] - own->center[1]) * sinf(angle) <
        0.0f) {
        return;
    }
    step[0] = 0.4f * body.velocity[0];
    step[1] = 0.4f * body.velocity[1];
    for (i = 0; i < 2; i++) {
        pc_translate_polygon(&shape, step);
        look_at(look, &shape, body.velocity, look->how->kept_player);
    }
}

float _pc_get_firm_speed(float braking, float ahead, float distance)
{
    return sqrtf(ahead * ahead + 2.0f * braking * fmaxf(distance, 0.0f));
}

float _pc_get_braking_speed(float ahead, float distance)
{
    return _pc_get_firm_speed(_PC_BRAKING, ahead, distance);
}

float _pc_get_sight(const PC_WORLD *w, int index)
{
    return _pc_is_hunting(w, index) ? HUNTING_SIGHT : _PC_SIGHT;
}

float _pc_get_braking(const PC_WORLD *w, int index)
{
    return _pc_is_hunting(w, index) ? HUNTING_BRAKING
           : w->traffic.cars[index].duty != PC_DUTY_NONE ? _PC_DUTY_BRAKING
                                                         : _PC_BRAKING;
}

float _pc_look_ahead(const PC_WORLD *w, int index, const _PC_PIECE *pieces,
                     int count)
{
    static const _PC_MANNER usual = {_PC_BRAKING, SIDE_ROOM, KEPT,  KEPT,
                                     KEPT,        KEPT_TIME, false, false};
    static const _PC_MANNER rash = {HUNTING_BRAKING, 1.0f, 5.0f,  5.0f,
                                    5.0f,            0.1f, false, false};

    return _pc_look_with(w, index, pieces, count,
                         _pc_is_hunting(w, index) ? &rash : &usual);
}

float _pc_look_with(const PC_WORLD *w, int index, const _PC_PIECE *pieces,
                    int count, const _PC_MANNER *how)
{
    const PC_TRAFFIC_CAR *car = &w->traffic.cars[index];
    const PC_FLEET_VEHICLE *size = &pc_fleet[car->kind];
    LOOK look = {how,
                 car,
                 pieces,
                 count,
                 size->length / 2.0f,
                 how->beside ? 0.0f : size->length / 2.0f,
                 size->width / 2.0f + how->side,
                 car->vehicle.velocity[0] * car->vehicle.ppu,
                 _pc_get_sight(w, index) + NEAR,
                 _PC_NO_HIT};
    int i;

    for (i = 0; i < w->traffic.count; i++) {
        const PC_HIT_REF ref = {PC_HIT_TRAFFIC, (int16_t)i};
        const bool duty = w->traffic.cars[i].duty != PC_DUTY_NONE;
        PC_WORLD_VEHICLE other;

        if (i != index && !(duty && how->blind) &&
            is_in_sight(&look, w->traffic.cars[i].vehicle.collider.center) &&
            pc_get_world_vehicle(w, ref, &other)) {
            look_at(&look, other.shape, other.velocity,
                    duty ? how->kept_duty : how->kept);
        }
    }
    for (i = 0; i < PC_WORLD_BODY_COUNT; i++) {
        look_at(&look, &w->bodies[i].shape, w->bodies[i].velocity, how->kept);
    }
    for (i = 0; i < w->parked_count; i++) {
        look_at(&look, &w->parked[i].shape, w->parked[i].velocity, how->kept);
    }
    look_at_player(&look, w);

    return fminf(look.allowed, _pc_see_people(w, index, pieces, count));
}
