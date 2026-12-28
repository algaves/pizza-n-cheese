/* Puts the traffic on its lanes, clear of everything. */
#include <math.h>

#include "people_internal.h"
#include "world_internal.h"

#define HALF_WIDTH 10.0f
#define ROOM 70.0f /* pixels between the middles of two vehicles */
#define PERSON_ROOM 30.0f /* and to a person */
#define TRIES 200  /* per vehicle, then there is one less */
#define OUT_OF_SIGHT 900.0f /* pixels from the camera's place */
/*
 * The traffic is kept around the camera, which sees 816 px far at most: who is
 * farther than LEFT_BEHIND comes back between NEAREST and FARTHEST, where it
 * starts too.
 */
#define LEFT_BEHIND 2200.0f
#define NEAREST 1000.0f
#define FARTHEST 1600.0f
#define ROOM_TO_COME 150.0f /* as ROOM, for one that comes among moving ones */
#define TRAVELLING 60.0f    /* pixels/s of the player: they come ahead of him */
#define WAITED 7200         /* steps standing: no queue takes as long */
#define PLAIN 5    /* one in so many is a delivery vehicle */
#define AMBULANCE 17 /* the one vehicle that is it */

static bool is_far(const PC_VEC2 a, const PC_VEC2 b, float room)
{
    return hypotf(a[0] - b[0], a[1] - b[1]) > room;
}

/* Of the vehicle with that index, as in _pc_is_place_open. */
static float get_length(const PC_WORLD *w, int index)
{
    return pc_fleet[index >= 0            ? w->traffic.cars[index].kind
                    : index == _PC_PLAYER ? w->car_damage.kind
                                          : PC_FLEET_FIRE_ENGINE]
        .length;
}

/* The strip that a vehicle so long stands on there. */
static _PC_PIECE get_strip(const PC_VEC2 place, const PC_VEC2 way,
                           float length)
{
    const _PC_PIECE under = {{place[0] - way[0] * length / 2.0f,
                              place[1] - way[1] * length / 2.0f},
                             {way[0], way[1]},
                             0.0f,
                             length,
                             0.0f};

    return under;
}

