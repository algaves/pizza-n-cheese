/* The sea, islands, areas and paths: how they are read, and what is where. */
#include <string.h>

#include "check.h"
#include "pc/world.h"

static PC_LEVEL level;
static PC_ROAD_NETWORK network;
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

static void read(const char *text)
{
    char error[128] = "";

    if (!pc_parse_level(&level, text, error, sizeof(error))) {
        printf("%s\n", error);
        failures++;
    }
    CHECK(pc_build_road_network(&network, &level));
}

static PC_SPOT spot_at(float x, float y)
{
    PC_SPOT spot;

    pc_get_level_spot(&spot, &level, &network, x, y);

    return spot;
}

static void test_parser(void)
{
    static char many[PC_MAX_LEVEL_BYTES];
    int i;

    read("sea # all of it\nisland grass\n0 0 30\n50 0\n0 50 7.5\nclose\n"
         "area dirt stone\n0 0\n9 0\n0 9\nclose\nzone ice 0 0 1 1\n"
         "path 12 runway\n0 0\n9 9\nend\npath 8 lot\n0 0\n9 0\n0 9\nclose\n"
         "building bakery_cafe 10 20 angle 359");
    CHECK(level.sea && level.island_count == 1 && level.cover_count == 3);
    CHECK(level.islands[0].surface == PC_SURFACE_GRASS);
    CHECK(level.islands[0].beach[0] == 30.0f &&
          level.islands[0].beach[1] == 0.0f &&
          level.islands[0].beach[2] == 7.5f);
    CHECK(level.covers[0].stone && level.covers[0].closed);
    CHECK(level.covers[1].width == 12.0f && !level.covers[1].closed);
    CHECK(level.covers[2].closed && level.covers[2].count == 3);
    CHECK(level.covers[0].order < level.zones[0].order &&
          level.zones[0].order < level.covers[1].order);
    CHECK(level.building_count == 1 && level.buildings[0].angle == 359.0f);

    rejects("sea\nsea", "line 2:");
    rejects("sea 1", "line 1:");
    rejects("island\n", "line 1:");
    rejects("island lava\n", "line 1:");
    rejects("island grass stone\n", "line 1:");
    rejects("area grass rock\n", "line 1:");
    rejects("path grass 9\n", "line 1:");
    rejects("path 0 grass\n", "line 1:");
    rejects("island grass\n0 0\n9 0\nclose", "line 4:");
    rejects("island grass\n0 0\n9 0\n0 9\nend", "line 5:");
    rejects("island grass\n0 0 -1", "line 2:");
    rejects("area grass\n0 0 5", "line 2:");
    rejects("path 9 grass\n0 0\nend", "line 3:");
    rejects("path 9 grass\n0 0\n9 9\nclose", "line 4:");
    rejects("\npath 9 grass\n0 0\n9 9", "line 2:");
    rejects("path 9 grass\n0 0\nsea", "line 3:");
    rejects("road 9\n0 0\nprop fir 1 1", "line 3:");
    rejects("building castle 1 2", "line 1: unknown building");
    rejects("building house", "line 1:");
    rejects("building house 1 2 angle 360", "line 1:");
    rejects("building house 1 2 floors 3", "line 1:");

    strcpy(many, "path 9 grass\n");
    for (i = 0; i <= PC_MAX_SHAPE_POINTS; i++) {
        strcat(many, "0 0\n");
    }
    rejects(many, "line 66:");
    many[0] = '\0';
    for (i = 0; i <= PC_MAX_ISLANDS; i++) {
        strcat(many, "island grass\n0 0\n9 0\n0 9\nclose\n");
    }
    rejects(many, "line 81:");
    many[0] = '\0';
    for (i = 0; i <= PC_MAX_COVERS; i++) {
        strcat(many, "path 9 grass\n0 0\n9 9\nend\n");
    }
    rejects(many, "line 641:");

    /* More curves than fit are told, and are not there. */
    strcpy(many, "road 80\n0 0\n900 0\nend\n");
    for (i = 0; i < 30; i++) {
        strcat(many, "path 9 grass\n-4000 0\n4000 0\nend\n");
    }
    CHECK(pc_parse_level(&level, many, many + 100000, 100));
    CHECK(!pc_build_road_network(&network, &level));
    CHECK(network.count == 1 && network.cover_count == 0);
}

/* 0 to 1 at even steps around a circle. */
static void add_circle(char *text, const char *statement, float x, float y,
                       float radius, const char *beach)
{
    int i;

    sprintf(text + strlen(text), "%s\n", statement);
    for (i = 0; i < 24; i++) {
        const float a = (float)i * 6.2831853f / 24.0f;

        sprintf(text + strlen(text), "%.2f %.2f %s\n", x + radius * cosf(a),
                y + radius * sinf(a), beach);
    }
    strcat(text, "close\n");
}

