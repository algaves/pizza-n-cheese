/* Puts the traffic on its lanes, clear of everything. */
#include <math.h>
#include <string.h>

#include "world_internal.h"

#define LANE_START 40.0f /* pixels it is kept from a lane's ends */
#define LANE_END 60.0f
#define ROOM 70.0f /* pixels between the middles of two vehicles */
#define TRIES 200  /* per vehicle, then there is one less */
#define PLAIN 5    /* one in so many is a delivery vehicle */

static bool is_far(const PC_VEC2 a, const PC_VEC2 b, float room)
{
    return hypotf(a[0] - b[0], a[1] - b[1]) > room;
}

static bool is_free(const PC_WORLD *w, int index, const PC_VEC2 place)
{
    int i;

    for (i = 0; i < w->traffic.count; i++) {
        if (i != index &&
            !is_far(place, w->traffic.cars[i].vehicle.collider.center, ROOM)) {
            return false;
        }
    }
    for (i = 0; i < PC_WORLD_BODY_COUNT; i++) {
        /* The wall is much larger, but no road goes near it. */
        if (!is_far(place, w->bodies[i].shape.center, ROOM)) {
            return false;
        }
    }
    for (i = 0; i < w->parked_count; i++) {
        const PC_POLYGON *shape = &w->parked[i].shape;
        const float half = pc_fleet[w->parked_damage[i].kind].width / 2.0f;

        /* Beside it in a bay is not in the way. */
        if (!is_far(place, shape->center, 2.0f * half + 4.0f)) {
            return false;
        }
    }
    return is_far(place, w->car.collider.center, ROOM);
}

/* A place on a lane, any pixel of any of them as likely. */
static int choose_place(const PC_TRAFFIC_MAP *map, uint32_t *random,
                        float *along)
{
    float total = 0.0f, chosen;
    int i;

    for (i = 0; i < map->lane_count; i++) {
        total += fmaxf(map->tracks[i].length - LANE_START - LANE_END, 0.0f);
    }
    chosen = total * (float)_pc_get_random(random) / 65536.0f;
    for (i = 0; i < map->lane_count - 1; i++) {
        const float room =
            fmaxf(map->tracks[i].length - LANE_START - LANE_END, 0.0f);

        if (chosen < room) {
            break;
        }
        chosen -= room;
    }
    *along = LANE_START + chosen;

    return i;
}

static void place_car(PC_WORLD *w, int index, int lane, float along)
{
    PC_TRAFFIC_CAR *car = &w->traffic.cars[index];
    const PC_TRAFFIC_MAP *map = &w->traffic.map;
    const PC_FLEET_VEHICLE *size = &pc_fleet[car->kind];
    PC_VEHICLE *v = &car->vehicle;
    PC_POLYGON shape;
    PC_VEC2 at, way;
    float angle;

    pc_get_track_point(map, lane, along, at, way);
    angle = atan2f(way[1], way[0]) * _PC_DEGREES;
    pc_init_rectangle_polygon(&shape, size->length, size->width);
    pc_init_vehicle(v, 1.2, 15.0, &shape);
    v->chassis.position[0] = at[0] / v->ppu;
    v->chassis.position[1] = at[1] / v->ppu;
    v->chassis.angle = -angle;
    pc_set_polygon_position(&v->collider, at);
    pc_set_polygon_angle(&v->collider, angle);
    _pc_start_route(map, car, lane, along);
    /* Already moving, but able to stop at the lane's end. */
    car->target_speed = fminf(
        map->points[map->tracks[lane].first].speed,
        _pc_get_braking_speed(0.0f, map->tracks[lane].length - along -
                                        size->length));
    v->velocity[0] = car->target_speed / v->ppu;
}

void _pc_add_traffic(PC_WORLD *w, const PC_LEVEL *level,
                     const PC_ROAD_NETWORK *network)
{
    PC_TRAFFIC *t = &w->traffic;
    uint32_t random = 1;
    int i, tries;

    t->count = 0;
    if (level->traffic_count == 0 ||
        !pc_build_traffic_map(&t->map, network)) {
        return;
    }
    for (i = 0; i < level->traffic_count; i++) {
        PC_TRAFFIC_CAR *car = &t->cars[t->count];

        car->random = _pc_get_random(&random);
        car->kind = i % PLAIN == PLAIN - 1
                        ? (PC_FLEET_KIND)(PC_FLEET_DELIVERY_A + i / PLAIN % 3)
                        : PC_FLEET_SEDAN;
        car->paint = car->kind == PC_FLEET_SEDAN ? 1 + i % (PC_PAINTS - 1) : 0;
        for (tries = 0; tries < TRIES; tries++) {
            PC_VEC2 at, way;
            float along;
            const int lane = choose_place(&t->map, &random, &along);

            pc_get_track_point(&t->map, lane, along, at, way);
            if (along < t->map.tracks[lane].length - LANE_END + 1.0f &&
                is_free(w, -1, at)) {
                place_car(w, t->count, lane, along);
                pc_init_damage(&w->traffic_damage[t->count], car->kind);
                t->count++;
                break;
            }
        }
    }
}
