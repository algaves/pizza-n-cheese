/* What is in a vehicle's way, and how fast it may go because of it. */
#include <math.h>

#include "people_internal.h"
#include "world_internal.h"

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
    const PC_TRAFFIC_CAR *car;
    const _PC_PIECE *pieces;
    int count;
    float front, half_width, speed;
    float allowed; /* the slowest so far */
} LOOK;

static bool is_in_sight(const LOOK *look, const PC_VEC2 center)
{
    const float *eye = look->car->vehicle.collider.center;
    const float dx = center[0] - eye[0], dy = center[1] - eye[1];

    return dx * dx + dy * dy < (_PC_SIGHT + NEAR) * (_PC_SIGHT + NEAR);
}

/* Lowers the speed allowed so as to stop behind the shape, or follow it. */
static void look_at(LOOK *look, const PC_POLYGON *shape,
                    const PC_VEC2 velocity)
{
    const _PC_PIECE *hit = NULL;
    float gap, ahead;

    if (!is_in_sight(look, shape->center)) {
        return;
    }
    gap = _pc_sweep_path(look->pieces, look->count, look->front,
                         look->half_width, shape, &hit);
    if (hit == NULL) {
        return;
    }
    gap -= look->front + KEPT + KEPT_TIME * look->speed;
    ahead = fmaxf(velocity[0] * hit->way[0] + velocity[1] * hit->way[1], 0.0f);
    look->allowed = fminf(look->allowed, _pc_get_braking_speed(ahead, gap));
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

    pc_load_vehicle_body(&body, &w->car, &w->handling);
    look_at(look, &shape, body.velocity);
    if ((shape.center[0] - own->center[0]) * cosf(angle) +
            (shape.center[1] - own->center[1]) * sinf(angle) <
        0.0f) {
        return;
    }
    step[0] = 0.4f * body.velocity[0];
    step[1] = 0.4f * body.velocity[1];
    for (i = 0; i < 2; i++) {
        pc_translate_polygon(&shape, step);
        look_at(look, &shape, body.velocity);
    }
}

float _pc_get_braking_speed(float ahead, float distance)
{
    return sqrtf(ahead * ahead + 2.0f * _PC_BRAKING * fmaxf(distance, 0.0f));
}

float _pc_look_ahead(const PC_WORLD *w, int index, const _PC_PIECE *pieces,
                     int count)
{
    const PC_TRAFFIC_CAR *car = &w->traffic.cars[index];
    const PC_FLEET_VEHICLE *size = &pc_fleet[car->kind];
    LOOK look = {car,
                 pieces,
                 count,
                 size->length / 2.0f,
                 size->width / 2.0f + SIDE_ROOM,
                 car->vehicle.velocity[0] * car->vehicle.ppu,
                 _PC_NO_HIT};
    int i;

    for (i = 0; i < w->traffic.count; i++) {
        const PC_HIT_REF ref = {PC_HIT_TRAFFIC, (int16_t)i};
        PC_WORLD_VEHICLE other;

        if (i != index &&
            is_in_sight(&look, w->traffic.cars[i].vehicle.collider.center) &&
            pc_get_world_vehicle(w, ref, &other)) {
            look_at(&look, other.shape, other.velocity);
        }
    }
    for (i = 0; i < PC_WORLD_BODY_COUNT; i++) {
        look_at(&look, &w->bodies[i].shape, w->bodies[i].velocity);
    }
    for (i = 0; i < w->parked_count; i++) {
        look_at(&look, &w->parked[i].shape, w->parked[i].velocity);
    }
    look_at_player(&look, w);

    return fminf(look.allowed, _pc_see_people(w, index, pieces, count));
}
