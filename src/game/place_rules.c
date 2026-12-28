/* What the trees and the lamps keep clear of. */
#include <math.h>

#include "place_internal.h"

/* Pixels. */
#define LAMP_RADIUS 3.0f
#define GAP 1.5f          /* from the foot to the road or another ground */
#define WALL_GAP 3.0f
#define CORNER 40.0f      /* from a crossing road, or a road's end, */
#define BESIDE 30.0f      /* for what is this near a road */
#define BODY_ROOM 55.0f   /* from the middle of a loose body, */
#define PARKED_ROOM 42.0f /* a parked vehicle */
#define START_ROOM 130.0f /* and the player's car */
#define SIGNAL_ROOM_TREE 60.0f
#define SIGNAL_ROOM_LAMP 30.0f
#define TREE_ROOM 44.0f /* between trees: hardly wider than one */
#define PROP_ROOM 30.0f /* between others */
#define BOULDER_WAY 270.0f /* it stays within +-this of x 0 */
#define BOULDER_ROOM 24.0f /* from the middle of its lane: more than half of it */

static bool is_near(const PC_VEC2 a, const PC_VEC2 b, float room)
{
    return hypotf(a[0] - b[0], a[1] - b[1]) < room;
}

/* The foot and four points around it, on the same kind of ground. */
static bool is_on_good_ground(const _PC_SITE *site, const PC_VEC2 foot,
                              float radius)
{
    static const float around[5][2] = {
        {0, 0}, {1, 0}, {0, 1}, {-1, 0}, {0, -1}};
    PC_SPOT first = {0};
    int i;

    for (i = 0; i < 5; i++) {
        PC_SPOT spot;

        pc_get_level_spot(&spot, site->level, site->network,
                          foot[0] + around[i][0] * (radius + GAP),
                          foot[1] + around[i][1] * (radius + GAP));
        if (i == 0) {
            first = spot;
        }
        if (spot.building != NULL ||
            (!spot.paved && spot.terrain != PC_TERRAIN_GRASS) ||
            spot.paved != first.paved || spot.median != first.median) {
            return false;
        }
    }
    return true;
}

/* A median's own road does not count: what crosses it is the other. */
static bool is_clear_of_roads(const _PC_SITE *site, const PC_VEC2 foot,
                              float radius)
{
    PC_ROAD_HIT road;

    pc_find_road(&road, site->network, foot[0], foot[1]);
    if (road.roads == 0 && road.edge < radius + GAP) {
        return false;
    }
    return road.edge > BESIDE || (road.other > CORNER && road.end > CORNER);
}

static bool is_clear_of_things(const PC_WORLD *w, const PC_VEC2 foot,
                               bool tree)
{
    const PC_TRAFFIC_MAP *map = &w->traffic.map;
    int i;

    for (i = 0; i < PC_WORLD_BODY_COUNT; i++) {
        if (is_near(foot, w->bodies[i].shape.center, BODY_ROOM)) {
            return false;
        }
    }
    for (i = 0; i < w->parked_count; i++) {
        if (is_near(foot, w->parked[i].shape.center, PARKED_ROOM)) {
            return false;
        }
    }
    for (i = 0; i < map->light_count; i++) {
        if (is_near(foot, map->lights[i].foot,
                    tree ? SIGNAL_ROOM_TREE : SIGNAL_ROOM_LAMP)) {
            return false;
        }
    }
    for (i = 0; i < w->props.count; i++) {
        const PC_PROP *other = &w->props.items[i];

        if (is_near(foot, other->foot,
                    tree && pc_is_tree(other->kind) ? TREE_ROOM : PROP_ROOM)) {
            return false;
        }
    }
    return !is_near(foot, w->players[0].car.collider.center, START_ROOM);
}

bool _pc_is_place_free(const PC_WORLD *w, const _PC_SITE *site,
                       const PC_PROP *prop)
{
    const bool tree = pc_is_tree(prop->kind);
    const float radius = tree ? _PC_TREE_RADIUS : LAMP_RADIUS;
    const float *foot = prop->foot;
    PC_HIT_REF wall;

    if (fabsf(foot[0]) < BOULDER_WAY + BOULDER_ROOM + radius &&
        fabsf(foot[1] - _PC_BOULDER_LANE) < BOULDER_ROOM + radius) {
        return false;
    }
    return is_clear_of_roads(site, foot, radius) &&
           is_on_good_ground(site, foot, radius) &&
           _pc_find_obstacles(w, foot, radius + WALL_GAP, &wall, 1) == 0 &&
           is_clear_of_things(w, foot, tree);
}
