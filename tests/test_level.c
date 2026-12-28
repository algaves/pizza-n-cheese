/* The level file, what is at a point of it, and the grid made from it. */
#include <string.h>

#include "check.h"
#include "pc/world.h"

#include "bake_internal.h"
#include "read_level.h"
#include "world_internal.h"

static PC_LEVEL level;
static PC_ROAD_NETWORK network; /* too big for the stack */
static PC_WORLD world;

static void rejects(const char *text, const char *line)
{
    char error[128] = "";

    CHECK(!pc_parse_level(&level, text, error, sizeof(error)));
    if (strncmp(error, line, strlen(line)) != 0) {
        printf("expected \"%s\" for:\n%s\ngot \"%s\"\n", line, text, error);
        failures++;
    }
}

static void test_parser(void)
{
    static char many[32768];
    char error[128], line[16];
    int i;

    CHECK(pc_parse_level(&level,
                         "# comment\r\n\nzone ice -1 2 3.5 4 # here\r\n"
                         "road 20\n0 0\n10 0\nclose\nroad 30\n0 0\n5 5\nend",
                         error, sizeof(error)));
    CHECK(level.zone_count == 1 && level.road_count == 2);
    CHECK(level.zones[0].surface == PC_SURFACE_ICE);
    CHECK(level.zones[0].left == -1.0f && level.zones[0].width == 3.5f);
    CHECK(level.roads[0].closed && !level.roads[1].closed);
    CHECK(level.roads[1].count == 2 && level.roads[1].points[1][1] == 5.0f);

    rejects("\nzone lava 0 0 1 1\n", "line 2:");
    rejects("zone ice 0 0 0 1", "line 1:");
    rejects("zone ice 0 0 1 -1", "line 1:");
    rejects("zone ice 0 0 nan 1", "line 1:");
    rejects("zone ice 0 0 1", "line 1:");
    rejects("zone ice 0 0 1 1 1", "line 1:");
    rejects("zone ice 0 0 1x 1", "line 1:");
    rejects("road 0\n0 0\n1 1\nend", "line 1:");
    rejects("road 9\n0 0\nend", "line 3:");
    rejects("road 9\n0 0\n1\nend", "line 3:");
    rejects("#\nroad 9\n0 0\n1 1\n", "line 2:"); /* unterminated */
    rejects("road 9\n0 0\n1 1\nzone ice 0 0 1 1", "line 4:");
    rejects("close", "line 1:");
    rejects("0 0", "line 1:");

    for (i = 0; i <= PC_MAX_ZONES; i++) {
        strcat(many, "zone ice 0 0 1 1\n");
    }
    snprintf(line, sizeof(line), "line %d:", PC_MAX_ZONES + 1);
    rejects(many, line);
    many[0] = '\0';
    for (i = 0; i <= PC_MAX_ROADS; i++) {
        strcat(many, "road 9\n0 0\n1 1\nend\n");
    }
    snprintf(line, sizeof(line), "line %d:", PC_MAX_ROADS * 4 + 1);
    rejects(many, line);
    many[0] = '\0';
    for (i = 0; i <= PC_MAX_BUILDINGS; i++) {
        strcat(many, "building 0 0 1 1\n");
    }
    snprintf(line, sizeof(line), "line %d:", PC_MAX_BUILDINGS + 1);
    rejects(many, line);
    rejects("building 0 0 1", "line 1:");
    rejects("building 0 0 1 1 floors 0", "line 1:");
    rejects("building 0 0 1 1 floors 5", "line 1:");
    rejects("building 0 0 1 1 floors 1.5", "line 1:");
    rejects("building 0 0 1 1 floors", "line 1:");
    rejects("building 0 0 1 1 castle", "line 1:");
    rejects("building 0 0 1 1 home floors 2", "line 1:");
    CHECK(pc_parse_level(&level,
                         "building 0 0 1 1\nbuilding 0 0 1 1 floors 3 shop\n"
                         "building 0 0 1 1 market",
                         error, sizeof(error)));
    CHECK(level.buildings[0].floors == 1 &&
          level.buildings[0].kind == PC_BUILDING_PLAIN);
    CHECK(level.buildings[1].floors == 3 &&
          level.buildings[1].kind == PC_BUILDING_SHOP);
    CHECK(level.buildings[2].floors == 1 &&
          level.buildings[2].kind == PC_BUILDING_MARKET);
    rejects("building 0 0 0 1", "line 1:");
    rejects("road 9\n0 0\n1 1\nbuilding 0 0 1 1", "line 4:");
    strcpy(many, "road 9\n");
    for (i = 0; i <= PC_MAX_ROAD_POINTS; i++) {
        strcat(many, "0 0\n");
    }
    snprintf(line, sizeof(line), "line %d:", PC_MAX_ROAD_POINTS + 2);
    rejects(many, line);
    memset(many, ' ', 200);
    many[200] = '\0';
    rejects(many, "line 1:");
}

