/* Trees, lamps and lights: where they are placed, and a car that hits them. */
#include <string.h>

#include "check.h"
#include "pc/world.h"
#include "read_level.h"

#define SIDEWAYS 18.0f /* pixels: half the widest vehicle, a pot and some room */

static PC_LEVEL level;
static PC_ROAD_NETWORK network;
static PC_WORLD world, again;
static PC_PLAYER *const player = &world.players[0];

static void read_file(void)
{
    char error[128];

    CHECK(pc_parse_level(&level, read_level_text(PC_LEVEL_FILE), error,
                         sizeof(error)));
    CHECK(pc_build_road_network(&network, &level));
}

static float get_wall_distance(const PC_PROP *prop)
{
    float nearest = 1e6f;
    int i;

    for (i = 0; i < level.building_count; i++) {
        const PC_BUILDING *b = &level.buildings[i];
        const float x = fmaxf(fmaxf(b->left - prop->foot[0],
                                    prop->foot[0] - b->left - b->width), 0.0f);
        const float y = fmaxf(fmaxf(b->top - prop->foot[1],
                                    prop->foot[1] - b->top - b->height), 0.0f);

        nearest = fminf(nearest, hypotf(x, y));
    }
    return nearest;
}

static bool is_far(const PC_PROP *prop, const PC_VEC2 at, float room)
{
    return hypotf(prop->foot[0] - at[0], prop->foot[1] - at[1]) >= room;
}

/* Clear of all that moves, stands or is built, in any level. */
static void check_places(const PC_WORLD *w)
{
    const PC_TRAFFIC_MAP *map = &w->traffic.map;
    int i, k;

    for (i = 0; i < w->props.count; i++) {
        const PC_PROP *prop = &w->props.items[i];
        const float radius = pc_is_tree(prop->kind) ? 7.0f : 3.0f;
        PC_ROAD_HIT road;
        PC_SPOT spot;

        CHECK(prop->kind < PC_PROP_KINDS && prop->shape < PC_TREE_SHAPES);
        pc_get_level_spot(&spot, &level, &network, prop->foot[0],
                          prop->foot[1]);
        pc_find_road(&road, &network, prop->foot[0], prop->foot[1]);
        /* The bays are inside the road's edge. */
        CHECK(road.edge > radius || (spot.median && spot.border > radius));
        CHECK(spot.median || road.roads == 0);
        CHECK(road.other > 40.0f || road.edge > 30.0f);
        CHECK(pc_is_tree(prop->kind) ||
              spot.median == (prop->kind == PC_PROP_LAMP_DOUBLE));
        CHECK(spot.paved || spot.terrain == PC_TERRAIN_GRASS);
        CHECK(get_wall_distance(prop) > radius);
        /* The boulder's way, and half of it. */
        CHECK(fabsf(prop->foot[0]) > 270.0f + 17.0f + radius ||
              fabsf(prop->foot[1] - 200.0f) > 17.0f + radius);
        CHECK(is_far(prop, w->players[0].car.collider.center, 100.0f));
        for (k = 0; k < PC_WORLD_BODY_COUNT; k++) {
            CHECK(is_far(prop, w->bodies[k].shape.center, 50.0f));
        }
        for (k = 0; k < w->parked_count; k++) {
            CHECK(is_far(prop, w->parked[k].shape.center, 35.0f));
        }
        for (k = 0; k < map->light_count; k++) {
            CHECK(is_far(prop, map->lights[k].foot, 25.0f));
        }
        for (k = 0; k < i; k++) {
            CHECK(is_far(prop, w->props.items[k].foot, 25.0f));
        }
        if (pc_is_tree(prop->kind)) {
            for (k = 0; k < map->point_count; k++) {
                const PC_VEC2 at = {map->points[k].x, map->points[k].y};

                CHECK(is_far(prop, at, SIDEWAYS));
            }
        } else {
            /* Its road is on its left, where it reaches out. */
            const float angle = prop->angle / 57.29578f;

            pc_find_road(&road, &network,
                         prop->foot[0] + sinf(angle) * 19.5f,
                         prop->foot[1] - cosf(angle) * 19.5f);
            CHECK(road.roads == 1);
        }
    }
}

