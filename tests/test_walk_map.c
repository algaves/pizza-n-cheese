/* The pavements and crossings built from the roads. */
#include <string.h>
#include <time.h>

#include "check.h"
#include "pc/world.h"
#include "read_level.h"

#include "people_internal.h"

static PC_LEVEL level;
static PC_ROAD_NETWORK network;
static PC_WORLD world;
static char text[PC_MAX_LEVEL_BYTES];

/* The level of a file with people added. */
static void load(const char *path)
{
    char error[128] = "";
    const char *wrong;

    snprintf(text, sizeof(text), "%s\npeople 192\n", read_level_text(path));
    CHECK(pc_parse_level(&level, text, error, sizeof(error)));
    CHECK(pc_build_road_network(&network, &level));
    pc_init_world(&world);
    wrong = pc_apply_level(&world, &level, &network);
    if (wrong != NULL || error[0] != '\0') {
        printf("%s%s\n", error, wrong != NULL ? wrong : "");
    }
    CHECK(wrong == NULL);
    {
        const clock_t start = clock();

        CHECK(pc_build_walk_map(&world.people.map, &level, &network, &world));
        printf("walk map built in %.2f s\n",
               (double)(clock() - start) / CLOCKS_PER_SEC);
    }
}

static void print_counts(const char *name)
{
    const PC_WALK_MAP *map = &world.people.map;
    int i, dead = 0, lit = 0;
    float length = 0.0f;

    for (i = 0; i < map->walk_count; i++) {
        dead += (map->walks[i].ends[0] == PC_NO_CORNER) +
                (map->walks[i].ends[1] == PC_NO_CORNER);
        length += map->walks[i].length;
    }
    for (i = 0; i < map->crossing_count; i++) {
        lit += map->crossings[i].controller >= 0;
    }
    printf("%s: %d walks (%.0f px), %d points, %d corners, %d crossings "
           "(%d lit), %d dead ends\n",
           name, map->walk_count, length, map->point_count, map->corner_count,
           map->crossing_count, lit, dead);
}

/*
 * Every few px of every walk: clear of what stands, and, on a pavement, off
 * the road.
 */
static void test_pavements(void)
{
    const PC_WALK_MAP *map = &world.people.map;
    int i, bad = 0, grazed = 0, road = 0, sampled = 0;

    for (i = 0; i < map->walk_count; i++) {
        const PC_WALK *walk = &map->walks[i];
        float along;

        CHECK(walk->count >= 2);
        CHECK(walk->length > 0.0f);
        for (along = 0.0f; along <= walk->length; along += 2.0f) {
            PC_VEC2 point, way;
            PC_HIT_REF near;
            PC_SPOT spot;

            pc_get_walk_point(map, i, along, point, way);
            pc_get_level_spot(&spot, &level, &network, point[0], point[1]);
            sampled++;
            road += walk->crossing < 0 && spot.road.roads != 0;
            /* 2 px: a person's middle is well clear of what stands. */
            if (walk->crossing < 0) {
                bad += spot.building != NULL ||
                       spot.terrain == PC_TERRAIN_SEA ||
                       _pc_find_obstacles(&world, point, 2.0f, &near, 1) != 0;
            } else {
                grazed +=
                    _pc_find_obstacles(&world, point, 0.0f, &near, 1) != 0;
            }
        }
    }
    printf("%d on a road, %d of %d samples not clear, %d graze a post\n", road,
           bad, sampled, grazed);
    CHECK(sampled > 0);
    CHECK(road == 0);
    CHECK(bad == 0);
    /* A light on a zebra's line: one crossing of the shipped level. */
    CHECK(grazed <= 1);
    /* The points themselves all are. */
    for (i = 0, bad = 0; i < map->walk_count; i++) {
        const PC_WALK *walk = &map->walks[i];
        int k;

        for (k = 0; walk->crossing < 0 && k < walk->count; k++) {
            const float *p = map->points[walk->first + k];
            const _PC_WALKER b = {NULL, &level, &network, &world, NULL};

            bad += !_pc_is_walk_clear(&b, p[0], p[1]);
        }
    }
    CHECK(bad == 0);
}