/* True if a vehicle so long would touch a building or a tree there. */
static bool is_obstructed(const PC_WORLD *w, const PC_VEC2 place,
                          const PC_VEC2 way, float length)
{
    const _PC_PIECE under = get_strip(place, way, length);
    PC_HIT_REF refs[_PC_MAX_OBSTACLES];
    const int count = _pc_find_obstacles(w, place, length / 2.0f + HALF_WIDTH,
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
    const float length = get_length(w, index);
    const _PC_PIECE under = get_strip(place, way, length);
    const _PC_PIECE *hit = NULL;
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
    /* Beside it in a bay is not in the way. */
    for (i = 0; i < w->parked_count && hit == NULL; i++) {
        _pc_sweep_path(&under, 1, 0.0f, HALF_WIDTH, &w->parked[i].shape, &hit);
    }
    if (hit != NULL) {
        return false;
    }
    return (index == _PC_PLAYER ||
            is_far(place, w->car.collider.center, ROOM)) &&
           !_pc_has_person_near(w, place, PERSON_ROOM) &&
           !is_obstructed(w, place, way, length);
}

/* What a vehicle can use of a lane that comes that near the camera, or 0. */
static float get_room(const PC_WORLD *w, int lane, float nearest,
                      float farthest)
{
    const PC_TRACK *t = &w->traffic.map.tracks[lane];
    const PC_TRACK_POINT *middle =
        &w->traffic.map.points[t->first + t->count / 2];
    const float away = hypotf(middle->x - w->view.position[0],
                              middle->y - w->view.position[1]);
    const float reach = t->length / 2.0f + t->step;

    return away - reach > farthest || away + reach < nearest
               ? 0.0f
               : fmaxf(t->length - _PC_LANE_START - _PC_LANE_END, 0.0f);
}

/*
 * A place on a lane, from nearest to farthest pixels from the camera, any pixel
 * of them as likely; -1 if this try found none, or something is within room.
 */
static int choose_place(const PC_WORLD *w, int index, float nearest,
                        float farthest, float room, uint32_t *random,
                        float *along)
{
    const PC_TRAFFIC_MAP *map = &w->traffic.map;
    float total = 0.0f, chosen;
    int i, lane = -1;
    PC_VEC2 at, way;

    for (i = 0; i < map->lane_count; i++) {
        total += get_room(w, i, nearest, farthest);
    }
    chosen = total * (float)_pc_get_random(random) / 65536.0f;
    for (i = 0; i < map->lane_count; i++) {
        const float length = get_room(w, i, nearest, farthest);

        if (length > 0.0f) {
            lane = i;
            if (chosen < length) {
                break;
            }
            chosen -= length;
        }
    }
    *along = _PC_LANE_START + chosen;
    if (lane < 0 || *along > map->tracks[lane].length - _PC_LANE_END + 1.0f) {
        return -1;
    }
    pc_get_track_point(map, lane, *along, at, way);

    return is_far(at, w->view.position, nearest) &&
                   !is_far(at, w->view.position, farthest) &&
                   _pc_is_place_open(w, index, at, way, room)
               ? lane
               : -1;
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
    car->state_steps = car->reversing = car->still = car->stood = 0;
    car->sea_steps = 0;
    car->aside = car->aim = 0.0f;
    car->homing = false;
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
    for (i = 0; i < level->split_count; i++) {
        if (!_pc_split_phases(&t->map, level->splits[i])) {
            return "a split is at no junction whose lights it can split";
        }
    }
    for (i = 0; i < level->traffic_count; i++) {
        PC_TRAFFIC_CAR *car = &t->cars[t->count];

        car->random = _pc_get_random(&random);
        choose_vehicle(car, i);
        /* Roads all far from the start get them too, to be brought later. */
        for (tries = 0; tries < 2 * TRIES; tries++) {
            float along;
            const int lane =
                choose_place(w, t->count, 0.0f, tries < TRIES ? FARTHEST : INFINITY,
                             ROOM, &random, &along);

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

void _pc_place_traffic(PC_WORLD *w, int index, PC_FLEET_KIND kind, int paint,
                       int lane, float along)
{
    w->traffic.cars[index].kind = kind;
    w->traffic.cars[index].paint = paint;
    place_car(w, index, lane, along);
    pc_init_damage(&w->traffic_damage[index], kind);
}

void _pc_change_vehicle(PC_WORLD *w, int index, PC_FLEET_KIND kind, int paint)
{
    PC_TRAFFIC_CAR *car = &w->traffic.cars[index];
    PC_POLYGON *shape = &car->vehicle.collider;
    PC_VEC2 at = {shape->center[0], shape->center[1]};
    const float angle = shape->angle;

    pc_init_rectangle_polygon(shape, pc_fleet[kind].length,
                              pc_fleet[kind].width);
    pc_set_polygon_position(shape, at);
    pc_set_polygon_angle(shape, angle);
    car->kind = kind;
    car->paint = paint;
    pc_init_damage(&w->traffic_damage[index], kind);
}

bool _pc_is_lane_awaited(const PC_TRAFFIC *t, int lane)
{
    int i, k;

    for (i = 0; i < t->count; i++) {
        for (k = 0; k < t->cars[i].held_count; k++) {
            if (t->map.tracks[t->cars[i].held[k]].next == lane) {
                return true;
            }
        }
    }
    return false;
}

/* The player leaves it behind: at speed the road ahead would be empty. */
static bool is_behind(const PC_WORLD *w, const PC_VEC2 at)
{
    PC_BODY car;

    pc_load_vehicle_body(&car, &w->car, &w->handling);

    return hypotf(car.velocity[0], car.velocity[1]) > TRAVELLING &&
           (at[0] - w->view.position[0]) * car.velocity[0] +
                   (at[1] - w->view.position[1]) * car.velocity[1] <
               0.0f;
}

void _pc_relocate_traffic(PC_WORLD *w)
{
    PC_TRAFFIC *t = &w->traffic;
    int i;

    _pc_step_crossings(w); /* once a step, before any vehicle thinks */
    for (i = (int)(t->step % _PC_THINK_STEPS); i < t->count;
         i += _PC_THINK_STEPS) {
        PC_TRAFFIC_CAR *car = &t->cars[i];
        const float *place = car->vehicle.collider.center;
        PC_VEC2 at, way;
        float along;
        int lane;

        if (car->duty != PC_DUTY_NONE) { /* its event takes care of it */
            continue;
        }
        if (!is_far(place, w->view.position, LEFT_BEHIND) &&
            ((car->state != PC_TRAFFIC_STUCK && car->still < WAITED) ||
             (car->sea_steps < PC_SINK_STEPS &&
              !is_far(place, w->view.position, OUT_OF_SIGHT)))) {
            continue;
        }
        lane = choose_place(w, i, NEAREST, FARTHEST, ROOM_TO_COME, &car->random,
                            &along);
        if (lane < 0 || _pc_is_lane_awaited(t, lane)) {
            continue;
        }
        pc_get_track_point(&t->map, lane, along, at, way);
        if (!is_behind(w, at)) {
            place_car(w, i, lane, along);
            pc_init_damage(&w->traffic_damage[i], car->kind);
        }
    }
}