/* The signals are solid too: off the roads and clear of what can move. */
static void check_lights(const PC_WORLD *w)
{
    const PC_TRAFFIC_MAP *map = &w->traffic.map;
    float nearest = 1e6f;
    int i, k;

    for (i = 0; i < map->light_count; i++) {
        const float *foot = map->lights[i].foot;
        const PC_PROP post = {{foot[0], foot[1]}, 0.0f, PC_PROP_LAMP, 0};
        PC_ROAD_HIT road;
        PC_SPOT spot;

        pc_get_level_spot(&spot, &level, &network, foot[0], foot[1]);
        pc_find_road(&road, &network, foot[0], foot[1]);
        if (!(road.edge > 3.0f || (spot.median && spot.border > 3.0f))) {
            printf("light %d on the road at %.0f %.0f, edge %.1f\n", i,
                   foot[0], foot[1], road.edge);
            failures++;
        }
        CHECK(is_far(&post, w->players[0].car.collider.center, 100.0f));
        for (k = 0; k < PC_WORLD_BODY_COUNT; k++) {
            CHECK(is_far(&post, w->bodies[k].shape.center, 40.0f));
        }
        for (k = 0; k < w->parked_count; k++) {
            CHECK(is_far(&post, w->parked[k].shape.center, 35.0f));
        }
        for (k = 0; k < map->point_count; k++) {
            nearest = fminf(nearest, hypotf(foot[0] - map->points[k].x,
                                            foot[1] - map->points[k].y));
        }
    }
    printf("%d lights, the nearest %.1f px from a track\n", map->light_count,
           nearest);
    CHECK(nearest >= SIDEWAYS);
    nearest = 1e6f;
    for (i = 0; i < w->props.count; i++) {
        const PC_PROP *prop = &w->props.items[i];

        for (k = 0; k < map->point_count && !pc_is_tree(prop->kind); k++) {
            nearest = fminf(nearest, hypotf(prop->foot[0] - map->points[k].x,
                                            prop->foot[1] - map->points[k].y));
        }
    }
    printf("the nearest lamp %.1f px from a track\n", nearest);
    CHECK(nearest >= SIDEWAYS);
}

static void test_shipped_level(void)
{
    int kinds[PC_PROP_KINDS] = {0}, i;

    pc_init_world(&world);
    CHECK(world.props.count == 0);
    pc_apply_level(&world, &level, &network);
    for (i = 0; i < world.props.count; i++) {
        kinds[world.props.items[i].kind]++;
    }
    printf("%d basils, %d firs, %d palms, %d lamps, %d double\n", kinds[0],
           kinds[1], kinds[2], kinds[3], kinds[4]);
    for (i = 0; i < PC_PROP_KINDS; i++) {
        CHECK(kinds[i] > 0);
    }
    CHECK(world.props.count < PC_MAX_PROPS);
    check_places(&world);
    check_lights(&world);

    pc_init_world(&again);
    pc_apply_level(&again, &level, &network);
    CHECK(again.props.count == world.props.count);
    for (i = 0; i < world.props.count; i++) {
        const PC_PROP *a = &world.props.items[i], *b = &again.props.items[i];

        CHECK(a->foot[0] == b->foot[0] && a->foot[1] == b->foot[1]);
        CHECK(a->angle == b->angle && a->kind == b->kind);
        CHECK(a->shape == b->shape);
    }
}

