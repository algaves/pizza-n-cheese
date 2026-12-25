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
                         "road 80\n500 -200\n500 500\nend\n",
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

    /* The edge line turns the corner of the crossing, along the curb... */
    CHECK(get_paint(465.5f, -54.5f) > 200.0f);
    CHECK(get_paint(465.5f, -150.0f) > 200.0f);
    /* ...and does not run across the other road. */
    CHECK(get_paint(500.0f, -54.5f) == 0.0f);
    CHECK(get_paint(465.5f, 0.0f) == 0.0f);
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

    return report();
}
