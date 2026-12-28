/* What the deep sea does: the car sinks there, and comes back on a road. */
#include <math.h>

#include "boat_internal.h"
#include "world_internal.h"

#define ROOM 150.0f /* pixels to the traffic: it comes standing on a lane */

static bool is_in_sea(const PC_TERRAIN_MAP *map, const PC_VEHICLE *v)
{
    return pc_get_terrain_at(map, v->collider.center[0],
                             v->collider.center[1]) == PC_TERRAIN_SEA;
}

void _pc_find_road(const PC_WORLD *w, const PC_PLAYER *player, PC_VEC2 at,
                   PC_VEC2 way)
{
    const PC_TRAFFIC_MAP *map = &w->traffic.map;
    const float *car = player->car.collider.center;
    float nearest = _PC_NO_HIT;
    int i, k;

    at[0] = at[1] = way[1] = 0.0f;
    way[0] = 1.0f;
    for (i = 0; i < map->lane_count; i++) {
        const PC_TRACK *lane = &map->tracks[i];

        for (k = 0; k < lane->count; k++) {
            const PC_TRACK_POINT *p = &map->points[lane->first + k];
            const float along = (float)k * lane->step;
            const float away = hypotf(p->x - car[0], p->y - car[1]);
            PC_VEC2 place, facing;

            if (away >= nearest || along < _PC_LANE_START ||
                along > lane->length - _PC_LANE_END) {
                continue;
            }
            pc_get_track_point(map, i, along, place, facing);
            if (_pc_is_place_open(w, _PC_PLAYER, place, facing, ROOM)) {
                nearest = away;
                at[0] = place[0];
                at[1] = place[1];
                way[0] = facing[0];
                way[1] = facing[1];
            }
        }
    }
}

void _pc_put_player(PC_WORLD *w, PC_PLAYER *p, const PC_VEC2 at,
                    const PC_VEC2 way)
{
    const float zoom = p->view.zoom_factor;

    _pc_drop_boat(w, p); /* first: it takes the car's place for the boat's */
    _pc_stand_vehicle(&p->car, p->car_damage.kind, at, way);
    p->sunk = true;
    p->sea_steps = 0;
    p->car_z = p->car_vz = 0.0f;
    if (pc_is_on_foot(p)) {
        return; /* the view is his, not the van's */
    }
    pc_init_camera(&p->view, &p->car);
    p->view.zoom_factor = zoom;
    p->view.zoom *= zoom;
}

void _pc_count_sea_steps(PC_WORLD *w, const PC_TERRAIN_MAP *map)
{
    int i;

    for (i = 0; i < w->traffic.count; i++) {
        PC_TRAFFIC_CAR *other = &w->traffic.cars[i];

        other->sea_steps =
            is_in_sea(map, &other->vehicle) ? other->sea_steps + 1 : 0;
    }
}

void _pc_step_water(PC_WORLD *w, PC_PLAYER *p)
{
    const float *car = p->car.collider.center;
    PC_VEC2 at, way;

    /* One that falls sinks only once it is down; also under a clear span. */
    p->sea_steps = pc_get_world_terrain(w, car[0], car[1],
                                        pc_is_player_low(w, p)) ==
                               PC_TERRAIN_SEA &&
                           !pc_is_afloat(p) && !_pc_is_airborne(w, p)
                       ? p->sea_steps + 1
                       : 0;
    p->sunk = p->sea_steps >= PC_SINK_STEPS;
    if (p->sunk) {
        _pc_lose_all(p);
        _pc_find_road(w, p, at, way);
        _pc_put_player(w, p, at, way);
    }
}