static void test_links(void)
{
    const PC_WALK_MAP *map = &world.people.map;
    const PC_TRAFFIC_MAP *traffic = &world.traffic.map;
    int i, k, n;

    for (i = 0; i < map->corner_count; i++) {
        const PC_CORNER *c = &map->corners[i];

        for (k = 0; k < c->count; k++) {
            const PC_WALK *walk = &map->walks[c->walks[k]];
            const int end = walk->ends[0] == i ? 0 : 1;
            const float *p =
                map->points[walk->first + end * (walk->count - 1)];

            CHECK(walk->ends[end] == i);
            CHECK(hypotf(p[0] - c->at[0], p[1] - c->at[1]) < 0.01f);
        }
    }
    /* And the other way: no corner had more walks than it holds. */
    for (i = 0; i < map->walk_count; i++) {
        for (n = 0; n < 2; n++) {
            const int end = map->walks[i].ends[n];
            int listed = 0;

            for (k = 0; end != PC_NO_CORNER && k < map->corners[end].count;
                 k++) {
                listed += map->corners[end].walks[k] == i;
            }
            CHECK(end == PC_NO_CORNER || listed > 0);
        }
    }
    CHECK(map->crossing_count > 0);
    for (i = 0; i < map->crossing_count; i++) {
        const PC_CROSSING *c = &map->crossings[i];
        const PC_WALK *walk = &map->walks[c->walk];

        CHECK(walk->crossing == i);
        CHECK(walk->ends[0] != PC_NO_CORNER && walk->ends[1] != PC_NO_CORNER);
        CHECK(i >= map->junction_first[c->junction] &&
              i < map->junction_first[c->junction + 1]);
        CHECK(c->turns != 0);
        CHECK(c->lane_count[0] + c->lane_count[1] > 0);
        CHECK((c->controller >= 0) == (c->phase >= 0));
        CHECK(c->controller == traffic->junctions[c->junction].controller);
        for (n = 0; n < 2; n++) {
            for (k = 0; k < c->lane_count[n]; k++) {
                const PC_TRACK *lane = &traffic->tracks[c->lanes[n] + k];

                CHECK((n == 0 ? lane->junction : lane->from) == c->junction);
                CHECK(n == 1 || c->phase < 0 || lane->phase == c->phase ||
                      (c->phase == PC_PHASE_BOTH &&
                       (lane->phase == PC_PHASE_FIRST ||
                        lane->phase == PC_PHASE_SECOND)));
            }
        }
    }
}

static void test_point(void)
{
    static PC_WALK_MAP map;
    PC_VEC2 point, way;

    map.walks[0] = (PC_WALK){0, 3, {PC_NO_CORNER, PC_NO_CORNER}, -1, 30.0f};
    map.points[1][0] = 10.0f;
    map.points[2][0] = 10.0f;
    map.points[2][1] = 20.0f;
    pc_get_walk_point(&map, 0, 15.0f, point, way);
    CLOSE(point[0], 10.0f, 1e-4f);
    CLOSE(point[1], 5.0f, 1e-4f);
    CLOSE(way[1], 1.0f, 1e-4f);
    pc_get_walk_point(&map, 0, 99.0f, point, way);
    CLOSE(point[1], 20.0f, 1e-4f);
}

static void test_line(void)
{
    static const char *const bad[] = {
        "people",        "people 193",  "people -1",    "people 1.5",
        "people 3 nobody", "people 3 kid kid", "events", "events off",
        "people 1 student sunhat swimmer grower parasol kid shopper scarf "
        "trunks twopiece strawhat"};
    char error[128];
    int i;

    for (i = 0; i < COUNT(bad); i++) {
        CHECK(!pc_parse_level(&level, bad[i], error, sizeof(error)));
    }
    CHECK(pc_parse_level(&level, "people 7", error, sizeof(error)));
    CHECK(level.people_count == 7 && level.cast_count == 8 && !level.events);
    CHECK(pc_parse_level(&level, "people 192 kid courier_woman\nevents on",
                         error, sizeof(error)));
    CHECK(level.cast_count == 2 && level.cast[0] == PC_PERSON_KID && level.events);
}

