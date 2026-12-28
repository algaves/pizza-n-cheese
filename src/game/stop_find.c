/* Which buildings are pizzerias and addresses, and where a van stands. */
#include <math.h>
#include <string.h>

#include "world_internal.h"

#define MAX_WALK 120.0f /* px from the door to the lane's middle */
#define HALF 40.0f      /* of the stop, each side of the door */
#define SIDE 24.0f      /* the lane must pass this near the door's line */
#define STEP 8.0f       /* px between the points of a lane that are tried */

static bool is_address(const char *name)
{
    static const char *const names[] = {
        "house",          "house_teal",      "house_ochre",
        "villa",          "apartments",      "apartments_mint",
        "apartments_blue", "flats",          "flats_green"};
    size_t i;

    for (i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
        if (strcmp(name, names[i]) == 0) {
            return true;
        }
    }
    return false;
}

/*
 * False if no lane passes before the door: then no van could stand there, or
 * only one that had left the road.
 */
static bool find_stop(PC_STOP *out, const PC_TRAFFIC_MAP *map,
                      const PC_BUILDING *b, int side)
{
    /* 0 is the door's side, then clockwise by quarters. */
    const float turn = (b->angle + 90.0f * (float)side) / _PC_DEGREES;
    PC_SERVICE *s = &out->area;
    float best = INFINITY;
    int lane;

    s->middle[0] = b->left + b->width / 2.0f;
    s->middle[1] = b->top + b->height / 2.0f;
    s->right[0] = cosf(turn);
    s->right[1] = sinf(turn);
    s->front[0] = -s->right[1];
    s->front[1] = s->right[0];
    s->from = (side % 2 == 0 ? b->height : b->width) / 2.0f;
    s->half_width = HALF;
    for (lane = 0; lane < map->lane_count; lane++) {
        float along;

        for (along = 0.0f; along < map->tracks[lane].length; along += STEP) {
            PC_VEC2 point, way, at;

            pc_get_track_point(map, lane, along, point, way);
            pc_get_service_offset(s, point, at);
            if (at[0] > s->from && at[0] < s->from + MAX_WALK &&
                fabsf(at[1]) < SIDE && at[0] < best) {
                best = at[0];
                out->at[0] = point[0];
                out->at[1] = point[1];
            }
        }
    }
    s->to = best + STEP;

    return best < INFINITY;
}

/*
 * A pizzeria's door may face a square: then it is served from the side where
 * the walk to a lane is shortest. An address only at its door.
 */
static bool find_side(PC_STOP *out, const PC_TRAFFIC_MAP *map,
                      const PC_BUILDING *b, bool base)
{
    float walk = INFINITY;
    int side;

    if (find_stop(out, map, b, 0)) {
        return true;
    }
    for (side = 1; base && side < 4; side++) {
        PC_STOP found;

        if (find_stop(&found, map, b, side) &&
            found.area.to - found.area.from < walk) {
            walk = found.area.to - found.area.from;
            *out = found;
        }
    }
    return walk < INFINITY;
}

const char *_pc_add_stops(PC_WORLD *w, const PC_LEVEL *level,
                          const PC_ROAD_NETWORK *network)
{
    PC_PLAYER *p = &w->players[0];
    PC_STOPS *stops = &w->stops;
    const char *problem = NULL;
    int i;

    stops->base_count = stops->address_count = stops->beach_count = 0;
    for (i = 0; i < level->building_count; i++) {
        const PC_BUILDING *b = &level->buildings[i];
        const bool base = b->look != NULL &&
                          strcmp(b->look->name, "pizzeria") == 0;
        PC_STOP stop;

        if (b->look == NULL || (!base && !is_address(b->look->name)) ||
            !find_side(&stop, &w->traffic.map, b, base)) {
            continue;
        }
        _pc_set_door(&stop, level, network);
        _pc_reach_across(&stop, &w->traffic.map, network);
        if (base && stops->base_count < PC_MAX_BASES) {
            stops->bases[stops->base_count++] = stop;
        } else if (!base && stops->address_count < PC_MAX_ADDRESSES) {
            stops->addresses[stops->address_count++] = stop;
        } else {
            problem = "too many pizzerias or addresses";
        }
    }
    p->delivery.state =
        stops->base_count > 0 && stops->address_count > 0 ? PC_JOB_TO_BASE
                                                          : PC_JOB_NONE;
    _pc_start_batch(p);

    return problem;
}