static PC_SPOT spot_at(float x, float y)
{
    PC_SPOT spot;

    pc_get_level_spot(&spot, &level, &network, x, y);
    return spot;
}

static void test_noise(void)
{
    int i;

    for (i = -500; i < 500; i++) {
        const float x = i * 0.137f, y = i * -0.291f;
        const float n = pc_get_noise(x, y);

        CHECK(n >= 0.0f && n <= 1.0f && n == pc_get_noise(x, y));
        CLOSE(n, pc_get_noise(x + 0.001f, y), 0.01);
    }
}

static void test_spots(void)
{
    char error[128];
    PC_SPOT spot;

    CHECK(pc_parse_level(&level,
                         "zone grass -100 -100 200 200\n"
                         "zone mud 0 0 100 100\n"
                         "zone asphalt 300 0 100 100\n"
                         "road 40\n-300 -50\n300 -50\nend\n",
                         error, sizeof(error)));
    pc_build_road_network(&network, &level);
    CHECK(spot_at(-50.0f, 50.0f).terrain == PC_TERRAIN_GRASS);
    CHECK(spot_at(50.0f, 50.0f).terrain == PC_TERRAIN_MUD); /* later wins */
    spot = spot_at(350.0f, 50.0f);
    CHECK(spot.terrain == PC_TERRAIN_ASPHALT && !spot.paved);
    spot = spot_at(200.0f, 200.0f);
    CHECK(spot.terrain == PC_TERRAIN_ASPHALT && spot.paved);
    spot = spot_at(0.0f, -50.0f); /* the road over the grass */
    CHECK(spot.terrain == PC_TERRAIN_ASPHALT && !spot.paved);
    CHECK(spot.road.roads == 1 && spot.road.edge < 0.0f);
}

static void test_streets(void)
{
    char error[128];
    PC_SPOT spot;

    CHECK(pc_parse_level(&level,
                         "zone grass -200 100 400 200 square\n"
                         "zone paving -10 100 20 200\n"
                         "road 150 boulevard\n-500 0\n500 0\nend\n"
                         "road 100 street parking right\n0 -500\n0 90\nend\n",
                         error, sizeof(error)));
    CHECK(level.zones[0].square && level.zones[1].surface == PC_SURFACE_PAVING);
    CHECK(level.roads[0].type == PC_ROAD_BOULEVARD);
    CHECK(level.roads[1].parking == PC_PARKING_RIGHT);
    pc_build_road_network(&network, &level);

    /* Two points make a straight street. */
    CLOSE(spot_at(20.0f, -300.0f).road.offset, 20.0, 1e-3);
    /* Going south, west is on the right. */
    CHECK(spot_at(-20.0f, -300.0f).road.right);
    CHECK(!spot_at(20.0f, -300.0f).road.right);

    spot = spot_at(-300.0f, 0.0f); /* the median */
    CHECK(spot.median && spot.terrain == PC_TERRAIN_GRASS && !spot.paved);
    CHECK(!spot_at(-300.0f, 30.0f).median);
    CHECK(!spot_at(0.0f, 0.0f).median); /* open where the street crosses */
    CHECK(spot_at(0.0f, 0.0f).road.roads == 2);

    /* A park's edges are exact; its path is paving. */
    CHECK(spot_at(-199.5f, 200.0f).terrain == PC_TERRAIN_GRASS);
    CHECK(spot_at(-200.5f, 200.0f).paved);
    CLOSE(spot_at(-199.0f, 200.0f).border, 1.0, 1e-3);
    CHECK(spot_at(0.0f, 200.0f).paved);

    CHECK(pc_parse_level(&level,
                         "road 64 street lanes 1 oneway parking right\n"
                         "0 0\n9 0\nend\n"
                         "road 240 boulevard lanes 8\n0 0\n9 0\nend\n",
                         error, sizeof(error)));
    CHECK(level.roads[0].lanes == 1 && level.roads[0].oneway);
    CHECK(level.roads[1].lanes == 8 && !level.roads[1].oneway);
    CHECK(pc_parse_level(&level, "road 200 avenue lanes 8 oneway\n0 0\n9 0\nend",
                         error, sizeof(error)));
    CHECK(level.roads[0].lanes == 8 && level.roads[0].oneway);
    rejects("road 99 lanes 9\n0 0\n1 1\nend", "line 1:");
    rejects("road 99 lanes 3\n0 0\n1 1\nend", "line 1:"); /* two way */
    rejects("road 99 boulevard oneway\n0 0\n1 1\nend", "line 1:");
    rejects("road 99 lanes 8\n0 0\n1 1\nend", "line 1:"); /* narrow */
    rejects("road 30 boulevard\n0 0\n1 1\nend", "line 1:");
    rejects("zone grass 0 0 1 1 round", "line 1:");
    rejects("road 9 lane\n0 0\n1 1\nend", "line 1:");
    rejects("road 9 street left\n0 0\n1 1\nend", "line 1:");
    rejects("road 9 parking both\n0 0\n1 1\nend", "line 1:");
}

