/* What a boat's pilot sees before it: other boats, and the player's car. */
#include <math.h>

#include "boat_internal.h"

#define SIDE 12.0f    /* px left clear on each side */
#define KEPT 30.0f    /* px to what is ahead, at least */
#define PASSING 48.0f /* px to the side: farther off is not beside it */
#define SLOWS 1.0f    /* m/s^2 that a boat counts on */
#define CRAWL 1.0f    /* m/s: it never stops, or could not turn away */
#define STANDS 1.5f   /* m/s: slower than that it is passed, not followed */

/* A boat's place and way, and how far ahead it looks. */
typedef struct LOOKOUT {
    const PC_BOAT *boat;
    PC_VEC2 way;
    float half_length, half_width, sight;
} LOOKOUT;

/* A shape from the boat's middle: px along its way, and to its right. */
typedef struct BOX {
    float near, far, left, right;
} BOX;

static BOX get_box(const LOOKOUT *l, const PC_POLYGON *shape)
{
    const float *at = l->boat->vehicle.collider.center;
    BOX b = {1e6f, -1e6f, 1e6f, -1e6f};
    int i;

    for (i = 0; i < shape->count; i++) {
        const float dx = shape->x[i] - at[0], dy = shape->y[i] - at[1];
        const float along = dx * l->way[0] + dy * l->way[1];
        const float side = dy * l->way[0] - dx * l->way[1];

        b.near = fminf(b.near, along);
        b.far = fmaxf(b.far, along);
        b.left = fminf(b.left, side);
        b.right = fmaxf(b.right, side);
    }
    return b;
}

/* One that goes the same way is followed; one that stands is passed. */
static _PC_BOAT_SIGHT look_at(const LOOKOUT *l, const PC_VEHICLE *other,
                              float *limit)
{
    const float *at = l->boat->vehicle.collider.center;
    const float *center = other->collider.center;
    float gap, ahead, side;
    PC_VEC2 velocity;
    BOX b;

    if (hypotf(center[0] - at[0], center[1] - at[1]) >
        l->sight + l->half_length + 100.0f) {
        return _PC_BOAT_CLEAR;
    }
    b = get_box(l, &other->collider);
    gap = b.near - l->half_length;
    side = fmaxf(b.left, -b.right) - l->half_width; /* < 0: before it */
    if (b.far < -l->half_length || gap > l->sight || side > PASSING) {
        return _PC_BOAT_CLEAR;
    }
    if (gap < 0.0f) {
        return _PC_BOAT_BESIDE;
    }
    if (side > SIDE) {
        return gap < KEPT ? _PC_BOAT_BESIDE : _PC_BOAT_CLEAR;
    }
    pc_get_boat_velocity(other, velocity);
    ahead = fmaxf((velocity[0] * l->way[0] + velocity[1] * l->way[1]) /
                      _PC_BOAT_PPM,
                  CRAWL);
    *limit = fminf(*limit, sqrtf(ahead * ahead +
                                 2.0f * SLOWS * fmaxf(gap - KEPT, 0.0f) /
                                     _PC_BOAT_PPM));
    return ahead < STANDS ? _PC_BOAT_BLOCKED : _PC_BOAT_CLEAR;
}

static _PC_BOAT_SIGHT get_worst(_PC_BOAT_SIGHT a, _PC_BOAT_SIGHT b)
{
    return a > b ? a : b;
}

_PC_BOAT_SIGHT _pc_look_from_boat(const PC_WORLD *w, int index, float *limit)
{
    const PC_BOATS *boats = &w->boats;
    const PC_BOAT *b = &boats->items[index];
    const PC_BOAT_LOOK *look = &pc_boats[b->kind];
    const float angle = b->vehicle.collider.angle / 57.2957795f;
    const float speed =
        b->vehicle.velocity[0] * b->vehicle.ppu / _PC_BOAT_PPM;
    const LOOKOUT l = {b,
                       {cosf(angle), sinf(angle)},
                       look->length / 2.0f,
                       look->width / 2.0f,
                       KEPT + 40.0f +
                           speed * speed / (2.0f * SLOWS) * _PC_BOAT_PPM};
    _PC_BOAT_SIGHT worst = _PC_BOAT_CLEAR;
    int i;

    /* All of them: under 200, for one boat in each half step. */
    for (i = 0; i < boats->count; i++) {
        if (i != index) {
            worst = get_worst(
                worst, look_at(&l, &boats->items[i].vehicle, limit));
        }
    }
    if (_pc_is_player_low(w) && !pc_is_aboard(w)) { /* else it is a boat */
        worst = get_worst(worst, look_at(&l, &w->car, limit));
    }
    return worst;
}