/* The distance has the right sign and size, but for its wandering. */
static void test_distance(void)
{
    char text[4096] = "sea\n";
    int i, wrong = 0, bands = 0, straying = 0;

    add_circle(text, "island gravel", 100.0f, -50.0f, 600.0f, "150");
    add_circle(text, "island grass", 1100.0f, -50.0f, 250.0f, "");
    read(text);
    for (i = 0; i < 20000; i++) {
        const float x = (float)(rand() % 2600 - 900);
        const float y = (float)(rand() % 1800 - 950);
        const float big = 600.0f - hypotf(x - 100.0f, y + 50.0f);
        const float small = 250.0f - hypotf(x - 1100.0f, y + 50.0f);
        const float d = fmaxf(big, small);
        const PC_SPOT s = spot_at(x, y);

        if (fabsf(s.shore) > 1000.0f || d < -80.0f) { /* only the side */
            wrong += (s.shore > 0.0f) != (d > 0.0f) || fabsf(d) < 80.0f ||
                     (d < 0.0f && s.shore > -70.0f);
        } else {
            const float in = big - 150.0f;

            /* The sand's edge does not wander: there is a wall on it. */
            wrong += small < big && d > 0.0f &&
                     fabsf(s.shore - s.beach - in) > 1.5f;
            wrong += fabsf(s.shore - d) > 9.5f;
            straying += fabsf(s.shore - d) > 3.0f;
        }
        /* What grips and what is seen change at the same place. */
        if (s.shore > 0.0f) {
            wrong += s.terrain != (small > big            ? PC_TERRAIN_GRASS
                                   : s.shore < s.beach ? PC_TERRAIN_SAND
                                                       : PC_TERRAIN_GRAVEL);
        } else {
            wrong += s.terrain != (s.shore > -PC_SHALLOWS ? PC_TERRAIN_WATER
                                                          : PC_TERRAIN_SEA);
        }
        bands |= 1 << s.terrain;
        wrong += s.paved;
        wrong += d > -80.0f && fabsf(s.shore) < 1000.0f &&
                 fabsf(s.wet - (big > small && s.shore < s.beach
                                    ? 22.5f
                                    : 0.0f)) > 0.01f;
        /* Without a beach it is a sea wall, built straight. */
        if (fabsf(d) < 60.0f) {
            wrong += s.seawall != (small > big);
            wrong += s.seawall && fabsf(s.shore - d) > 3.0f;
        }
    }
    CHECK(wrong == 0 && straying > 100);
    CHECK(bands == (1 << PC_TERRAIN_GRAVEL | 1 << PC_TERRAIN_GRASS |
                    1 << PC_TERRAIN_SAND | 1 << PC_TERRAIN_WATER |
                    1 << PC_TERRAIN_SEA));
}

/* The beach's depth changes evenly from point to point. */
static void test_beach(void)
{
    int i, sand = 0, wrong = 0;

    read("sea\nisland grass\n-1000 0 0\n1000 0 200\n1000 -900\n-1000 -900\n"
         "close");
    for (i = 0; i < 400; i++) {
        const float x = -900.0f + 4.5f * i, y = (float)(150 - 37 * i % 100);
        const float beach = (x + 1000.0f) / 10.0f; /* the curve is even */
        const PC_SPOT s = spot_at(x, y);

        sand += s.terrain == PC_TERRAIN_SAND;
        wrong += s.shore > 0.0f && fabsf(s.shore - beach) > 12.0f &&
                 (s.terrain == PC_TERRAIN_SAND) != (s.shore < beach);
    }
    CHECK(wrong == 0);
    CHECK(sand > 100 && sand < 300);
}

