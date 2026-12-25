/* The ground's bake, from synthetic pictures. */
#include <string.h>

#include "check.h"
#include "pc/bake.h"
#include "../src/game/bake_internal.h"

#define PITCH (PC_CHUNK_IMAGE * 4 + 12)
#define WANG_SIDE (4 * PC_PIECE_SIDE)

static PC_LEVEL level;
static PC_ROAD_NETWORK network;
static uint8_t natural[PC_SOURCE_SIDE * PC_SOURCE_SIDE * 4];
static uint8_t wang[WANG_SIDE * WANG_SIDE * 4];
static uint8_t paving[WANG_SIDE * PC_PIECE_SIDE * 4];
static uint8_t detail[PC_SOURCE_SIDE * PC_SOURCE_SIDE * 4];
static uint8_t first[PC_CHUNK_IMAGE * PITCH], second[PC_CHUNK_IMAGE * PITCH];

/* Noise around a grey, so that any shift between chunks shows */
static void fill(uint8_t *pixels, size_t size, int low, int range)
{
    static uint32_t seed = 1;
    size_t i;

    for (i = 0; i < size; i++) {
        seed = seed * 1664525u + 1013904223u;
        pixels[i] = (uint8_t)(low + (int)((seed >> 16) % (uint32_t)range));
    }
}

static const uint8_t *get_pixel(const uint8_t *image, int x, int y)
{
    return image + y * PITCH + x * 4;
}

static int get_red(const uint8_t *image, float x, float y)
{
    return get_pixel(image, (int)(x * PC_TEXELS_PER_PIXEL),
                     (int)(y * PC_TEXELS_PER_PIXEL))[0];
}

/* The last two columns, or rows, of one chunk are the first two of the next. */
static void test_border(const PC_GROUND_ART *art, float left, float top)
{
    int i, k, wrong = 0;

    pc_bake_chunk(&level, &network, art, left, top, first, PITCH);
    pc_bake_chunk(&level, &network, art, left + PC_CHUNK_PIXELS, top, second,
                  PITCH);
    for (i = 0; i < PC_CHUNK_IMAGE; i++) {
        wrong += memcmp(get_pixel(first, PC_CHUNK_TEXELS, i),
                        get_pixel(second, 0, i), 8) != 0;
    }
    pc_bake_chunk(&level, &network, art, left, top + PC_CHUNK_PIXELS, second,
                  PITCH);
    for (k = 0; k < 2; k++) {
        wrong += memcmp(get_pixel(first, 0, PC_CHUNK_TEXELS + k),
                        get_pixel(second, 0, k), PC_CHUNK_IMAGE * 4) != 0;
    }
    CHECK(wrong == 0);
}

/* How much paint a black ground gets at a point. */
static float get_paint(float x, float y)
{
    float color[3] = {0.0f, 0.0f, 0.0f};
    PC_SPOT spot;

    pc_get_level_spot(&spot, &level, &network, x, y);
    _pc_paint_road(color, &spot, 0.0f);

    return color[0];
}

/* Bays and arrows are painted along the road, but not near a junction. */
static void test_markings(void)
{
    char error[128];

    CHECK(pc_parse_level(&level,
                         "road 120 parking right\n0 0\n1000 0\nend\n"
                         "road 80 lanes 1 oneway\n0 300\n1000 300\nend\n"
                         "road 80\n500 -200\n500 500\nend\n"
                         "road 80 lanes 1 oneway\n0 400\n1000 400\nend\n",
                         error, sizeof(error)));
    pc_build_road_network(&network, &level);
    /* The bays' line is 38 px right of the centerline: south, going east. */
    CHECK(get_paint(200.0f, 38.0f) > 200.0f);
    CHECK(get_paint(200.0f, -38.0f) == 0.0f);
    CHECK(get_paint(440.0f, 38.0f) == 0.0f); /* 20 px before the crossing */
    CHECK(get_paint(87.0f, 300.0f) > 200.0f); /* an arrow's shaft */
    CHECK(get_paint(120.0f, 300.0f) == 0.0f); /* clear of any manhole */

    /* A stop line and a zebra lead to the crossing, but not away from it. */
    CHECK(get_paint(442.5f, 305.0f) > 200.0f);
    CHECK(get_paint(451.0f, 300.0f) > 200.0f);
    CHECK(get_paint(451.0f, 305.0f) == 0.0f); /* between two stripes */
    CHECK(get_paint(557.5f, 305.0f) == 0.0f);

    /* A road that ends soon after still has it from side to side. */
    CHECK(get_paint(442.5f, 395.0f) > 200.0f);
    CHECK(get_paint(442.5f, 420.0f) > 200.0f);

    /* The edge line turns the corner of the crossing, along the curb... */
    CHECK(get_paint(465.5f, -54.5f) > 200.0f);
    CHECK(get_paint(465.5f, -150.0f) > 200.0f);
    /* ...and does not run across the other road. */
    CHECK(get_paint(500.0f, -54.5f) == 0.0f);
    CHECK(get_paint(465.5f, 0.0f) == 0.0f);
}

/*
 * Baked in parts, from what is near alone, a chunk is the same to the byte.
 * The level has something of each across the sides of the chunks.
 */
