/* The lights, and who passes a junction, on the shipped level. */
#include <string.h>

#include "check.h"
#include "pc/world.h"
#include "read_level.h"

#define SECOND 120  /* steps */
#define CREPT 4.0f /* pixels past its line that it may stop */

static const PC_CONTROLS idle;
static PC_LEVEL level;
static PC_ROAD_NETWORK network;
static PC_WORLD world;
static char text[PC_MAX_LEVEL_BYTES + 32];

static const PC_TRAFFIC *const traffic = &world.traffic;
static const PC_TRAFFIC_MAP *const map = &world.traffic.map;

static void start(int count, int people)
{
    level.people_count = people;
    level.traffic_count = count;
    pc_init_world(&world);
    pc_apply_level(&world, &level, &network);
}

static void read_file(void)
{
    char error[128];

    snprintf(text, sizeof(text), "%s\npeople %d\n",
             read_level_text(PC_LEVEL_FILE), PC_MAX_PEOPLE);
    CHECK(pc_parse_level(&level, text, error, sizeof(error)));
    CHECK(pc_build_road_network(&network, &level));
}

/* Each phase has its turn, never both, and an amber before every red. */
static void test_cycle(void)
{
    int controller, phase;
    uint32_t step;

    for (controller = 0; controller < 3; controller++) {
        for (phase = 0; phase < 2; phase++) {
            PC_LAMP last = pc_get_lamp(controller, phase, 0);
            int greens = 0;

            for (step = 1; step < 60 * SECOND; step++) {
                const PC_LAMP lamp = pc_get_lamp(controller, phase, step);

                greens += lamp == PC_LAMP_GREEN && last != lamp;
                CHECK(lamp == PC_LAMP_RED ||
                      pc_get_lamp(controller, 1 - phase, step) == PC_LAMP_RED);
                CHECK(lamp == last || (int)lamp == ((int)last + 2) % 3);
                last = lamp;
            }
            CHECK(greens >= 2);
        }
    }
}

/* The split road's two ways: one ahead, both over before the other road's. */
static void test_split_cycle(void)
{
    uint32_t step;
    int first = 0, second = 0;

    for (step = 0; step < 60 * SECOND; step++) {
        const PC_LAMP a = pc_get_lamp(1, PC_PHASE_FIRST, step);
        const PC_LAMP b = pc_get_lamp(1, PC_PHASE_SECOND, step);
        const PC_LAMP both = pc_get_lamp(1, PC_PHASE_BOTH, step);

        CHECK((a == PC_LAMP_RED && b == PC_LAMP_RED) || both != PC_LAMP_RED);
        CHECK((a != PC_LAMP_GREEN && b != PC_LAMP_GREEN) ||
              both == PC_LAMP_GREEN);
        CHECK(both == PC_LAMP_RED ||
              pc_get_lamp(1, PC_PHASE_SIDE, step) == PC_LAMP_RED);
        first += a == PC_LAMP_GREEN && b == PC_LAMP_RED;
        second += b == PC_LAMP_GREEN && a == PC_LAMP_AMBER;
    }
    CHECK(first > 0 && first == second);
}

/* Of one split, wherever the level has it. */
static void check_split(void)
{
    int i, k = 0, first = -1;

    for (i = 0; i < map->lane_count; i++) {
        const PC_TRACK *lane = &map->tracks[i];

        if (lane->phase >= 0 && lane->lane == 0) {
            CHECK(map->lights[k++].phase == lane->phase);
        }
        first = lane->phase == PC_PHASE_FIRST ? i : first;
    }
    CHECK(k == map->light_count && first >= 0);
    for (i = 0; i < map->lane_count && first >= 0; i++) {
        const PC_TRACK *lane = &map->tracks[i];

        /* All that share the lights have the same cycle. */
        CHECK(lane->phase < 0 ||
              (lane->phase >= PC_PHASE_SIDE) ==
                  (map->junctions[lane->junction].controller ==
                   map->junctions[map->tracks[first].junction].controller));
    }
    for (i = map->lane_count; i < map->track_count; i++) {
        const PC_TRACK *a = &map->tracks[i];
        const int phase = map->tracks[a->from].phase;

        for (k = map->lane_count; k < map->track_count; k++) {
            const PC_TRACK *b = &map->tracks[k];

            CHECK((phase != PC_PHASE_FIRST && phase != PC_PHASE_SECOND) ||
                  b->junction != a->junction ||
                  map->tracks[b->from].phase != phase ||
                  !(a->conflicts >> b->turn & 1));
        }
    }
}

static void test_splits(void)
{
    static PC_JUNCTION junctions[PC_MAX_JUNCTIONS];
    const int count = map->junction_count;
    int i, found = 0;

    memcpy(junctions, map->junctions, sizeof(junctions));
    level.split_count = 1;
    for (i = 0; i < count && found == 0; i++) {
        level.splits[0][0] = junctions[i].center[0];
        level.splits[0][1] = junctions[i].center[1];
        pc_init_world(&world);
        if (pc_apply_level(&world, &level, &network) == NULL) {
            check_split();
            found++;
        } /* else it has no lights, or no left turn that waits */
    }
    CHECK(found > 0);
    /* Not twice, and not where there is no junction. */
    level.split_count = 2;
    level.splits[1][0] = level.splits[0][0];
    level.splits[1][1] = level.splits[0][1];
    pc_init_world(&world);
    CHECK(pc_apply_level(&world, &level, &network) != NULL);
    level.split_count = 1;
    level.splits[0][0] += 100.0f;
    pc_init_world(&world);
    CHECK(pc_apply_level(&world, &level, &network) != NULL);
    level.split_count = 0;
}