/* A building is a roof in the picture and a wall to the car. */
static void test_buildings(void)
{
    const PC_CONTROLS throttle = {.throttle = 1.0f};
    char error[128];
    PC_SPOT spot;
    float farthest = 0.0f;
    int i;

    CHECK(pc_parse_level(&level, "building 200 -100 80 200", error,
                         sizeof(error)));
    pc_build_road_network(&network, &level);
    spot = spot_at(210.0f, 0.0f);
    CHECK(spot.building == &level.buildings[0] && !spot.shadow);
    CLOSE(spot.border, 10.0, 1e-3);
    CHECK(spot_at(285.0f, 0.0f).shadow);  /* to the east */
    CHECK(!spot_at(195.0f, 0.0f).shadow); /* not to the west */

    pc_init_world(&world);
    pc_apply_level(&world, &level, &network);
    CHECK(world.building_count == 1);
    for (i = 0; i < 600; i++) {
        pc_step_world(&world, &(PC_INPUT){.controls = throttle});
        farthest = fmaxf(farthest, world.car.collider.center[0]);
    }
    /* It reached the wall at 200 and no more than its own half length. */
    CHECK(farthest > 150.0f && farthest < 185.0f);

    /* Many buildings near something do not leave the next one unsolved. */
    level.building_count = 0;
    for (i = 0; i < 30; i++) { /* posts by the cones */
        level.buildings[level.building_count++] =
            (PC_BUILDING){100.0f + (float)i * 6.0f, 75.0f, 4.0f, 4.0f, 1,
                           PC_BUILDING_PLAIN, 0.0f, NULL};
    }
    level.buildings[level.building_count++] =
        (PC_BUILDING){60.0f, -20.0f, 20.0f, 40.0f, 1,
                       PC_BUILDING_PLAIN, 0.0f, NULL};
    pc_init_world(&world);
    pc_apply_level(&world, &level, &network);
    for (i = 0; i < 360; i++) {
        pc_step_world(&world, &(PC_INPUT){.controls = throttle});
    }
    CHECK(world.car.collider.center[0] < 60.0f);
}

