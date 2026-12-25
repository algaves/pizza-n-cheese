/* Road curves and the search for the nearest road. */
#include "check.h"
#include "pc/level.h"

/* Too big for the stack */
static PC_ROAD_NETWORK network;
static PC_LEVEL level;

static const PC_ROAD loop = {
    100.0f, true, 5,
    {{-300, -280}, {290, -300}, {310, 250}, {40, 330}, {-320, 200}},
    PC_ROAD_STREET, 0, 2, false};
static const PC_ROAD across = {60.0f, false, 4,
                               {{0, -700}, {20, -100}, {20, -100}, {-30, 700}},
                               PC_ROAD_STREET, 0, 2, false};

static void test_samples(const PC_ROAD *road, const PC_ROAD_PATH *path)
{
    int i, k;

    CHECK(path->width == road->width && path->closed == road->closed);
    for (k = 0; k < road->count; k++) {
        bool found = false;

        for (i = 0; i < path->count; i++) {
            found |= path->samples[i].x == road->points[k][0] &&
                     path->samples[i].y == road->points[k][1];
        }
        CHECK(found);
    }
    CHECK(path->samples[0].distance == 0.0f);
    for (i = 1; i < path->count; i++) {
        const PC_ROAD_SAMPLE *s = &path->samples[i];
        const float step = hypotf(s->x - s[-1].x, s->y - s[-1].y);

        CHECK(step <= PC_ROAD_SAMPLE_STEP);
        CLOSE(s->distance - s[-1].distance, step, 1e-3);
    }
}

/* The distance to a path, with nothing skipped */
static float measure(const PC_ROAD_PATH *path, float x, float y)
{
    float nearest = 1e9f;
    int i;

    for (i = 1; i < path->count; i++) {
        const PC_ROAD_SAMPLE *a = &path->samples[i - 1], *b = a + 1;
        const float dx = b->x - a->x, dy = b->y - a->y;
        const float square = fmaxf(dx * dx + dy * dy, 1e-12f);
        const float t = fminf(
            fmaxf(((x - a->x) * dx + (y - a->y) * dy) / square, 0.0f), 1.0f);

        nearest = fminf(nearest,
                        hypotf(x - a->x - t * dx, y - a->y - t * dy));
    }
    return nearest;
}

static void test_find(void)
{
    PC_ROAD_HIT hit;
    int row, column, junctions = 0;

    for (row = -20; row <= 20; row++) {
        for (column = -20; column <= 20; column++) {
            const float x = (float)column * 41.3f, y = (float)row * 39.7f;
            const float a = measure(&network.paths[0], x, y);
            const float b = measure(&network.paths[1], x, y);

            pc_find_road(&hit, &network, x, y);
            if (fminf(a - 50.0f, b - 30.0f) < 40.0f) {
                CLOSE(hit.edge, fminf(a - 50.0f, b - 30.0f), 1e-2);
                CLOSE(hit.offset, a - 50.0f < b - 30.0f ? a : b, 1e-2);
            } else {
                CHECK(hit.edge >= 40.0f);
            }
            CHECK(hit.roads == (a < 50.0f) + (b < 30.0f));
            junctions += hit.roads > 1;
        }
    }
    CHECK(junctions > 0);
}

int main(void)
{
    const PC_ROAD_PATH *path = &network.paths[0];
    PC_ROAD_HIT hit;
    int i;

    pc_build_road_network(&network, &level);
    pc_find_road(&hit, &network, 0.0f, 0.0f);
    CHECK(network.count == 0 && hit.roads == 0 && hit.edge > 1e3f);

    level.road_count = 2;
    level.roads[0] = loop;
    level.roads[1] = across;
    CHECK(pc_build_road_network(&network, &level));
    CHECK(network.count == 2);
    test_samples(&loop, &network.paths[0]);
    test_samples(&across, &network.paths[1]);
    CHECK(path->samples[0].x == path->samples[path->count - 1].x);
    CHECK(path->samples[0].y == path->samples[path->count - 1].y);
    test_find();

    /* where the second road starts, alone */
    pc_find_road(&hit, &network, 0.0f, -700.0f);
    CHECK(hit.roads == 1);
    CLOSE(hit.edge, -30.0, 1e-3);
    CLOSE(hit.along, 0.0, 1e-3);

    /* a road too long for the samples ends early, and it is told */
    level.road_count = 1;
    level.roads[0].count = PC_MAX_ROAD_POINTS;
    for (i = 0; i < PC_MAX_ROAD_POINTS; i++) {
        level.roads[0].points[i][0] = (float)i * 1000.0f;
        level.roads[0].points[i][1] = 0.0f;
    }
    CHECK(!pc_build_road_network(&network, &level));
    CHECK(network.count == 1);
    CHECK(path->count == PC_MAX_ROAD_SAMPLES && !path->closed);

    return report();
}