/* Curved and diagonal roads, and no traffic to put signals. */
static void test_diagonal_level(void)
{
    static const char text[] = "zone grass -900 -900 500 500\n"
                               "building 100 -420 90 60\n"
                               "road 200 boulevard lanes 4\n"
                               "-900 -500\n 0 -350\n 900 300\nend\n"
                               "road 90 street parking\n"
                               "-500 700\n -300 100\n -250 -800\nend\n";
    char error[128];
    int i, turned = 0;

    CHECK(pc_parse_level(&level, text, error, sizeof(error)));
    pc_build_road_network(&network, &level);
    pc_init_world(&world);
    pc_apply_level(&world, &level, &network);
    for (i = 0; i < world.props.count; i++) {
        turned += fabsf(remainderf(world.props.items[i].angle, 90.0f)) > 5.0f;
    }
    CHECK(world.props.count > 40 && turned > 20);
    check_places(&world);
}

/* A tree stops the car, and the hit names it. */
static void test_hit(void)
{
    const PC_CONTROLS idle = {0};
    const PC_PROP tree = {{600.0f, 450.0f}, 0.0f, PC_PROP_FIR, 0};
    /* Beside the way: not what the hit names. */
    const PC_PROP lamp = {{560.0f, 480.0f}, 0.0f, PC_PROP_LAMP, 0};
    PC_VEC2 start = {530.0f, 450.0f};
    PC_VEHICLE *car = &player->car;
    bool hit = false;
    int i;

    pc_init_world(&world);
    world.props.items[0] = lamp;
    world.props.items[1] = tree;
    world.props.count = 2;
    pc_index_world(&world);
    pc_set_polygon_position(&car->collider, start);
    car->chassis.position[0] = start[0] / car->ppu;
    car->chassis.position[1] = start[1] / car->ppu;
    car->velocity[0] = 100.0f / car->ppu;
    for (i = 0; i < 120 && !hit; i++) {
        pc_step_world(&world, &(PC_INPUT){.controls = idle});
        hit = world.hit_count > 0;
    }
    CHECK(hit);
    CHECK(world.hits[0].a.type == PC_HIT_TREE && world.hits[0].a.index == 1);
    CHECK(world.hits[0].b.type == PC_HIT_CAR);
    CHECK(world.hits[0].zone[0] == -1 &&
          world.hits[0].zone[1] == PC_ZONE_FRONT);
    CHECK(world.hits[0].severity[1] > 5.0f);
    /* Its nose on the pot. */
    CLOSE(car->collider.center[0], 600.0 - 7.0 - 20.0, 3.0);
    for (i = 0; i < 120; i++) {
        pc_step_world(&world, &(PC_INPUT){.controls = idle});
        CHECK(car->collider.center[0] < 580.0f);
    }
    CHECK(player->car_damage.zones[PC_ZONE_FRONT] > 0.0f);
}

/* A lamp's post and a traffic light's stop the car too. */
static void test_post_hit(PC_HIT_CLASS type)
{
    const PC_CONTROLS idle = {0};
    const PC_PROP lamp = {{600.0f, 450.0f}, 0.0f, PC_PROP_LAMP, 0};
    PC_VEC2 start = {530.0f, 450.0f};
    PC_VEHICLE *car = &player->car;
    bool hit = false;
    int i;

    pc_init_world(&world);
    if (type == PC_HIT_LAMP) {
        world.props.items[0] = lamp;
        world.props.count = 1;
    } else {
        world.traffic.map.lights[0].foot[0] = 600.0f;
        world.traffic.map.lights[0].foot[1] = 450.0f;
        world.traffic.map.light_count = 1;
    }
    pc_index_world(&world);
    pc_set_polygon_position(&car->collider, start);
    car->chassis.position[0] = start[0] / car->ppu;
    car->chassis.position[1] = start[1] / car->ppu;
    car->velocity[0] = 100.0f / car->ppu;
    for (i = 0; i < 120 && !hit; i++) {
        pc_step_world(&world, &(PC_INPUT){.controls = idle});
        hit = world.hit_count > 0;
    }
    CHECK(hit);
    CHECK(world.hits[0].a.type == type && world.hits[0].a.index == 0);
    CHECK(world.hits[0].b.type == PC_HIT_CAR);
    CHECK(world.hits[0].severity[1] > 5.0f);
    CLOSE(car->collider.center[0], 600.0 - 3.0 - 20.0, 3.0);
    CHECK(player->car_damage.zones[PC_ZONE_FRONT] > 0.0f);
}