/* One by name is as solid as it is turned, and has a soft shadow of its own. */
static void test_named_buildings(void)
{
    const PC_BUILDING *b = &level.buildings[0];
    char error[128];
    PC_HIT_REF hit;

    CHECK(pc_parse_level(&level, "building flats 200 100 angle 90", error,
                         sizeof(error)));
    CHECK(b->look == pc_find_building_look("flats") && b->angle == 90.0f);
    CHECK(b->left == 140.0f && b->top == 70.0f && b->width == 120.0f);
    pc_build_road_network(&network, &level);
    pc_init_world(&world);
    CHECK(pc_apply_level(&world, &level, &network) == NULL);
    /* 120 by 60 before it turned */
    CHECK(_pc_find_obstacles(&world, (PC_VEC2){200.0f, 158.0f}, 1.0f, &hit,
                             1) == 1);
    CHECK(_pc_find_obstacles(&world, (PC_VEC2){200.0f, 162.0f}, 1.0f, &hit,
                             1) == 0);
    CHECK(_pc_find_obstacles(&world, (PC_VEC2){232.0f, 100.0f}, 1.0f, &hit,
                             1) == 0);
    CHECK(spot_at(200.0f, 100.0f).building == NULL); /* not in the ground's */
    CHECK(!spot_at(240.0f, 100.0f).shadow);
    CHECK(_pc_get_shade(&level, 236.0f, 120.0f) > 0.9f);
    CHECK(_pc_get_shade(&level, 160.0f, 100.0f) == 0.0f); /* to the west */
    CHECK(_pc_get_shade(&level, 200.0f, 30.0f) == 0.0f);
    CHECK(_pc_get_shade(&level, 320.0f, 100.0f) == 0.0f);
}

/* True if no road comes within 4 px of the building, nor is it in the way. */
static bool is_clear(const PC_BUILDING *b)
{
    const float wall_x = fmaxf(fmaxf(b->left - 560.0f, 0.0f),
                               560.0f - b->left - b->width);
    const float wall_y = fmaxf(fmaxf(b->top + 560.0f, 0.0f),
                               -560.0f - b->top - b->height);
    float x, y;
    PC_ROAD_HIT hit;

    for (y = b->top; y <= b->top + b->height; y += 5.0f) {
        for (x = b->left; x <= b->left + b->width; x += 5.0f) {
            pc_find_road(&hit, &network, x, y);
            if (hit.edge < 4.0f) {
                return false;
            }
        }
    }
    /* The square where the car, the cones and the boulder move */
    return hypotf(wall_x, wall_y) > 180.0f &&
           !(b->left < 275.0f && b->left + b->width > -275.0f &&
             b->top < 230.0f && b->top + b->height > -180.0f);
}

static void test_split_lines(void)
{
    static const char *const bad[] = {"split", "split 1", "split a b",
                                      "split 1 2 3"};
    char error[128];
    size_t k;

    for (k = 0; k < sizeof(bad) / sizeof(bad[0]); k++) {
        CHECK(!pc_parse_level(&level, bad[k], error, sizeof(error)));
    }
    CHECK(pc_parse_level(&level, "split 10 -20", error, sizeof(error)));
    CHECK(level.split_count == 1 && level.splits[0][0] == 10.0f &&
          level.splits[0][1] == -20.0f);
}

/*
 * Parked vehicles parse, stand still when left alone and are pushed when
 * rammed.
 */
static void test_parked(void)
{
    static const char *const bad[] = {
        "parked", "parked tank 0 0 0", "parked wagon 0 0",
        "parked wagon 0 0 north", "road 80\n0 0\nparked wagon 0 0 0"};
    PC_CONTROLS input = {.throttle = 0.0f};
    char error[128];
    PC_BODY *body;
    size_t k;
    int i;

    for (k = 0; k < sizeof(bad) / sizeof(bad[0]); k++) {
        CHECK(!pc_parse_level(&level, bad[k], error, sizeof(error)));
    }
    {
        char many[32 * (PC_MAX_PARKED + 1)] = "";

        for (i = 0; i <= PC_MAX_PARKED; i++) {
            strcat(many, "parked wagon 0 0 0\n");
        }
        CHECK(!pc_parse_level(&level, many, error, sizeof(error)));
    }
    CHECK(pc_parse_level(&level, "parked delivery_a 100 0 45", error,
                         sizeof(error)));
    CHECK(level.parked_count == 1 &&
          level.parked[0].kind == PC_FLEET_DELIVERY_A);
    pc_build_road_network(&network, &level);
    pc_init_world(&world);
    CHECK(world.parked_count == 0);
    pc_apply_level(&world, &level, &network);
    body = &world.parked[0];
    CHECK(world.parked_count == 1);
    CLOSE(body->shape.angle, 45.0, 1e-4);
    /* The inertia of the box, whichever way it is turned. */
    CLOSE(body->inverse_inertia,
          12.0 / (1200.0 * (41.0 * 41.0 + 16.0 * 16.0)), 1e-9);
    for (i = 1; i < PC_WORLD_BODY_COUNT; i++) {
        PC_VEC2 away = {0.0f, 100000.0f}; /* out of the way */

        pc_translate_polygon(&world.bodies[i].shape, away);
    }
    for (i = 0; i < 600; i++) {
        pc_step_world(&world, &(PC_INPUT){.controls = input});
    }
    CLOSE(body->shape.center[0], 100.0, 0.01);
    CLOSE(body->shape.center[1], 0.0, 0.01);

    input.throttle = 1.0f; /* the car starts west of it, facing east */
    for (i = 0; i < 240; i++) {
        pc_step_world(&world, &(PC_INPUT){.controls = input});
    }
    CHECK(body->shape.center[0] > 101.0f);
    CHECK(world.car.collider.center[0] < body->shape.center[0]);
}

