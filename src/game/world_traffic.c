/* Puts the traffic on its lanes, clear of everything. */
#include <math.h>

#include "world_internal.h"

#define HALF_LENGTH 25.0f /* of the largest vehicle */
#define HALF_WIDTH 10.0f
#define ROOM 70.0f /* pixels between the middles of two vehicles */
#define TRIES 200  /* per vehicle, then there is one less */
#define OUT_OF_SIGHT 900.0f /* pixels from the camera's place */
#define WAITED 7200         /* steps standing: no queue takes as long */
#define PLAIN 5    /* one in so many is a delivery vehicle */
#define AMBULANCE 17 /* the one vehicle that is it */

static bool is_far(const PC_VEC2 a, const PC_VEC2 b, float room)
{
    return hypotf(a[0] - b[0], a[1] - b[1]) > room;
}

/* True if the largest vehicle would touch a building or a tree there. */
static bool is_obstructed(const PC_WORLD *w, const PC_VEC2 place,
                          const PC_VEC2 way)
{
    const _PC_PIECE under = {{place[0] - way[0] * HALF_LENGTH,
                              place[1] - way[1] * HALF_LENGTH},
                             {way[0], way[1]},
                             0.0f,
                             2.0f * HALF_LENGTH,
                             0.0f};
    PC_HIT_REF refs[_PC_MAX_OBSTACLES];
    const int count = _pc_find_obstacles(w, place, HALF_LENGTH + HALF_WIDTH,
                                         refs, _PC_MAX_OBSTACLES);
    const _PC_PIECE *hit = NULL;
    int i;

    for (i = 0; i < count && hit == NULL; i++) {
        PC_BODY body;

        _pc_get_obstacle(w, refs[i], &body);
        _pc_sweep_path(&under, 1, 0.0f, HALF_WIDTH, &body.shape, &hit);
    }
    return hit != NULL;
}