static void test_posts(void)
{
    int i, k, lit = 0;

    for (i = 0; i < map->junction_count; i++) {
        lit += map->junctions[i].controller >= 0;
    }
    printf("%d of %d junctions have lights: %d posts, %d controllers\n", lit,
           map->junction_count, map->light_count, map->controller_count);
    CHECK(lit > 0 && map->light_count > 2 * lit);
    for (i = 0; i < map->light_count; i++) {
        const PC_LIGHT *light = &map->lights[i];
        PC_SPOT spot;

        CHECK(light->controller >= 0 &&
              light->controller < map->controller_count);
        CHECK(light->phase >= 0 && light->phase <= PC_PHASE_BOTH);
        /* On the sidewalk, off the road and off the walls. */
        pc_get_level_spot(&spot, &level, &network, light->foot[0],
                          light->foot[1]);
        CHECK(spot.building == NULL && !spot.median);
        CHECK(spot.road.roads == 0 || spot.road.edge > 2.9f);
        for (k = 0; k < i; k++) {
            CHECK(hypotf(light->foot[0] - map->lights[k].foot[0],
                         light->foot[1] - map->lights[k].foot[1]) > 10.0f);
        }
    }
    for (i = 0; i < map->lane_count; i++) {
        const PC_TRACK *lane = &map->tracks[i];

        CHECK((lane->phase >= 0) ==
              (map->junctions[lane->junction].controller >= 0));
        CHECK(lane->length >= PC_LEAST_LANE);
    }
}

static int count_traffic_hits(void)
{
    int i, count = 0;

    for (i = 0; i < world.hit_count; i++) {
        count += world.hits[i].a.type == PC_HIT_TRAFFIC ||
                 world.hits[i].b.type == PC_HIT_TRAFFIC;
    }
    return count;
}

/* No turn is held by two whose ways cross. */
static void check_grants(void)
{
    const PC_TRAFFIC_CAR *a, *b;
    int i, k;

    for (a = traffic->cars; a < traffic->cars + traffic->count; a++) {
        for (b = traffic->cars; b < a; b++) {
            for (i = 0; i < a->held_count; i++) {
                for (k = 0; k < b->held_count; k++) {
                    const PC_TRACK *p = &map->tracks[a->held[i]];
                    const PC_TRACK *q = &map->tracks[b->held[k]];

                    CHECK(p->junction != q->junction ||
                          !(p->conflicts >> q->turn & 1));
                }
            }
        }
    }
}

/* Over the line only with the right to, and not when the light is red. */
static void check_line(const PC_TRAFFIC_CAR *car, bool *past)
{
    const PC_TRACK *lane = &map->tracks[car->route[0]];
    const float nose = car->along + pc_fleet[car->kind].length / 2.0f;
    const bool over = car->route[0] >= map->lane_count || nose > lane->length + CREPT;

    if (over && !*past && car->route[0] < map->lane_count) {
        CHECK(car->held_count > 0);
        CHECK(lane->phase < 0 ||
              pc_get_lamp(map->junctions[lane->junction].controller,
                          lane->phase, traffic->step) != PC_LAMP_RED);
    }
    *past = over;
}

/*
 * True as its light turns red, if it has stood at the line for all of the green
 * and the amber.
 */
static bool has_lost_green(const PC_TRAFFIC_CAR *car)
{
    const PC_TRACK *lane = &map->tracks[car->route[0]];
    const int controller = map->junctions[lane->junction].controller;

    return car->route[0] < map->lane_count && lane->phase >= 0 &&
           car->stood > 7 * SECOND &&
           car->along + pc_fleet[car->kind].length / 2.0f >
               lane->length - 25.0f &&
           pc_get_lamp(controller, lane->phase, traffic->step) ==
               PC_LAMP_RED &&
           pc_get_lamp(controller, lane->phase, traffic->step - 1) ==
               PC_LAMP_AMBER;
}

/*
 * The most that fit, for a while: they flow, and nothing touches; with people
 * at the crossings, at least px_per_s each.
 */
static void test_crowd(int people, float px_per_s)
{
    bool past[PC_MAX_TRAFFIC] = {false};
    float moved[PC_MAX_TRAFFIC] = {0.0f};
    int i, k, hits = 0, longest = 0, lost = 0;

    start(PC_MAX_TRAFFIC, people);
    CHECK(traffic->count == PC_MAX_TRAFFIC);
    for (i = 0; i < 180 * SECOND; i++) {
        pc_step_world(&world, &(PC_INPUT){.controls = idle});
        hits += count_traffic_hits();
        check_grants();
        for (k = 0; k < traffic->count; k++) {
            const PC_TRAFFIC_CAR *car = &traffic->cars[k];

            check_line(car, &past[k]);
            moved[k] += fabsf(car->vehicle.velocity[0]) * car->vehicle.ppu /
                        (float)SECOND;
            lost += has_lost_green(car);
            longest = car->still > longest ? car->still : longest;
        }
    }
    printf("%d people: %d hits, at most %d s standing, %d lost a green\n",
           world.people.count, hits, longest / SECOND, lost);
    CHECK(hits == 0);
    CHECK(longest < 60 * SECOND);
    CHECK(lost < 20); /* some 24 if nobody passes at the amber */
    for (k = 0; k < traffic->count; k++) {
        CHECK(moved[k] > 180.0f * px_per_s);
    }
}

int main(void)
{
    read_file();
    test_cycle();
    test_split_cycle();
    start(0, 0);
    CHECK(traffic->count == 0);
    start(1, 0);
    test_posts();
    test_splits();
    test_crowd(0, 10.0f);
    test_crowd(PC_MAX_PEOPLE, 7.0f);

    return report();
}