static void test_frames(void)
{
    PC_PERSON p = {0};
    PC_PERSON_FRAME f;

    p.kind = PC_PERSON_KID;
    p.move = PC_MOVE_WALK;
    p.distance = 2.05f * 9.5f;
    CHECK(pc_get_person_frame(&p).column == 1);
    p.move = PC_MOVE_RUN;
    p.distance = 3.8f * 2.5f;
    f = pc_get_person_frame(&p);
    CHECK(f.atlas == PC_ATLAS_RUN && f.column == 2);
    p.kind = PC_PERSON_MEDIC_MAN; /* he has a run of his own */
    f = pc_get_person_frame(&p);
    CHECK(f.atlas == PC_ATLAS_RUN && f.column == 2);
    p.kind = PC_PERSON_KID; /* who has nothing of the beach stands */
    p.move = PC_MOVE_SIT;
    f = pc_get_person_frame(&p);
    CHECK(f.atlas == PC_ATLAS_WALK && f.column == 8);
    p.move = PC_MOVE_LEAP;
    p.steps = 0;
    CHECK(pc_get_person_frame(&p).column == 10);
    p.steps = 12; /* 0.1 s */
    f = pc_get_person_frame(&p);
    CHECK(f.column == 11 && f.lift > 0.0f);
    p.steps = 120;
    CHECK(pc_get_person_frame(&p).column == 12);
    p.move = PC_MOVE_TUMBLE;
    p.steps = 24;
    CHECK(pc_get_person_frame(&p).column == 14);
}

/* Each limit passed is told. Boulevards: with their median's corners. */
static void test_limits(int roads, const char *kind, float width,
                        const char *told)
{
    char error[128] = "";
    const char *wrong;
    size_t used = 0;
    int i;

    /* A prop of its own: no trees by rules, which would not fit first. */
    used += (size_t)snprintf(text, sizeof(text),
                             "people 1\nprop fir 4400 4400\n");
    for (i = 0; i < 2 * roads; i++) {
        const float at = -4000.0f + 8000.0f * (float)(i / 2) / (roads - 1);

        used += (size_t)snprintf(
            text + used, sizeof(text) - used,
            i % 2 == 0 ? "road %g %s\n-4400 %g\n4400 %g\nend\n"
                       : "road %g %s\n%g -4400\n%g 4400\nend\n",
            width, kind, at, at);
    }
    CHECK(pc_parse_level(&level, text, error, sizeof(error)));
    CHECK(pc_build_road_network(&network, &level));
    pc_init_world(&world);
    wrong = pc_apply_level(&world, &level, &network);
    printf("%s\n", wrong != NULL ? wrong : "fits");
    CHECK(wrong != NULL && strcmp(wrong, told) == 0);
}

/* Long streets side by side, with few junctions: too many points. */
static void test_long(void)
{
    char error[128] = "";
    const char *wrong;
    size_t used;
    int i;

    used = (size_t)snprintf(text, sizeof(text),
                            "people 1\nprop fir 4400 4400\n"
                            "road 104\n-3900 -4400\n-3900 4400\nend\n"
                            "road 104\n3900 -4400\n3900 4400\nend\n");
    for (i = 0; i < 40; i++) {
        const int y = -3900 + 200 * i;

        used += (size_t)snprintf(text + used, sizeof(text) - used,
                                 "road 104\n-4400 %d\n4400 %d\nend\n", y, y);
    }
    CHECK(pc_parse_level(&level, text, error, sizeof(error)));
    CHECK(pc_build_road_network(&network, &level));
    pc_init_world(&world);
    wrong = pc_apply_level(&world, &level, &network);
    printf("%s\n", wrong != NULL ? wrong : "fits");
    CHECK(wrong != NULL && strcmp(wrong, "too many walk points") == 0);
}

/* Without a people line there is nothing. */
static void test_none(void)
{
    char error[128] = "";
    static PC_PEOPLE none;

    CHECK(pc_parse_level(&level, read_level_text(PC_LEVEL_FILE), error,
                         sizeof(error)));
    CHECK(pc_build_road_network(&network, &level));
    pc_init_world(&world);
    CHECK(pc_apply_level(&world, &level, &network) == NULL);
    CHECK(memcmp(&world.people, &none, sizeof(none)) == 0);
}

int main(void)
{
    test_line();
    test_frames();
    test_point();
    load(PC_LEVEL_FILE);
    print_counts("city");
    /* 4 corners a junction and the medians'; every zebra. */
    CHECK(world.people.map.corner_count == 114);
    CHECK(world.people.map.crossing_count == 51);
    test_pavements();
    test_links();
    load(PC_MAP_FILE);
    print_counts("map");
    CHECK(world.people.map.corner_count == 900);
    CHECK(world.people.map.crossing_count == 463);
    test_pavements();
    test_links();
    test_none();
    test_long();
    test_limits(19, "street", 104.0f, "too many junctions");
    test_limits(17, "boulevard", 160.0f, "too many corners");

    return report();
}