static void test_parts(const PC_GROUND_ART *art)
{
    static PC_NEARBY nearby;
    char error[128];
    int i, first_row, roads = 0;

    CHECK(pc_parse_level(
        &level,
        "zone sand -400 -100 900 500\nzone grass 200 -300 300 700\n"
        "zone water 325 40 200 90 square\nzone mud 1000 1000 100 100\n"
        "building 1000 1000 40 40\nbuilding 260 200 150 100\n"
        "building -60 -90 80 81\nbuilding 100 340 60 60 shop\n"
        "building 226 312 90 40\n"
        "road 80\n-900 1090\n-400 1090\nend\n"
        "road 230 boulevard lanes 4\n-900 -200\n900 -200\nend\n"
        "road 80 avenue lanes 2\n-700 -700\n700 -700\n700 700\n-700 700\nclose\n"
        "road 110 parking\n-300 -900\n0 0\n250 150\n420 800\nend\n",
        error, sizeof(error)));
    pc_build_road_network(&network, &level);
    for (i = 0; i < 25; i++) {
        const float left = -800.0f + i % 5 * PC_CHUNK_PIXELS;
        const float top = -800.0f + i / 5 * PC_CHUNK_PIXELS;

        pc_bake_chunk(&level, &network, art, left, top, first, PITCH);
        pc_find_nearby(&nearby, &level, &network, left, top);
        CHECK(nearby.level.zone_count < level.zone_count);
        CHECK(nearby.level.building_count < level.building_count);
        CHECK(nearby.roads.count < network.count);
        roads += nearby.roads.count;
        memset(second, 7, sizeof(second));
        for (first_row = 0; first_row < PC_CHUNK_ROWS; first_row += 7) {
            pc_bake_chunk_rows(&nearby.level, &nearby.roads, art, left, top,
                               second, PITCH, first_row, 7);
        }
        for (first_row = 0; first_row < PC_CHUNK_IMAGE; first_row++) {
            if (memcmp(first + first_row * PITCH, second + first_row * PITCH,
                       PC_CHUNK_IMAGE * 4) != 0) {
                break;
            }
        }
        CHECK(first_row == PC_CHUNK_IMAGE);
    }
    CHECK(roads > 0 && roads < 60); /* the ring is not near every chunk */
}

/* Its texels are the mean of the baked ground under them, more or less. */
static void test_overview(const PC_GROUND_ART *art)
{
    enum { CELLS = 2, SIDE = CELLS * PC_OVERVIEW_TEXELS };
    static uint8_t overview[SIDE * SIDE * 4];
    static PC_NEARBY nearby;
    char error[128];

    CHECK(pc_parse_level(&level,
                         "zone grass 0 0 200 300 square\n"
                         "road 100\n-400 -100\n400 -100\nend\n",
                         error, sizeof(error)));
    pc_build_road_network(&network, &level);
    pc_bake_overview(&level, &network, art, &nearby, -PC_CHUNK_PIXELS,
                     -PC_CHUNK_PIXELS, CELLS, overview, SIDE * 4);
#define RED(x, y) overview[((32 + (y) / 10) * SIDE + 32 + (x) / 10) * 4]
    CLOSE(RED(100, 150), 120, 3); /* grass, of 60 to 180 */
    CLOSE(RED(-200, -100), 45, 3); /* asphalt, of 30 to 60 */
    CLOSE(RED(-200, 200), 165, 10); /* paving, of 150 to 180, each its shade */
    CHECK(RED(195, 150) < 130 && RED(205, 150) > 145);
#undef RED
}

int main(void)
{
    static const PC_ROAD road = {100.0f, false, 3,
                                 {{-600, -500}, {0, 0}, {700, 420}},
                                 PC_ROAD_STREET, 0, 2, false};
    PC_GROUND_ART art = {{{NULL, 0}},
                         {wang, WANG_SIDE * 4},
                         {paving, WANG_SIDE * 4},
                         {detail, PC_SOURCE_SIDE * 4}};
    int i, transparent = 0, touched = 0;

    fill(natural, sizeof(natural), 60, 120);
    fill(wang, sizeof(wang), 30, 30);
    fill(paving, sizeof(paving), 150, 30);
    fill(detail, sizeof(detail), 118, 21);
    for (i = PC_TERRAIN_ASPHALT + 1; i < PC_TERRAIN_COUNT; i++) {
        art.terrain[i].pixels = natural;
        art.terrain[i].pitch = PC_SOURCE_SIDE * 4;
    }
    level.zone_count = 1;
    level.zones[0] = (PC_ZONE){PC_TERRAIN_GRASS, -400, -100, 700, 90,
                               false, false};
    level.road_count = 1;
    level.roads[0] = road;
    pc_build_road_network(&network, &level);

    memset(first, 7, sizeof(first));
    pc_bake_chunk(&level, &network, &art, 0.0f, 0.0f, first, PITCH);
    for (i = 0; i < PC_CHUNK_IMAGE * PC_CHUNK_IMAGE; i++) {
        transparent += get_pixel(first, i % PC_CHUNK_IMAGE,
                                 i / PC_CHUNK_IMAGE)[3] != 255;
    }
    for (i = 0; i < PC_CHUNK_IMAGE * 12; i++) {
        touched += first[i / 12 * PITCH + PC_CHUNK_IMAGE * 4 + i % 12] != 7;
    }
    CHECK(transparent == 0);
    CHECK(touched == 0);

    /* asphalt, clear of the lines, is darker than the paving far from it */
    CHECK(get_red(first, 20.0f, 32.0f) < 90);
    CHECK(get_red(first, 20.0f, 300.0f) > 100);

    test_border(&art, 0.0f, 0.0f);
    test_border(&art, -840.0f, -840.0f);
    test_border(&art, -520.0f, -520.0f);
    test_border(&art, -200.0f, -200.0f);

    test_markings();
    test_parts(&art);
    test_overview(&art);

    return report();
}
