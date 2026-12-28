/* The level's terrain on the world's tile grid, and all that stands on it. */
#include <math.h>
#include <stddef.h>

#include "pc/bake.h"
#include "pc/world.h"

#include "boat_internal.h"
#include "people_internal.h"
#include "world_internal.h"

#define BLOCK 32 /* tiles each way that are looked at together: a chunk */
#define MAP_REACH (PC_MAP_SIDE * PC_TILE_SIZE / 2.0f)

/* Room for what turning a corner rounds. */
#define SLACK 0.01f

static bool is_shape_on_map(const PC_POLYGON *shape)
{
    int i;

    for (i = 0; i < shape->count; i++) {
        if (fabsf(shape->x[i]) > MAP_REACH + SLACK ||
            fabsf(shape->y[i]) > MAP_REACH + SLACK) {
            return false;
        }
    }
    return true;
}

static bool is_on_map(float left, float top, float right, float bottom)
{
    return left >= -MAP_REACH && top >= -MAP_REACH && right <= MAP_REACH &&
           bottom <= MAP_REACH;
}

/* What is past the map would have no tiles, and no ground of its own. */
static bool is_all_on_map(const PC_WORLD *w, const PC_LEVEL *level,
                          const PC_ROAD_NETWORK *network)
{
    int i;

    for (i = 0; i < level->zone_count; i++) {
        const PC_ZONE *z = &level->zones[i];

        if (!is_on_map(z->left, z->top, z->left + z->width,
                       z->top + z->height)) {
            return false;
        }
    }
    for (i = 0; i < w->building_count; i++) {
        if (!is_shape_on_map(&w->buildings[i].shape)) {
            return false;
        }
    }
    for (i = 0; i < w->parked_count; i++) {
        if (!is_shape_on_map(&w->parked[i].shape)) {
            return false;
        }
    }
    for (i = 0; i < network->count; i++) {
        const PC_ROAD_PATH *path = &network->paths[i];
        const float half = path->width / 2.0f;

        if (!is_on_map(path->min_x - half, path->min_y - half,
                       path->max_x + half, path->max_y + half)) {
            return false;
        }
    }
    /* An area may reach past its island, and does not show there. */
    for (i = 0; i < network->island_count + network->cover_count; i++) {
        const PC_SHAPE_CURVE *c =
            i < network->island_count
                ? &network->islands[i]
                : &network->covers[i - network->island_count];

        if ((i < network->island_count || c->half > 0.0f || !level->sea) &&
            !is_on_map(c->box[0] - c->half, c->box[1] - c->half,
                       c->box[2] + c->half, c->box[3] + c->half)) {
            return false;
        }
    }
    return true;
}

/* Each block from what is near it: from all of a city it would take seconds. */
static void set_tiles(PC_WORLD *w, const PC_LEVEL *level,
                      const PC_ROAD_NETWORK *network)
{
    static PC_NEARBY nearby;
    const PC_TERRAIN_MAP map = pc_get_world_map(w);
    int column, row, i;

    for (row = 0; row < map.rows; row += BLOCK) {
        for (column = 0; column < map.columns; column += BLOCK) {
            pc_find_nearby(&nearby, level, network,
                           map.origin_x + (float)column * map.tile_size,
                           map.origin_y + (float)row * map.tile_size);
            for (i = 0; i < BLOCK * BLOCK; i++) {
                const int x = column + i % BLOCK, y = row + i / BLOCK;
                PC_SPOT spot;

                pc_get_level_spot(&spot, &nearby.level, &nearby.roads,
                                  map.origin_x + (x + 0.5f) * map.tile_size,
                                  map.origin_y + (y + 0.5f) * map.tile_size);
                w->tiles[y * map.columns + x] = (uint8_t)spot.terrain;
            }
        }
    }
}

#define PAST_FOOT 60.0f /* pixels: the rear axle of a car there */

/*
 * A ramp grips as a road, not as the sand or water under it, and so does what
 * is just past its foot, or a car there could not pull away uphill.
 */
static void pave_ramps(PC_WORLD *w)
{
    const PC_TERRAIN_MAP map = pc_get_world_map(w);
    int column, row, i;

    for (row = 0; row < map.rows; row++) {
        for (column = 0; column < map.columns; column++) {
            const float x = map.origin_x + (column + 0.5f) * map.tile_size;
            const float y = map.origin_y + (row + 0.5f) * map.tile_size;

            for (i = 0; i < w->heights.ramp_count; i++) {
                const PC_RAMP *r = &w->heights.ramps[i];
                const float dx = x - r->top[0], dy = y - r->top[1];
                const float down = dx * r->axis[0] + dy * r->axis[1];
                const float across = dy * r->axis[0] - dx * r->axis[1];

                if (down >= 0.0f && down <= r->length + PAST_FOOT &&
                    fabsf(across) <= r->half_width) {
                    /* Packed sand grips as dirt, and climbs. */
                    w->tiles[row * map.columns + column] =
                        r->sand ? PC_TERRAIN_DIRT : PC_TERRAIN_ASPHALT;
                }
            }
        }
    }
}

const char *pc_apply_level(PC_WORLD *w, const PC_LEVEL *level,
                           const PC_ROAD_NETWORK *network)
{
    PC_PLAYER *p = &w->players[0];
    const char *problem, *full;

    full = _pc_add_buildings(w, level);
    _pc_add_parked_bodies(w, level);
    _pc_add_items(w, level);
    problem = is_all_on_map(w, level, network)
                  ? full
                  : "something is past the edge of the map";
    full = _pc_add_rails(w, network);
    problem = problem == NULL ? full : problem;
    set_tiles(w, level, network);
    w->heights.drop = level->sea ? PC_SEA_DROP : 0.0f;
    if (level->sea) {
        if (!pc_fill_heights(&w->heights, level, network) && problem == NULL) {
            problem = "the coast is too long";
        }
        pave_ramps(w);
    }
    p->car_z = p->car_vz = 0.0f;
    w->outside = level->sea ? PC_TERRAIN_SEA : PC_TERRAIN_ASPHALT;
    w->props.count = 0;
    pc_index_world(w); /* the next two look for buildings and rails */
    full = _pc_add_traffic(w, level, network);
    problem = problem == NULL ? full : problem;
    full = _pc_add_stops(w, level, network);
    problem = problem == NULL ? full : problem;
    if (level->sea) {
        full = _pc_add_boats(w, level);
        problem = problem == NULL ? full : problem;
    }
    /* Clear of all the rest. */
    full = _pc_add_props(w, level, network);
    problem = problem == NULL ? full : problem;
    pc_index_world(w);
    /* Among all of those. */
    full = _pc_add_people(w, level, network);
    problem = problem == NULL ? full : problem;
    _pc_clear_doors(w);
    full = _pc_add_beach_stops(w);
    problem = problem == NULL ? full : problem;
    full = _pc_add_park_stops(w, level, network);
    problem = problem == NULL ? full : problem;
    _pc_init_events(w, level->events);

    return problem;
}