/* No parked vehicle touches a building, another one or the car's start. */
static void check_parked_room(void)
{
    static PC_CONTROLS still;
    PC_VEC2 at[PC_MAX_PARKED];
    int i;

    CHECK(level.parked_count >= 3);
    for (i = 0; i < world.parked_count; i++) {
        at[i][0] = world.parked[i].shape.center[0];
        at[i][1] = world.parked[i].shape.center[1];
    }
    for (i = 0; i < 600; i++) {
        pc_step_world(&world, &(PC_INPUT){.controls = still});
    }
    for (i = 0; i < world.parked_count; i++) {
        CHECK(hypotf(world.parked[i].shape.center[0] - at[i][0],
                     world.parked[i].shape.center[1] - at[i][1]) < 0.1f);
    }
}

/* The shipped level. */
static void test_file(void)
{
    char error[128] = "";
    PC_TERRAIN_MAP map;
    int i, j, types = 0, bays = 0, oneways = 0, closed = 0, wide_oneway = 0, junctions = 0, medians = 0, wrong = 0;

    CHECK(pc_parse_level(&level, read_level_text(PC_LEVEL_FILE), error,
                         sizeof(error)));
    CHECK(pc_build_road_network(&network, &level));

    for (i = 0; i < network.count; i++) {
        types |= 1 << network.paths[i].type;
        bays += network.paths[i].parking != 0;
    }
    CHECK(types == 7 && bays > 0);
    CHECK(level.building_count > 10);
    for (i = 0; i < level.building_count; i++) {
        if (!is_clear(&level.buildings[i])) {
            printf("building %d is in the way\n", i);
            failures++;
        }
    }
    for (i = 0, j = 0; i < network.count; i++) {
        closed += network.paths[i].closed;
        j |= network.paths[i].parking;
        wide_oneway |= network.paths[i].oneway && network.paths[i].lanes >= 4;
    }
    CHECK(closed > 0 && wide_oneway);
    CHECK(j == (PC_PARKING_LEFT | PC_PARKING_RIGHT));
    for (i = 0, j = 0; i < network.count; i++) {
        j |= 1 << network.paths[i].lanes;
        oneways += network.paths[i].oneway;
    }
    CHECK(j & 1 << 1 && j & 1 << 2 && j & 1 << 4 && j & 1 << 8 && oneways >= 2);
    CHECK(spot_at(0.0f, 0.0f).terrain == PC_TERRAIN_ASPHALT);

    pc_init_world(&world);
    CHECK(pc_apply_level(&world, &level, &network) == NULL);
    map = pc_get_world_map(&world);
    for (i = 0; i < PC_MAP_SIDE * PC_MAP_SIDE; i++) {
        const float x = map.origin_x + (i % PC_MAP_SIDE + 0.5f) * PC_TILE_SIZE;
        const float y = map.origin_y + (i / PC_MAP_SIDE + 0.5f) * PC_TILE_SIZE;
        const PC_SPOT spot = spot_at(x, y);

        junctions += spot.road.roads > 1;
        medians += spot.median;
        wrong += world.tiles[i] != spot.terrain;
    }
    CHECK(junctions > 0 && medians > 0);
    CHECK(wrong == 0);
    check_parked_room();
}

int main(void)
{
    test_parser();
    test_noise();
    test_spots();
    test_streets();
    test_buildings();
    test_named_buildings();
    test_split_lines();
    test_parked();
    test_file();

    return report();
}
