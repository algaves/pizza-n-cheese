/* A map as large as they may be: its index, and what does not fit is told. */
#include <string.h>

#include "check.h"
#include "pc/world.h"

#include "world_internal.h"

static PC_LEVEL level;
static PC_ROAD_NETWORK network;
static PC_WORLD world, again;

/* low to high, in whole pixels, so that many are right on a cell's side. */
static float get_random(int low, int high)
{
    return (float)(low + rand() % (high - low + 1));
}

/* Everything there may be, some of it off the map. */
static void fill_world(void)
{
    int i;

    pc_init_world(&world);
    for (i = 0; i < PC_MAX_BUILDINGS; i++) {
        PC_VEC2 center = {get_random(-5000, 5000), get_random(-5000, 5000)};
        PC_POLYGON shape;

        if (i % 3 == 0) { /* crowded, as downtown */
            center[0] /= 8.0f;
            center[1] /= 8.0f;
        }
        pc_init_rectangle_polygon(&shape, get_random(40, 340),
                                  get_random(40, 340));
        if (i % 2 == 0) {
            pc_set_polygon_angle(&shape, get_random(0, 359));
        }
        pc_set_polygon_position(&shape, center);
        pc_init_body(&world.buildings[i], PC_BODY_STATIC, &shape, 0.0f);
    }
    world.building_count = PC_MAX_BUILDINGS;
    for (i = 0; i < PC_MAX_PROPS; i++) {
        const int side = i % 3 == 0 ? 600 : 5000;

        world.props.items[i] = (PC_PROP){
            {get_random(-side, side), get_random(-side, side)},
            0.0f,
            (uint8_t)(rand() % PC_PROP_KINDS),
            0};
    }
    world.props.count = PC_MAX_PROPS;
    for (i = 0; i < PC_MAX_RAILS; i++) {
        const int side = i % 3 == 0 ? 600 : 5000;
        PC_RAIL *rail = &world.rails[i];

        rail->from[0] = get_random(-side, side);
        rail->from[1] = get_random(-side, side);
        rail->to[0] = rail->from[0] + get_random(1, 45);
        rail->to[1] = rail->from[1] + get_random(-45, 45);
        rail->lap = get_random(1, 50);
        rail->cut[0] = rail->cut[1] = 2.0f;
    }
    world.rail_count = PC_MAX_RAILS;
    for (i = 0; i < PC_MAX_LIGHTS; i++) {
        world.traffic.map.lights[i].foot[0] = get_random(-5000, 5000);
        world.traffic.map.lights[i].foot[1] = get_random(-5000, 5000);
    }
    world.traffic.map.light_count = PC_MAX_LIGHTS;
    for (i = 0; i < PC_MAX_SERVICES; i++) {
        const float turn = get_random(0, 359) / 57.29578f;
        PC_SERVICE *s = &world.services[i];

        s->kind = i % 4 == 0 ? PC_SERVICE_REPAIR : PC_SERVICE_FUEL;
        s->middle[0] = get_random(-700, 700);
        s->middle[1] = get_random(-700, 700);
        s->right[0] = s->front[1] = cosf(turn);
        s->right[1] = sinf(turn);
        s->front[0] = -s->right[1];
    }
    world.service_count = PC_MAX_SERVICES;
}

