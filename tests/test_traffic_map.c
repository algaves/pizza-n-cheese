/* The traffic's tracks, on the shipped level and on small ones. */
#include <string.h>

#include "check.h"
#include "pc/traffic.h"

static PC_LEVEL level;
static PC_ROAD_NETWORK network; /* too big for the stack */
static PC_TRAFFIC_MAP map;

static bool build(const char *text)
{
    char error[128];

    CHECK(pc_parse_level(&level, text, error, sizeof(error)));
    pc_build_road_network(&network, &level);
    return pc_build_traffic_map(&map, &network);
}

static void test_small(void)
{
    int i;

    CHECK(!build("road 80\n-500 0\n500 0\nend\n")); /* nothing crosses it */
    CHECK(map.track_count == 0 && map.junction_count == 0);
    CHECK(!build("")); /* no roads */
    /* Lanes that only lead out of the network. */
    CHECK(!build("road 80\n-500 0\n500 0\nend\nroad 80\n0 -500\n0 500\nend\n"));

    /* A ring and a street across it: two T junctions. */
    CHECK(build("road 100 avenue lanes 2\n0 -500\n500 0\n0 500\n"
                "-500 0\nclose\nroad 80\n0 -480\n0 480\nend\n"));
    CHECK(map.junction_count == 2);
    CHECK(map.lane_count == 6);
    CHECK(map.track_count == 6 + 12);
    /* On the right: the ring runs clockwise, so forward is its inside. */
    for (i = 0; i < map.lane_count; i++) {
        const PC_TRACK_POINT *p = &map.points[map.tracks[i].first];

        if (map.tracks[i].road == 1) {
            CLOSE(p->x, map.tracks[i].back ? 16.5 : -16.5, 0.01);
        }
    }
}

/* The tightest radius of three neighbouring points. */
static float get_radius(const PC_TRACK *t)
{
    float radius = 1e6f;
    int i;

    for (i = 1; i < t->count - 1; i++) {
        const PC_TRACK_POINT *p = &map.points[t->first + i];
        const float ax = p->x - p[-1].x, ay = p->y - p[-1].y;
        const float bx = p[1].x - p->x, by = p[1].y - p->y;
        const float turn = fabsf(atan2f(ax * by - ay * bx, ax * bx + ay * by));

        radius = fminf(radius, t->step / fmaxf(turn, 1e-6f));
    }
    return radius;
}

static void check_track(int index)
{
    const PC_TRACK *t = &map.tracks[index];
    int i;

    CHECK(t->step <= PC_TRACK_STEP + 1e-3f);
    CLOSE(t->step * (t->count - 1), t->length, 0.01);
    CHECK(t->next_count > 0);
    CHECK(get_radius(t) >= PC_LEAST_RADIUS);
    for (i = 0; i < t->count; i++) {
        const PC_TRACK_POINT *p = &map.points[t->first + i];
        PC_SPOT spot;

        CHECK(p->speed >= 25.0f && p->speed <= 135.0f);
        if (i > 0) {
            CLOSE(hypotf(p->x - p[-1].x, p->y - p[-1].y), t->step, 0.6);
        }
        pc_get_level_spot(&spot, &level, &network, p->x, p->y);
        CHECK(spot.road.roads > 0 && !spot.median && spot.building == NULL);
        /* Whole vehicles on the road; a wheel cuts the round curbs. */
        CHECK(spot.road.edge < (t->turn < 0 ? -8.0f : -2.0f));
        if (t->turn < 0 && spot.road.roads == 1) {
            const float bay =
                spot.road.parking &
                        (spot.road.right ? PC_PARKING_RIGHT : PC_PARKING_LEFT)
                    ? PC_PARKING_DEPTH
                    : 0.0f;

            CHECK(spot.road.edge < -bay - 8.0f);
        }
    }
}

static void check_turn(int index)
{
    const PC_TRACK *t = &map.tracks[index];
    const PC_TRACK *lane = &map.tracks[t->from], *exit = &map.tracks[t->next];
    PC_VEC2 end, start, unused;
    int i;

    CHECK(lane->turn == -1 && exit->turn == -1);
    CHECK(lane->junction == t->junction && exit->from == t->junction);
    CHECK((t->conflicts >> t->turn & 1) == 0);
    pc_get_track_point(&map, t->from, lane->length, end, unused);
    CLOSE(end[0], map.points[t->first].x, 0.05);
    CLOSE(end[1], map.points[t->first].y, 0.05);
    pc_get_track_point(&map, index, t->length, end, unused);
    pc_get_track_point(&map, t->next, 0.0f, start, unused);
    CLOSE(end[0], start[0], 0.05);
    CLOSE(end[1], start[1], 0.05);
    for (i = map.lane_count; i < map.track_count; i++) {
        const PC_TRACK *other = &map.tracks[i];

        if (other->junction == t->junction) {
            CHECK((t->conflicts >> other->turn & 1) ==
                  (other->conflicts >> t->turn & 1));
            /* Two lanes never merge into one at once. */
            CHECK(other == t || other->from == t->from ||
                  other->next != t->next || t->conflicts >> other->turn & 1);
        }
    }
}

/* How many lanes can be reached from one, going forward or backward. */
static int count_reached(int start, bool forward)
{
    static bool seen[PC_MAX_TRACKS];
    int count = 1, i, again = 1;

    memset(seen, 0, sizeof(seen));
    seen[start] = true;
    while (again) {
        again = 0;
        for (i = map.lane_count; i < map.track_count; i++) {
            const int from = forward ? map.tracks[i].from : map.tracks[i].next;
            const int to = forward ? map.tracks[i].next : map.tracks[i].from;

            if (seen[from] && !seen[to]) {
                seen[to] = true;
                count++;
                again = 1;
            }
        }
    }
    return count;
}

static void test_file(void)
{
    static char text[16384];
    FILE *file = fopen(PC_LEVEL_FILE, "rb");
    float length = 0.0f;
    int i, most = 0;

    CHECK(file != NULL);
    if (file == NULL) {
        return;
    }
    text[fread(text, 1, sizeof(text) - 1, file)] = '\0';
    fclose(file);
    CHECK(build(text));
    for (i = 0; i < map.junction_count; i++) {
        most = map.junctions[i].turns > most ? map.junctions[i].turns : most;
    }
    for (i = 0; i < map.lane_count; i++) {
        length += map.tracks[i].length;
    }
    printf("%d junctions, %d lanes, %.0f px, %d turns, at most %d, %d points\n",
           map.junction_count, map.lane_count, length,
           map.track_count - map.lane_count, most, map.point_count);
    CHECK(map.junction_count == 27);
    CHECK(map.lane_count == 152);
    CHECK(length > 40000.0f);
    for (i = 0; i < map.track_count; i++) {
        check_track(i);
        if (i >= map.lane_count) {
            check_turn(i);
        }
    }
    CHECK(count_reached(0, true) == map.lane_count);
    CHECK(count_reached(0, false) == map.lane_count);
}

int main(void)
{
    test_small();
    test_file();

    return report();
}
