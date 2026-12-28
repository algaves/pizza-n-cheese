/*
 * What a boat's pilot sees on the way ahead, bends and all: other boats, and
 * the player's car on the water. What lies beside the way does not count.
 */
#include <math.h>

#include "boat_internal.h"

#define SIDE 12.0f    /* px kept clear on each side of the way */
#define ROOM 14.0f    /* px left to what it passes */
#define KEPT 30.0f    /* px to what is ahead, at least */
#define SLOWS 1.0f    /* m/s^2 that a boat counts on */
#define CRAWL 1.0f    /* m/s: it never stops, or could not turn away */
#define PASSES 2.5f   /* m/s, once it has moved over */
#define STANDS 1.5f   /* m/s: slower than that it is passed, not followed */

float _pc_get_shape_distance(const PC_POLYGON *p, const PC_VEC2 at)
{
    float nearest = 1e6f;
    int i;

    for (i = 0; i < p->count; i++) {
        const int j = (i + 1) % p->count;
        const float dx = p->x[j] - p->x[i], dy = p->y[j] - p->y[i];
        const float x = at[0] - p->x[i], y = at[1] - p->y[i];
        const float t = fmaxf(
            fminf((x * dx + y * dy) / fmaxf(dx * dx + dy * dy, 1e-3f), 1.0f),
            0.0f);

        nearest = fminf(nearest, hypotf(x - t * dx, y - t * dy));
    }
    return nearest;
}

/*
 * The first place of the way, from the boat's stern to sight px ahead, that the
 * shape is on: px from the boat's middle, or false if it is on none.
 */
static bool find_on_way(const PC_WORLD *w, const PC_BOAT *b,
                        const PC_POLYGON *shape, float sight, float *ahead,
                        int *index)
{
    const PC_BOAT_LOOK *look = &pc_boats[b->kind];
    const PC_SEA_ROUTE *r = &w->boats.routes[b->route];
    const float reach = look->width / 2.0f + SIDE;
    const int here = (int)(b->along / PC_SEA_STEP);
    const int behind = (int)(look->length / 2.0f / PC_SEA_STEP) + 1;
    const int last = (int)(sight / PC_SEA_STEP);
    float longest = 0.0f;
    int i;

    for (i = 0; i < shape->count; i++) {
        longest = fmaxf(longest, hypotf(shape->x[i] - shape->center[0],
                                        shape->y[i] - shape->center[1]));
    }
    for (i = -behind; i <= last; i++) {
        const PC_SEA_PLACE *p = _pc_get_sea_place(r, here + i);
        const PC_VEC2 at = {p->x, p->y};

        if (hypotf(at[0] - shape->center[0], at[1] - shape->center[1]) <
                longest + reach &&
            _pc_get_shape_distance(shape, at) < reach) {
            *ahead = (float)i * PC_SEA_STEP;
            *index = here + i;
            return true;
        }
    }
    return false;
}

/* The unit vector along the way at a place. */
static void get_way(const PC_SEA_ROUTE *r, int index, PC_VEC2 way)
{
    const PC_SEA_PLACE *a = _pc_get_sea_place(r, index);
    const PC_SEA_PLACE *b = _pc_get_sea_place(r, index + 1);
    const float length = fmaxf(hypotf(b->x - a->x, b->y - a->y), 1e-3f);

    way[0] = (b->x - a->x) / length;
    way[1] = (b->y - a->y) / length;
}

/* How far to move over to pass the shape, by the nearer side; > 0 right. */
static float get_aside(const PC_BOAT *b, const PC_POLYGON *shape,
                       const PC_SEA_PLACE *at, const PC_VEC2 way)
{
    const float room = pc_boats[b->kind].width / 2.0f + ROOM;
    float left = 1e6f, right = -1e6f, aside;
    int i;

    for (i = 0; i < shape->count; i++) {
        const float side = (shape->y[i] - at->y) * way[0] -
                           (shape->x[i] - at->x) * way[1];

        left = fminf(left, side);
        right = fmaxf(right, side);
    }
    /* Whole pixels: dead ahead it is always to the right. */
    aside = floorf(right + room) <= floorf(room - left) + 1.0f ? right + room
                                                               : left - room;
    return fmaxf(fminf(aside, _PC_BOAT_ASIDE), -_PC_BOAT_ASIDE);
}

static void look_at(const PC_WORLD *w, const PC_BOAT *b,
                    const PC_VEHICLE *other, float sight, _PC_BOAT_VIEW *view)
{
    const float *at = b->vehicle.collider.center;
    const float *center = other->collider.center;
    const PC_SEA_ROUTE *r = &w->boats.routes[b->route];
    float ahead, gap, speed, slowest;
    PC_VEC2 velocity, way;
    int index;

    if (hypotf(center[0] - at[0], center[1] - at[1]) > sight + 200.0f ||
        !find_on_way(w, b, &other->collider, sight, &ahead, &index)) {
        return;
    }
    gap = ahead - pc_boats[b->kind].length / 2.0f;
    if (gap < 0.0f) {
        view->beside = true;
        return;
    }
    get_way(r, index, way);
    pc_get_boat_velocity(other, velocity);
    speed = (velocity[0] * way[0] + velocity[1] * way[1]) / _PC_BOAT_PPM;
    if (speed < STANDS && gap < view->gap) { /* the nearest says where to */
        view->gap = gap;
        view->aside = get_aside(b, &other->collider,
                                _pc_get_sea_place(r, index), way);
        view->blocked = true;
    }
    slowest = speed < STANDS && fabsf(b->aside - view->aside) < 4.0f ? PASSES
                                                                     : CRAWL;
    speed = fmaxf(speed, slowest);
    view->limit = fminf(view->limit,
                        sqrtf(speed * speed +
                              2.0f * SLOWS * fmaxf(gap - KEPT, 0.0f) /
                                  _PC_BOAT_PPM));
}

void _pc_look_from_boat(const PC_WORLD *w, int index, _PC_BOAT_VIEW *view)
{
    const PC_PLAYER *p = &w->players[0];
    const PC_BOATS *boats = &w->boats;
    const PC_BOAT *b = &boats->items[index];
    const float speed =
        b->vehicle.velocity[0] * b->vehicle.ppu / _PC_BOAT_PPM;
    const float sight = pc_boats[b->kind].length / 2.0f + KEPT + 40.0f +
                        speed * speed / (2.0f * SLOWS) * _PC_BOAT_PPM;
    int i;

    view->limit = _PC_BOAT_CRUISE * pc_boats[b->kind].top;
    view->gap = 1e6f;
    view->aside = 0.0f;
    view->blocked = view->beside = false;
    /* All of them: under 200, and one boat looks in each half step. */
    for (i = 0; i < boats->count; i++) {
        if (i != index) {
            look_at(w, b, &boats->items[i].vehicle, sight, view);
        }
    }
    if (pc_is_player_low(w, p) &&
        !pc_is_aboard(p)) { /* else it is a boat */
        look_at(w, b, &p->car, sight, view);
    }
}