/* What _pc_find_obstacles has to find, looking at them all. */
static int find_all(const PC_VEC2 point, float reach, PC_HIT_REF *out)
{
    int i, count = 0;

    for (i = 0; i < world.building_count; i++) {
        const PC_POLYGON *shape = &world.buildings[i].shape;
        /* Its sides, whichever way they are turned */
        const float x = shape->x[1] - shape->x[0], y = shape->y[1] - shape->y[0];
        const float w = shape->x[2] - shape->x[1], h = shape->y[2] - shape->y[1];
        const float side = hypotf(x, y), other = hypotf(w, h);
        const float to_x = point[0] - shape->center[0];
        const float to_y = point[1] - shape->center[1];

        if (fabsf(to_x * x + to_y * y) / side < side / 2.0f + reach &&
            fabsf(to_x * w + to_y * h) / other < other / 2.0f + reach) {
            out[count++] = (PC_HIT_REF){PC_HIT_BUILDING, (int16_t)i};
        }
    }
    for (i = 0; i < world.props.count; i++) {
        const PC_PROP *prop = &world.props.items[i];

        if (pc_is_tree(prop->kind) &&
            fabsf(point[0] - prop->foot[0]) < 7.0f + reach &&
            fabsf(point[1] - prop->foot[1]) < 7.0f + reach) {
            out[count++] = (PC_HIT_REF){PC_HIT_TREE, (int16_t)i};
        }
    }
    for (i = 0; i < world.rail_count; i++) {
        PC_VEC2 at, way;
        const float length = _pc_get_rail_way(&world.rails[i], way);
        const float lap = world.rails[i].lap;

        _pc_get_rail_place(&world.rails[i], point, at);
        if (at[0] > -lap - reach && at[0] < length + lap + reach &&
            at[1] > -reach && at[1] < _PC_RAIL_BACK + reach) {
            out[count++] = (PC_HIT_REF){PC_HIT_RAIL, (int16_t)i};
        }
    }
    for (i = 0; i < world.props.count; i++) {
        const PC_PROP *prop = &world.props.items[i];

        if ((prop->kind == PC_PROP_LAMP || prop->kind == PC_PROP_LAMP_DOUBLE) &&
            fabsf(point[0] - prop->foot[0]) < 3.0f + reach &&
            fabsf(point[1] - prop->foot[1]) < 3.0f + reach) {
            out[count++] = (PC_HIT_REF){PC_HIT_LAMP, (int16_t)i};
        }
    }
    for (i = 0; i < world.traffic.map.light_count; i++) {
        const float *foot = world.traffic.map.lights[i].foot;

        if (fabsf(point[0] - foot[0]) < 3.0f + reach &&
            fabsf(point[1] - foot[1]) < 3.0f + reach) {
            out[count++] = (PC_HIT_REF){PC_HIT_LIGHT, (int16_t)i};
        }
    }
    for (i = 0; i < world.service_count; i++) {
        PC_VEC2 at;

        pc_get_service_offset(&world.services[i], point, at);
        if (world.services[i].kind == PC_SERVICE_FUEL &&
            fabsf(at[0] - 100.0f) < 9.5f + reach &&
            fabsf(at[1]) < 50.0f + reach) {
            out[count++] = (PC_HIT_REF){PC_HIT_PUMPS, (int16_t)i};
        }
    }
    return count;
}

static void test_index(void)
{
    enum {
        MOST = PC_MAX_BUILDINGS + 2 * PC_MAX_PROPS + PC_MAX_RAILS +
               PC_MAX_LIGHTS + PC_MAX_SERVICES
    };
    static PC_HIT_REF all[MOST], found[MOST];
    int i, k, total = 0;

    srand(5);
    fill_world();
    pc_index_world(&world);
    for (i = 0; i < 20000; i++) {
        const int side = i % 2 == 0 ? 700 : 5200;
        const PC_VEC2 point = {get_random(-side, side),
                               get_random(-side, side)};
        const float reach = get_random(0, i % 10 == 0 ? 900 : 60);
        const int max = i % 5 == 0 ? 1 + rand() % 4 : MOST;
        const int expected = find_all(point, reach, all);
        const int count = _pc_find_obstacles(&world, point, reach, found, max);
        bool same = count == (expected < max ? expected : max);

        for (k = 0; k < count && same; k++) {
            same = found[k].type == all[k].type &&
                   found[k].index == all[k].index;
        }
        CHECK(same);
        total += count;
    }
    CHECK(total > 20000);

    pc_init_world(&world); /* and forgets them */
    CHECK(_pc_find_obstacles(&world, (PC_VEC2){0.0f, 0.0f}, 9000.0f, found,
                             MOST) == 0);
}

/* n streets each way, spacing apart, with more statements before them. */
static const char *apply_grid(const char *before, const char *kind, int n,
                              float spacing)
{
    static char text[PC_MAX_LEVEL_BYTES];
    const float side = (float)(n - 1) / 2.0f * spacing, end = side + 200.0f;
    char error[128];
    size_t used = 0;
    int i;

    used += (size_t)snprintf(text, sizeof(text), "%s\ntraffic 48\n", before);
    for (i = 0; i < 2 * n; i++) {
        const float at = (float)(i / 2) * spacing - side;

        const bool down = i % 2 == 0;

        used += (size_t)snprintf(
            text + used, sizeof(text) - used,
            "road 80 %s\n%.1f %.1f\n%.1f %.1f\nend\n", kind,
            down ? at : -end, down ? -end : at, down ? at : end,
            down ? end : at);
    }
    CHECK(pc_parse_level(&level, text, error, sizeof(error)));
    CHECK(pc_build_road_network(&network, &level));
    pc_init_world(&world);

    return pc_apply_level(&world, &level, &network);
}

/* Nothing grows on sand, so the rules place no trees or lamps. */
#define SAND "zone sand -4480 -4480 8960 8960\n"

