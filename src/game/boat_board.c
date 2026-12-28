/*
 * The player gets on a boat beside his van, and off it beside land. The van
 * goes with him: aboard, PC_WORLD.car is the boat, and where he leaves it the
 * van stands again.
 */
#include <math.h>

#include "pc/collision.h"

#include "boat_internal.h"
#include "world_internal.h"

#define REACH 60.0f       /* px from the van's middle to the boat's side */
#define SLOW 3.0f         /* m/s, his, */
#define APART 5.0f        /* and between the two */
#define FIRST_RING 24.0f  /* px from the boat's middle, where land is sought */
#define NEXT_RING 6.0f
#define PAST_HULL 90.0f   /* px, beyond half its length */
#define ALONG_RING 4.0f   /* px: a pier is only some 10 wider than the van, */
#define HEADINGS 24       /* and it must stand nearly along it */
#define TRAFFIC_ROOM 100.0f /* px, middle to middle: it has to brake */
#define LEVEL 4.0f        /* px that the ground under it may differ */

static bool board(PC_WORLD *w)
{
    PC_PLAYER *p = &w->players[0];
    PC_BOATS *boats = &w->boats;
    PC_VEC2 mine, its;
    float nearest = REACH;
    int i, found = -1;
    PC_BOAT *b;

    pc_get_boat_velocity(&p->car, mine);
    if (hypotf(mine[0], mine[1]) > SLOW * _PC_BOAT_PPM ||
        _pc_is_airborne(w)) {
        return false;
    }
    for (i = 0; i < boats->count; i++) {
        const PC_POLYGON *hull = &boats->items[i].vehicle.collider;
        /* From the deck of a clear span there is no way down to it. */
        const bool reached =
            boats->items[i].kind < PC_BOAT_CARGO &&
            (pc_is_player_low(w) ||
             !pc_has_span(&w->heights, hull->center[0], hull->center[1]));
        const float away =
            reached ? _pc_get_shape_distance(hull, p->car.collider.center)
                    : 1e6f;

        pc_get_boat_velocity(&boats->items[i].vehicle, its);
        if (away < nearest && hypotf(its[0] - mine[0], its[1] - mine[1]) <
                                  APART * _PC_BOAT_PPM) {
            nearest = away;
            found = i;
        }
    }
    if (found < 0) {
        return false;
    }
    b = &boats->items[found];
    b->state = PC_BOAT_BOARDED;
    p->aboard = found + 1;
    p->van = p->handling;
    _pc_get_boat_handling(&p->handling, (PC_BOAT_KIND)b->kind);
    p->car = b->vehicle;
    p->car_z = -w->heights.drop;
    p->car_vz = 0.0f;
    p->sea_steps = 0;

    return true;
}

void _pc_drop_boat(PC_WORLD *w)
{
    PC_PLAYER *p = &w->players[0];
    PC_BOAT *b;

    if (p->aboard == 0) {
        return;
    }
    b = &w->boats.items[p->aboard - 1];
    b->state = PC_BOAT_MOORED;
    b->vehicle = p->car;
    b->vehicle.velocity[0] = b->vehicle.velocity[1] = 0.0f;
    b->vehicle.angular_velocity = 0.0;
    p->handling = p->van;
    p->aboard = 0;
}

/* Dry, level ground under all of the van, and nothing on it, nor a boat. */
static bool has_room(const PC_WORLD *w, const PC_VEC2 at, const PC_VEC2 way)
{
    const PC_PLAYER *p = &w->players[0];
    const PC_TERRAIN_MAP map = pc_get_world_map(w);
    const PC_FLEET_VEHICLE *van = &pc_fleet[p->car_damage.kind];
    const float height = pc_get_height(&w->heights, at[0], at[1]);
    PC_VEHICLE stood;
    PC_VEC2 push;
    int i;

    for (i = 0; i < 15; i++) {
        const float along = ((float)(i % 5) / 4.0f - 0.5f) * van->length;
        const float side = ((float)(i / 5) / 2.0f - 0.5f) * van->width;
        const float x = at[0] + way[0] * along - way[1] * side;
        const float y = at[1] + way[1] * along + way[0] * side;

        /* Neither under a clear span nor up through it. */
        if (!_pc_is_ashore(w, &map, x, y) || pc_has_span(&w->heights, x, y) ||
            fabsf(pc_get_height(&w->heights, x, y) - height) > LEVEL) {
            return false;
        }
    }
    if (!_pc_is_place_open(w, _PC_PLAYER, at, way, TRAFFIC_ROOM)) {
        return false;
    }
    _pc_stand_vehicle(&stood, p->car_damage.kind, at, way);
    for (i = 0; i < w->boats.count; i++) { /* the one he leaves too */
        if (pc_collide_polygons(&stood.collider,
                                &w->boats.items[i].vehicle.collider, push)) {
            return false;
        }
    }
    return true;
}

/* The nearest place for the van, in rings around the boat. */
static bool find_land(const PC_WORLD *w, PC_VEC2 at, PC_VEC2 way)
{
    const PC_PLAYER *p = &w->players[0];
    const PC_TERRAIN_MAP map = pc_get_world_map(w);
    const PC_BOAT *b = &w->boats.items[p->aboard - 1];
    const float *middle = p->car.collider.center;
    const float last = pc_boats[b->kind].length / 2.0f + PAST_HULL;
    const float bow = p->car.collider.angle / 57.2957795f;
    float ring;
    int i, k;

    for (ring = FIRST_RING; ring <= last; ring += NEXT_RING) {
        const int ways = (int)(6.2831853f * ring / ALONG_RING);

        for (i = 0; i < ways; i++) {
            const float to = bow + 6.2831853f * (float)i / (float)ways;

            at[0] = middle[0] + cosf(to) * ring;
            at[1] = middle[1] + sinf(to) * ring;
            if (!_pc_is_ashore(w, &map, at[0], at[1])) {
                continue; /* cheaply: most are */
            }
            for (k = 0; k < HEADINGS; k++) {
                const float angle = bow + 3.1415927f * (float)k / HEADINGS;

                way[0] = cosf(angle);
                way[1] = sinf(angle);
                if (has_room(w, at, way)) {
                    return true;
                }
            }
        }
    }
    return false;
}

bool _pc_use_boat(PC_WORLD *w)
{
    PC_PLAYER *p = &w->players[0];
    PC_VEC2 at, way;

    if (p->aboard == 0) {
        return board(w);
    }
    if (pc_get_player_speed(w) <= SLOW * 3.6f && find_land(w, at, way)) {
        _pc_drop_boat(w);
        _pc_stand_vehicle(&p->car, p->car_damage.kind, at, way);
        p->car_z = pc_get_height(&w->heights, at[0], at[1]);
        p->car_vz = 0.0f;
    }
    return true;
}