bool _pc_is_place_open(const PC_WORLD *w, int index, const PC_VEC2 place,
                       const PC_VEC2 way, float room)
{
    int i;

    for (i = 0; i < w->traffic.count; i++) {
        if (i != index &&
            !is_far(place, w->traffic.cars[i].vehicle.collider.center, room)) {
            return false;
        }
    }
    for (i = 0; i < PC_WORLD_BODY_COUNT; i++) {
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
    return (index == _PC_PLAYER ||
            is_far(place, w->car.collider.center, ROOM)) &&
           !is_obstructed(w, place, way);
}

/*
 * A place on a lane, any pixel of any of them as likely; -1 if something else
 * than the vehicle index is there.
 */
static int choose_place(const PC_WORLD *w, int index, uint32_t *random,
                        float *along)
{
    const PC_TRAFFIC_MAP *map = &w->traffic.map;
    float total = 0.0f, chosen;
    PC_VEC2 at, way;
    int i;

    for (i = 0; i < map->lane_count; i++) {
        total += fmaxf(map->tracks[i].length - _PC_LANE_START - _PC_LANE_END, 0.0f);
    }
    chosen = total * (float)_pc_get_random(random) / 65536.0f;
    for (i = 0; i < map->lane_count - 1; i++) {
        const float room =
            fmaxf(map->tracks[i].length - _PC_LANE_START - _PC_LANE_END, 0.0f);

        if (chosen < room) {
            break;
        }
        chosen -= room;
    }
    *along = _PC_LANE_START + chosen;
    if (*along > map->tracks[i].length - _PC_LANE_END + 1.0f) {
        return -1;
    }
    pc_get_track_point(map, i, *along, at, way);

    return _pc_is_place_open(w, index, at, way, ROOM) ? i : -1;
}

void _pc_stand_vehicle(PC_VEHICLE *v, PC_FLEET_KIND kind, const PC_VEC2 at,
                       const PC_VEC2 way)
{
    const PC_FLEET_VEHICLE *size = &pc_fleet[kind];
    const float angle = atan2f(way[1], way[0]) * _PC_DEGREES;
    PC_VEC2 place = {at[0], at[1]};
    PC_POLYGON shape;

    pc_init_rectangle_polygon(&shape, size->length, size->width);
    pc_init_vehicle(v, 1.2, 15.0, &shape);
    v->chassis.position[0] = at[0] / v->ppu;
    v->chassis.position[1] = at[1] / v->ppu;
    v->chassis.angle = -angle;
    pc_set_polygon_position(&v->collider, place);
    pc_set_polygon_angle(&v->collider, angle);
}

static void place_car(PC_WORLD *w, int index, int lane, float along)
{
    PC_TRAFFIC_CAR *car = &w->traffic.cars[index];
    const PC_TRAFFIC_MAP *map = &w->traffic.map;
    PC_VEHICLE *v = &car->vehicle;
    PC_VEC2 at, way;

    _pc_release_all(car);
    car->state = PC_TRAFFIC_DRIVING;
    car->state_steps = car->reversing = car->still = 0;
    car->sea_steps = 0;
    pc_get_track_point(map, lane, along, at, way);
    _pc_stand_vehicle(v, car->kind, at, way);
    _pc_start_route(map, car, lane, along);
    /* Already moving, but able to stop at the lane's end. */
    car->target_speed = fminf(
        map->points[map->tracks[lane].first].speed,
        _pc_get_braking_speed(0.0f, map->tracks[lane].length - along -
                                        pc_fleet[car->kind].length));
    v->velocity[0] = car->target_speed / v->ppu;
}

/*
 * The citizens' cars in turn, and every PLAIN-th one of the deliveries that
 * the player does not drive. The colours go round more slowly.
 */
static void choose_vehicle(PC_TRAFFIC_CAR *car, int i)
{
    static const PC_FLEET_KIND citizens[] = {
        PC_FLEET_HATCHBACK, PC_FLEET_FAMILIAR, PC_FLEET_WAGON,
        PC_FLEET_SUV,       PC_FLEET_MINIVAN};
    const int count = (int)(sizeof(citizens) / sizeof(citizens[0]));
    const int citizen = i - i / PLAIN; /* how many came before it */

    if (i == AMBULANCE) {
        car->kind = PC_FLEET_AMBULANCE;
        car->paint = 0;
        return;
    }
    if (i % PLAIN == PLAIN - 1) {
        car->kind = (PC_FLEET_KIND)(PC_FLEET_DELIVERY_B + i / PLAIN % 2);
        car->paint = 0;
        return;
    }
    car->kind = citizens[citizen % count];
    car->paint = citizen / count % PC_PAINTS;
}

const char *_pc_add_traffic(PC_WORLD *w, const PC_LEVEL *level,
                            const PC_ROAD_NETWORK *network)
{
    PC_TRAFFIC *t = &w->traffic;
    uint32_t random = 1;
    int i, tries;

    t->count = 0;
    if (level->traffic_count == 0) {
        return NULL;
    }
    if (!pc_build_traffic_map(&t->map, network)) {
        return t->map.full;
    }
    for (i = 0; i < level->traffic_count; i++) {
        PC_TRAFFIC_CAR *car = &t->cars[t->count];

        car->random = _pc_get_random(&random);
        choose_vehicle(car, i);
        for (tries = 0; tries < TRIES; tries++) {
            float along;
            const int lane = choose_place(w, -1, &random, &along);

            if (lane >= 0) {
                place_car(w, t->count, lane, along);
                pc_init_damage(&w->traffic_damage[t->count], car->kind);
                t->count++;
                break;
            }
        }
    }
    return NULL;
}

void _pc_relocate_traffic(PC_WORLD *w)
{
    PC_TRAFFIC *t = &w->traffic;
    int i;

    for (i = (int)(t->step % _PC_THINK_STEPS); i < t->count;
         i += _PC_THINK_STEPS) {
        PC_TRAFFIC_CAR *car = &t->cars[i];
        PC_VEC2 at, way;
        float along;
        int lane;

        if ((car->state != PC_TRAFFIC_STUCK && car->still < WAITED) ||
            (car->sea_steps < PC_SINK_STEPS &&
             !is_far(car->vehicle.collider.center, w->view.position,
                     OUT_OF_SIGHT))) {
            continue;
        }
        lane = choose_place(w, i, &car->random, &along);
        if (lane < 0) {
            continue;
        }
        pc_get_track_point(&t->map, lane, along, at, way);
        if (is_far(at, w->view.position, OUT_OF_SIGHT)) {
            place_car(w, i, lane, along);
            pc_init_damage(&w->traffic_damage[i], car->kind);
        }
    }
}