static void test_large(void)
{
    const PC_CONTROLS throttle = {.throttle = 1.0f};
    PC_TERRAIN_MAP map;
    int i, wrong = 0, roads = 0;

    CHECK(apply_grid(SAND, "street", 15, 560.0f) == NULL);
    CHECK(world.traffic.map.junction_count == 225);
    CHECK(world.traffic.map.lane_count == 840);
    CHECK(world.traffic.map.track_count == 840 + 169 * 12 + 52 * 6 + 4 * 2);
    CHECK(world.traffic.count == 48 && world.props.count == 0);
    map = pc_get_world_map(&world);
    for (i = 0; i < PC_MAP_SIDE * PC_MAP_SIDE; i += 7) { /* from it all */
        PC_SPOT spot;

        pc_get_level_spot(
            &spot, &level, &network,
            map.origin_x + (i % PC_MAP_SIDE + 0.5f) * PC_TILE_SIZE,
            map.origin_y + (i / PC_MAP_SIDE + 0.5f) * PC_TILE_SIZE);
        wrong += world.tiles[i] != spot.terrain;
        roads += spot.road.roads > 0;
    }
    CHECK(wrong == 0 && roads > 10000);

    again = world;
    for (i = 0; i < 1200; i++) {
        pc_step_world(&world, &(PC_INPUT){.controls = throttle});
        pc_step_world(&again, &(PC_INPUT){.controls = throttle});
    }
    CHECK(world.crowded == 0);
    for (i = 0; i < world.traffic.count; i++) {
        const float *a = world.traffic.cars[i].vehicle.collider.center;
        const float *b = again.traffic.cars[i].vehicle.collider.center;

        CHECK(a[0] == b[0] && a[1] == b[1]);
    }
}

static void tells(const char *problem, const char *word)
{
    CHECK(problem != NULL && strstr(problem, word) != NULL);
}

static void test_too_much(void)
{
    const PC_CONTROLS idle = {0};
    int i;

    tells(apply_grid("", "street", 15, 560.0f), "trees");
    CHECK(world.props.count == PC_MAX_PROPS && world.traffic.count == 48);

    tells(apply_grid(SAND, "street", 17, 480.0f), "lanes and turns");
    CHECK(world.traffic.count == 0 && world.traffic.map.track_count == 0);
    pc_step_world(&world, &(PC_INPUT){.controls = idle});
    tells(apply_grid(SAND, "street", 18, 440.0f), "junctions");
    tells(apply_grid(SAND, "avenue lanes 2", 15, 560.0f), "lights");
    tells(apply_grid(SAND, "street", 2, 5000.0f), "too long");
    tells(apply_grid(SAND "building 4400 0 81 50", "street", 2, 600.0f),
          "edge");
    CHECK(apply_grid(SAND "building 4400 0 80 50", "street", 2, 600.0f) ==
          NULL);
    /* As it is turned: 120 by 60 */
    CHECK(apply_grid(SAND "building flats 4450 0 angle 90", "street", 2,
                     600.0f) == NULL);
    tells(apply_grid(SAND "building flats 4450 0 angle 60", "street", 2,
                     600.0f), "edge");
    CHECK(apply_grid(SAND "parked wagon 4430 0 90", "street", 2, 600.0f) ==
          NULL);
    tells(apply_grid(SAND "parked wagon 4475 0 0", "street", 2, 600.0f),
          "edge");

    /* More trees at the car than a step can take: counted, not hidden. */
    pc_init_world(&world);
    for (i = 0; i <= _PC_MAX_OBSTACLES; i++) {
        world.props.items[i] =
            (PC_PROP){{40.0f, (float)(i - 64) * 0.5f}, 0.0f, PC_PROP_FIR, 0};
    }
    world.props.count = i;
    pc_index_world(&world);
    pc_step_world(&world, &(PC_INPUT){.controls = idle});
    CHECK(world.crowded == 1);
}

/* No vehicle starts inside what stands on its lane. */
static void test_blocked_lane(void)
{
    PC_HIT_REF hit;
    int i;

    CHECK(apply_grid(SAND "building -340 -200 80 250\n"
                          "building 260 -120 80 300",
                     "street", 2, 600.0f) == NULL);
    CHECK(world.traffic.count > 8);
    for (i = 0; i < world.traffic.count; i++) {
        CHECK(_pc_find_obstacles(
                  &world, world.traffic.cars[i].vehicle.collider.center, 8.0f,
                  &hit, 1) == 0);
    }
}

int main(void)
{
    test_index();
    test_large();
    test_too_much();
    test_blocked_lane();

    return report();
}
