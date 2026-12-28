/* People: where they come and go, walking, waiting and determinism. */
#include <string.h>

#include "check.h"
#include "pc/timestep.h"
#include "pc/world.h"
#include "read_level.h"

#include "people_internal.h"

#define SECOND 120 /* steps */

static const PC_CONTROLS idle;
static PC_LEVEL level;
static PC_ROAD_NETWORK network;
static PC_WORLD world, other, start;
static PC_PLAYER *const player = &world.players[0];
static char text[PC_MAX_LEVEL_BYTES + 32];

static void load(const char *people)
{
    char error[128] = "";

    snprintf(text, sizeof(text), "%s\n%s\n", read_level_text(PC_LEVEL_FILE),
             people);
    CHECK(pc_parse_level(&level, text, error, sizeof(error)));
    CHECK(pc_build_road_network(&network, &level));
    pc_init_world(&start);
    CHECK(pc_apply_level(&start, &level, &network) == NULL);
}

static float get_distance(const PC_PERSON *p, const PC_CAMERA *view)
{
    return hypotf(p->place[0] - view->position[0],
                  p->place[1] - view->position[1]);
}

/* True if p may be on the road. */
static bool is_off(const PC_PERSON *p)
{
    return p->state == PC_PERSON_CROSSING || p->state > PC_PERSON_WARY;
}

/*
 * True if a point is on a road and not in line with a boulevard's median: the
 * grass stops short of the zebra, but people wait half way over it there.
 */
static bool is_among_lanes(const PC_SPOT *spot)
{
    return spot->road.roads > 1 ||
           (spot->road.roads == 1 &&
            !(spot->road.type == PC_ROAD_BOULEVARD &&
              spot->road.offset < PC_MEDIAN_HALF));
}

/*
 * A minute among the traffic, the player driving part of it: who is calm is
 * off the road, nobody appears or goes in sight, and nobody is
 * counted on a crossing for ever.
 */
static void test_minute(void)
{
    static PC_PERSON last[PC_MAX_PEOPLE];
    float walked = 0.0f;
    int i, k, on_road = 0, calm = 0, crossed = 0, scared = 0;

    world = start;
    pc_step_world(&world, &(PC_INPUT){.controls = idle});
    /* All that the walks in reach call for: parks and verges, fewer. */
    CHECK(world.people.target > PC_MAX_PEOPLE / 8);
    CHECK(world.people.target <= PC_MAX_PEOPLE / 3);
    CHECK(world.people.count == world.people.target);
    for (i = 0; i < 60 * SECOND; i++) {
        PC_CONTROLS controls = {0};
        float sight;
        int on = 0, off = 0, count = 0;

        controls.throttle = i > 30 * SECOND ? 0.4f : 0.0f;
        memcpy(last, world.people.all, sizeof(last));
        pc_step_world(&world, &(PC_INPUT){.controls = controls});
        sight = pc_get_people_sight(&player->view);
        for (k = 0; k < PC_MAX_PEOPLE; k++) {
            const PC_PERSON *p = &world.people.all[k];

            count += p->alive;
            /* Before the step or after it: it may have been counted. */
            off += (p->alive && is_off(p)) ||
                   (last[k].alive && is_off(&last[k]));
            if (p->alive != last[k].alive && !player->sunk) {
                CHECK(get_distance(p, &player->view) > sight + 50.0f);
            }
            if (!p->alive) {
                continue;
            }
            CHECK(p->heading >= 0.0f && p->heading <= 360.0f);
            crossed += p->state == PC_PERSON_CROSSING;
            scared += p->state >= PC_PERSON_WARY;
            if (last[k].alive) {
                walked += hypotf(p->place[0] - last[k].place[0],
                                 p->place[1] - last[k].place[1]);
            }
            if ((i + k) % 60 == 0 && (p->state == PC_PERSON_WALKING ||
                                      p->state == PC_PERSON_STANDING ||
                                      p->state == PC_PERSON_WAITING)) {
                PC_SPOT spot;

                pc_get_level_spot(&spot, &level, &network, p->place[0],
                                  p->place[1]);
                calm++;
                on_road += is_among_lanes(&spot);
            }
        }
        CHECK(count == world.people.count);
        for (k = 0; k < world.people.map.crossing_count; k++) {
            on += world.people.use[k].on;
        }
        /* Who left one in any way is not left behind in its count. */
        CHECK(on <= off);
    }
    printf("%d of %d calm samples on a road, %.0f px walked, %d steps "
           "crossing, %d scared, %d crowded\n",
           on_road, calm, walked, crossed, scared, world.crowded);
    CHECK(calm > 0);
    /* Something may have shoved one off the curb just before. */
    CHECK(on_road * 200 <= calm);
    CHECK(walked > 10000.0f);
}

static void test_same_twice(void)
{
    PC_CONTROLS controls = {0};
    int i;

    controls.throttle = 1.0f;
    memcpy(&other, &start, sizeof(other));
    memcpy(&world, &start, sizeof(world));
    for (i = 0; i < 15 * SECOND; i++) {
        controls.steering = i % 240 < 40 ? 0.5f : 0.0f;
        pc_step_world(&world, &(PC_INPUT){.controls = controls});
        pc_step_world(&other, &(PC_INPUT){.controls = controls});
    }
    CHECK(memcmp(&world.people, &other.people, sizeof(world.people)) == 0);
    CHECK(memcmp(&player->car, &other.players[0].car, sizeof(player->car)) ==
          0);
}

/* People change nothing for who has none of them. */
static void test_none(void)
{
    static PC_PEOPLE none;
    int i;

    load("");
    world = start;
    for (i = 0; i < 2 * SECOND; i++) {
        pc_step_world(&world, &(PC_INPUT){.controls = idle});
    }
    CHECK(memcmp(&world.people, &none, sizeof(none)) == 0);
}

/* Every picture that the table says there is. */
static void test_files(void)
{
    static const char *const kinds[PC_PERSON_ATLASES] = {"", "_run", "_beach"};
    const int folder = (int)(strlen(PC_MAP_FILE) - strlen("level.txt"));
    int i, k;

    for (i = 0; i < PC_PERSON_KINDS; i++) {
        for (k = 0; k < PC_PERSON_ATLASES; k++) {
            char path[1024];
            FILE *file;

            if (!(pc_people[i].atlases & (1u << k))) {
                continue;
            }
            snprintf(path, sizeof(path), "%.*ssprites/person_%s%s.png", folder,
                     PC_MAP_FILE, pc_people[i].name, kinds[k]);
            file = fopen(path, "rb");
            CHECK(file != NULL);
            if (file != NULL) {
                fclose(file);
            }
        }
    }
}

int main(void)
{
    test_files();
    load("people 192");
    test_minute();
    test_same_twice();
    test_none();

    return report();
}
