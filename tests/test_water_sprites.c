/* Where the water's glints and laps are, and when they live. */
#include <string.h>

#include "check.h"
#include "pc/water.h"

static PC_LEVEL level;
static PC_ROAD_NETWORK network;
static PC_WATER_CHUNK chunk, again;

static void pick(const char *text, float left, float top)
{
    char error[128] = "";

    CHECK(pc_parse_level(&level, text, error, sizeof(error)));
    CHECK(pc_build_road_network(&network, &level));
    pc_pick_water(&chunk, &level, &network, left, top, 320.0f);
}

static int count(PC_WATER_KIND kind)
{
    int i, n = 0;

    for (i = 0; i < chunk.count; i++) {
        n += chunk.places[i].kind == kind;
    }
    return n;
}

#define ISLAND(beach)                                                         \
    "sea\nisland grass\n-600 -600 " beach "\n600 -600 " beach                 \
    "\n600 0 " beach "\n600 600 " beach "\n-600 600 " beach "\nclose\n"

static void test_places(void)
{
    int i;

    pick(ISLAND("70"), 480.0f, -160.0f);
    CHECK(count(PC_LAP_BEACH) > 0 && count(PC_LAP_WALL) == 0);
    CHECK(count(PC_GLINT_SHALLOW) > 0 && count(PC_GLINT_LAKE) == 0);
    for (i = 0; i < chunk.count; i++) { /* the land is to the west */
        if (chunk.places[i].kind == PC_LAP_BEACH) {
            CHECK(chunk.places[i].nx < 0.0f);
        }
    }
    pc_pick_water(&again, &level, &network, 480.0f, -160.0f, 320.0f);
    CHECK(memcmp(chunk.places, again.places,
                 (size_t)chunk.count * sizeof(chunk.places[0])) == 0);
    pick(ISLAND("0"), 480.0f, -160.0f);
    CHECK(count(PC_LAP_WALL) > 0 && count(PC_LAP_BEACH) == 0);
    pick(ISLAND("70"), 2000.0f, 0.0f);
    CHECK(chunk.count == 0); /* the open sea has its own picture */
    pick("area water\n0 0\n320 0\n320 320\n0 320\nclose\n", 0.0f, 0.0f);
    CHECK(count(PC_GLINT_LAKE) > 0 && count(PC_GLINT_SHALLOW) == 0);
}

static void test_life(void)
{
    static PC_WATER_LIFE life;
    const PC_VEC2 center = {640.0f, 0.0f};
    uint32_t step, born = 0;
    int most = 0;

    pick(ISLAND("70"), 480.0f, -160.0f);
    for (step = 1; step < 3000; step++) {
        const int before = life.count;

        pc_age_water(&life, step);
        pc_start_water(&life, &chunk, step, center, 400.0f, 10);
        born += life.count > before;
        most = life.count > most ? life.count : most;
    }
    CHECK(born > 0 && most == 10);
    if (life.count > 0) {
        PC_VEC2 at;
        float size;
        int column, row;

        CHECK(pc_get_water_sprite(&life.sprites[0], 0.0f, at, &size, &column,
                                  &row));
        CHECK(column == 0 && row < PC_WATER_ROWS && size > 0.0f);
        CHECK(!pc_get_water_sprite(&life.sprites[0], 200.0f, at, &size,
                                   &column, &row));
    }
}

int main(void)
{
    test_places();
    test_life();
    return report();
}
