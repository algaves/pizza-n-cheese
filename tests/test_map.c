/* The shipped level: it loads whole and its traffic flows. */
#include <string.h>

#include "check.h"
#include "pc/world.h"
#include "read_level.h"

#define SECOND 120 /* steps */

static const PC_CONTROLS idle;
static PC_LEVEL level;
static PC_ROAD_NETWORK network;
static PC_WORLD world;

/* How many lanes can be reached from the first, forward or backward. */
static int count_reached(const PC_TRAFFIC_MAP *map, bool forward)
{
    static bool seen[PC_MAX_TRACKS];
    int count = 1, i, again = 1;

    memset(seen, 0, sizeof(seen));
    seen[0] = true;
    while (again) {
        again = 0;
        for (i = map->lane_count; i < map->track_count; i++) {
            const int from = forward ? map->tracks[i].from : map->tracks[i].next;
            const int to = forward ? map->tracks[i].next : map->tracks[i].from;

            if (seen[from] && !seen[to]) {
                seen[to] = true;
                count++;
                again = 1;
            }
        }
    }
    return count;
}

/* Where the player starts and waits, for three minutes. */
static void test_flow(void)
{
    int i, k, hits = 0, longest = 0;

    for (i = 0; i < 180 * SECOND; i++) {
        pc_step_world(&world, &idle);
        for (k = 0; k < world.hit_count; k++) {
            hits += world.hits[k].a.type == PC_HIT_TRAFFIC ||
                    world.hits[k].b.type == PC_HIT_TRAFFIC;
        }
        for (k = 0; k < world.traffic.count; k++) {
            const int still = world.traffic.cars[k].still;

            longest = still > longest ? still : longest;
        }
    }
    printf("%d hits, at most %d s standing\n", hits, longest / SECOND);
    CHECK(hits == 0);
    CHECK(longest < 60 * SECOND);
}

int main(void)
{
    const PC_TRAFFIC_MAP *map = &world.traffic.map;
    char error[128] = "";
    const char *wrong;

    CHECK(pc_parse_level(&level, read_level_text(PC_MAP_FILE), error,
                         sizeof(error)));
    CHECK(pc_build_road_network(&network, &level));
    pc_init_world(&world);
    wrong = pc_apply_level(&world, &level, &network);
    if (wrong != NULL || error[0] != '\0') {
        printf("%s%s\n", error, wrong != NULL ? wrong : "");
    }
    CHECK(wrong == NULL);
    CHECK(world.traffic.count == level.traffic_count);
    printf("%d buildings, %d junctions, %d lanes\n", level.building_count,
           map->junction_count, map->lane_count);
    CHECK(map->lane_count > 0);
    CHECK(count_reached(map, true) == map->lane_count);
    CHECK(count_reached(map, false) == map->lane_count);
    test_flow();

    return report();
}