/* Building, road, the last of zone, area and path, island, sea. */
static void test_order(void)
{
    float y = -250.0f;

    read("sea\nisland paving\n-600 -600\n600 -600\n600 600\n-600 600\nclose\n"
         "area grass\n-300 -300\n0 -300\n0 0\n-300 0\nclose\n"
         "zone dirt -200 -200 100 100\n"
         "path 40 planks\n-160 -400\n-160 900\nend\n"
         "area concrete\n-200 100\n-100 100\n-100 200\n-200 200\nclose\n"
         "area gravel stone\n400 -400\n900 -400\n900 -100\n400 -100\nclose\n"
         "zone ice 750 200 60 60 square\n"
         "path 60 quay\n500 300\n1000 300\nend\n"
         "road 80\n-500 60\n500 60\nend\n"
         "building -180 40 40 40\n");
#define AT(x, y, s) CHECK(spot_at(x, y).surface == PC_SURFACE_##s)
    AT(300.0f, -300.0f, PAVING);
    CHECK(spot_at(300.0f, -300.0f).paved);
    AT(-250.0f, -60.0f, GRASS);
    AT(-120.0f, -120.0f, DIRT);
    AT(-160.0f, -120.0f, PLANKS); /* it came after */
    AT(-160.0f, 150.0f, CONCRETE); /* and this after it */
    AT(-160.0f, 20.0f + 85.0f, CONCRETE);
    CHECK(spot_at(-160.0f, 60.0f).building != NULL);
    CHECK(spot_at(-160.0f, 30.0f).road.roads == 1);
    AT(-160.0f, 800.0f, PLANKS); /* a pier */
    CHECK(spot_at(-160.0f, 800.0f).terrain == PC_TERRAIN_ASPHALT);
    CHECK(spot_at(-160.0f, 902.0f).terrain == PC_TERRAIN_SEA);
    CHECK(spot_at(-138.0f, 899.0f).terrain == PC_TERRAIN_SEA);
    AT(-142.0f, 898.0f, PLANKS); /* square at its end */
    CHECK(spot_at(-135.0f, 800.0f).shadow && !spot_at(-184.0f, 800.0f).shadow);
    AT(450.0f, -250.0f, GRAVEL);
    CHECK(spot_at(800.0f, -250.0f).terrain == PC_TERRAIN_SEA);
    AT(780.0f, 230.0f, ICE);
    while (spot_at(450.0f, y).surface == PC_SURFACE_GRAVEL) {
        y -= 1.0f;
    }
    CLOSE(spot_at(450.0f, y + 1.0f).border, 0.5, 0.6); /* its stone edge */
    CLOSE(spot_at(450.0f, y + 1.0f).inward[1], 1.0, 0.1);
    CHECK(spot_at(5000.0f, 5000.0f).terrain == PC_TERRAIN_SEA);

    /* A quay has a wall over the water, and none on the land. */
    CLOSE(spot_at(900.0f, 327.0f).wall, 3.0, 0.01);
    CLOSE(spot_at(900.0f, 333.0f).wall, -3.0, 0.01);
    CLOSE(spot_at(998.0f, 300.0f).wall, 2.0, 0.01);
    CLOSE(spot_at(900.0f, 327.0f).wall_along, 400.0, 0.5);
    CHECK(spot_at(530.0f, 327.0f).wall < -1000.0f);
    CHECK(spot_at(900.0f, 300.0f).wall < -1000.0f);
    CHECK(spot_at(900.0f, 360.0f).wall < -1000.0f);

    CLOSE(spot_at(900.0f, 310.0f).strip.along, 400.0, 0.01);
    CLOSE(spot_at(900.0f, 310.0f).strip.across, 10.0, 0.01);
    CLOSE(spot_at(900.0f, 310.0f).strip.right[1], 1.0, 0.001);
}

/* Areas and paths need no sea; a pond is as it was: nothing sinks there. */
static void test_no_sea(void)
{
    int i, sea = 0;

    read("area water\n-200 -200\n200 -200\n200 200\n-200 200\nclose\n"
         "path 30 dirt\n300 0\n600 0\nend");
    AT(500.0f, 500.0f, PAVING);
    AT(0.0f, 0.0f, WATER);
    AT(450.0f, 0.0f, DIRT);
    for (i = 0; i < 400; i++) {
        sea += spot_at(i * 25.0f - 5000.0f, i * 3.0f).terrain == PC_TERRAIN_SEA;
    }
    CHECK(sea == 0);
    pc_init_world(&world);
    CHECK(world.outside == PC_TERRAIN_ASPHALT);
    CHECK(pc_apply_level(&world, &level, &network) == NULL);
    CHECK(world.outside == PC_TERRAIN_ASPHALT);
}
#undef AT

/* The grid has the same as the points, and past it is sea too. */
static void test_tiles(void)
{
    char text[4096] = "sea\n";
    PC_TERRAIN_MAP map;
    int i, wrong = 0;

    add_circle(text, "island gravel", 300.0f, 200.0f, 900.0f, "90");
    strcat(text, "path 40 planks\n900 200\n1900 260\nend\n");
    read(text);
    pc_init_world(&world);
    CHECK(pc_apply_level(&world, &level, &network) == NULL);
    map = pc_get_world_map(&world);
    for (i = 0; i < PC_MAP_SIDE * PC_MAP_SIDE; i += 3) {
        const float x = map.origin_x + (i % PC_MAP_SIDE + 0.5f) * PC_TILE_SIZE;
        const float y = map.origin_y + (i / PC_MAP_SIDE + 0.5f) * PC_TILE_SIZE;

        wrong += world.tiles[i] != spot_at(x, y).terrain;
    }
    CHECK(wrong == 0);
    CHECK(pc_get_terrain_at(&map, -9000.0f, 0.0f) == PC_TERRAIN_SEA);

    text[0] = '\0';
    add_circle(text, "sea\nisland gravel", 4000.0f, 0.0f, 500.0f, "");
    read(text);
    CHECK(pc_apply_level(&world, &level, &network) != NULL); /* off the map */
}

int main(void)
{
    test_parser();
    test_distance();
    test_beach();
    test_order();
    test_no_sea();
    test_tiles();

    return report();
}