static const char *apply(const char *text)
{
    char error[128] = "";

    if (!pc_parse_level(&level, text, error, sizeof(error))) {
        printf("%s\n", error);
        failures++;
    }
    CHECK(pc_build_road_network(&network, &level));
    pc_init_world(&world);

    return pc_apply_level(&world, &level, &network);
}

/* A level with props of its own gets those, and none by the rules. */
static void test_own_props(void)
{
    static const char *const bad[] = {
        "prop", "prop fir 1", "prop oak 1 2", "prop fir 1 2 90",
        "prop lamp 1 2 360", "prop lamp 1 2 -1", "prop lamp 1 2 1.5",
        "prop lamp 1 2 3 4", "prop lamp x 2"};
    static char many[PC_MAX_LEVEL_BYTES];
    char error[128];
    const PC_PROP *items = world.props.items;
    size_t k;
    int i;

    for (k = 0; k < sizeof(bad) / sizeof(bad[0]); k++) {
        CHECK(!pc_parse_level(&level, bad[k], error, sizeof(error)));
    }
#define LAND "zone grass 300 300 400 400\nroad 120 boulevard\n-900 0\n900 0\nend\n"
    CHECK(apply(LAND) == NULL && world.props.count > 50);
    CHECK(apply(LAND "prop fir 400 400\nprop lamp 20 66 180\n"
                     "prop ship 0 -300 45\nprop crane 0 300\n"
                     "prop parasol 50 300\nprop boat 90 300 7\n"
                     "prop palm 100 0\nprop lamp_double -100 0 90") == NULL);
    /* Those without a picture are read, and stay out of the world. */
    CHECK(level.prop_count == 8 && level.props[2].kind == PC_PROP_SHIP);
    CHECK(world.props.count == 4);
    CHECK(items[0].kind == PC_PROP_FIR && items[0].foot[0] == 400.0f &&
          items[0].shape < PC_TREE_SHAPES);
    CHECK(items[1].kind == PC_PROP_LAMP && items[1].angle == 180.0f);
    CHECK(items[2].kind == PC_PROP_PALM);
    CHECK(items[3].kind == PC_PROP_LAMP_DOUBLE && items[3].angle == 90.0f);

    /* Even if none of them has. */
    CHECK(apply(LAND "prop ship 0 -300") == NULL && world.props.count == 0);
    CHECK(world.props.on_road == 0);
    /* On the asphalt it would stop the traffic: left out, and told. */
    CHECK(apply(LAND "prop fir 100 35\nprop fir 500 500") == NULL);
    CHECK(world.props.count == 1 && items[0].foot[0] == 500.0f);
    CHECK(world.props.on_road == 1);
#undef LAND

    strcpy(many, "road 100\n-900 0\n900 0\nend\n");
    for (i = 0; i < PC_MAX_PROPS; i++) {
        strcat(many + 10 * i, "prop fir 9 99\n");
    }
    CHECK(apply(many) == NULL && world.props.count == PC_MAX_PROPS);
    strcat(many, "prop boat 9 99\n");
    CHECK(!pc_parse_level(&level, many, error, sizeof(error)));
}

/* Those a level places are as solid as the others. */
static void test_own_tree_hit(void)
{
    const PC_CONTROLS throttle = {.throttle = 1.0f};
    int i;

    CHECK(apply("prop basil 60 0") == NULL);
    for (i = 0; i < 360; i++) {
        pc_step_world(&world, &(PC_INPUT){.controls = throttle});
    }
    CHECK(player->car.collider.center[0] < 60.0f);
}

int main(void)
{
    read_file();
    test_shipped_level();
    test_hit();
    test_post_hit(PC_HIT_LAMP);
    test_post_hit(PC_HIT_LIGHT);
    test_diagonal_level();
    test_own_props();
    test_own_tree_hit();

    return report();
}
