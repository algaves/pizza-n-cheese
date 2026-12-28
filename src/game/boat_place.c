/* Where the boats start: at the piers, at anchor, and along their routes. */
#include <math.h>
#include <stddef.h>

#include "boat_internal.h"

void _pc_place_boat(PC_VEHICLE *v, PC_BOAT_KIND kind, const PC_VEC2 at,
                    float angle)
{
    const PC_BOAT_LOOK *look = &pc_boats[kind];
    PC_VEC2 points[9], middle = {0.0f, 0.0f}, place = {at[0], at[1]};
    PC_POLYGON shape;
    int i;

    for (i = 0; i < 4; i++) {
        points[i][0] = points[8 - i][0] = look->hull[i][0];
        points[i][1] = -look->hull[i][1];
        points[8 - i][1] = look->hull[i][1];
    }
    points[4][0] = look->bow;
    points[4][1] = 0.0f;
    pc_init_polygon(&shape, points, 9, middle);
    pc_init_vehicle(v, 1.2, 15.0, &shape);
    v->chassis.position[0] = at[0] / v->ppu;
    v->chassis.position[1] = at[1] / v->ppu;
    v->chassis.angle = -angle;
    pc_set_polygon_position(&v->collider, place);
    pc_set_polygon_angle(&v->collider, angle);
}

/* By the place alone, so that other boats do not change it. */
static uint32_t get_hash(const PC_VEC2 at)
{
    uint32_t h = (uint32_t)(int32_t)at[0] * 73856093u ^
                 (uint32_t)(int32_t)at[1] * 19349663u;

    h ^= h >> 13;
    h *= 1274126177u;
    return h ^ (h >> 16);
}

static uint8_t choose_paint(int kind, uint32_t hash)
{
    int paints = 1;

    while (paints < PC_BOAT_PAINTS && pc_boats[kind].paints[paints - 1]) {
        paints++;
    }
    return (uint8_t)(hash % (uint32_t)paints);
}

/* What a level's boat or ship is: those that fit a berth. */
static PC_BOAT_KIND choose_kind(bool ship, uint32_t hash)
{
    static const PC_BOAT_KIND small[10] = {
        PC_BOAT_SAIL,  PC_BOAT_SAIL,  PC_BOAT_SAIL,    PC_BOAT_LAUNCH,
        PC_BOAT_SPEED, PC_BOAT_SPEED, PC_BOAT_FISHING, PC_BOAT_FISHING,
        PC_BOAT_LAUNCH, PC_BOAT_PIZZA};

    return ship ? (hash % 2 ? PC_BOAT_CARGO : PC_BOAT_FERRY)
                : small[hash % 10];
}

static const char *add_moored(PC_WORLD *w, const PC_PROP *prop)
{
    const PC_TERRAIN_MAP map = pc_get_world_map(w);
    const PC_TERRAIN_TYPE under =
        pc_get_terrain_at(&map, prop->foot[0], prop->foot[1]);
    const uint32_t hash = get_hash(prop->foot);
    PC_BOATS *boats = &w->boats;
    PC_BOAT *b = &boats->items[boats->count];

    if (prop->kind == PC_PROP_CRANE) {
        if (boats->crane_count == PC_MAX_CRANES) {
            return "too many cranes";
        }
        boats->cranes[boats->crane_count].at[0] = prop->foot[0];
        boats->cranes[boats->crane_count].at[1] = prop->foot[1];
        boats->cranes[boats->crane_count++].angle = prop->angle;
        return NULL;
    }
    if (under != PC_TERRAIN_WATER && under != PC_TERRAIN_SEA) {
        boats->ashore++;
        return NULL;
    }
    if (boats->count == PC_MAX_BOATS) {
        return "too many boats";
    }
    b->kind = (uint8_t)choose_kind(prop->kind == PC_PROP_SHIP, hash);
    b->paint = choose_paint(b->kind, hash >> 8);
    b->state = PC_BOAT_MOORED;
    b->route = -1;
    _pc_place_boat(&b->vehicle, (PC_BOAT_KIND)b->kind, prop->foot,
                   prop->angle);
    boats->count++;
    return NULL;
}

const char *_pc_add_boats(PC_WORLD *w, const PC_LEVEL *level)
{
    PC_BOATS *boats = &w->boats;
    const char *problem = NULL;
    int i, k;

    for (i = 0; i < level->route_count; i++) {
        const PC_LEVEL_ROUTE *from = &level->routes[i];

        if (!_pc_build_sea_route(&boats->routes[i], from)) {
            return "a boats' route is too long, or too short";
        }
        boats->route_count++;
        for (k = 0; k < from->boats; k++) {
            PC_BOAT *b = &boats->items[boats->count];

            if (boats->count == PC_MAX_BOATS) {
                return "too many boats";
            }
            b->kind = (uint8_t)from->boat;
            b->paint = choose_paint(b->kind, (uint32_t)(i + k));
            b->state = PC_BOAT_SAILING;
            b->route = (int8_t)i;
            _pc_launch_boat(boats, b,
                            (float)(boats->routes[i].count * k / from->boats) *
                                PC_SEA_STEP);
            boats->count++;
        }
    }
    for (i = 0; i < level->prop_count && problem == NULL; i++) {
        const int kind = level->props[i].kind;

        if (kind == PC_PROP_BOAT || kind == PC_PROP_SHIP ||
            kind == PC_PROP_CRANE) {
            problem = add_moored(w, &level->props[i]);
        }
    }
    return problem;
}
