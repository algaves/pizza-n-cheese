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
static uint8_t sea[PC_SEA_SIDE * PC_SEA_SIDE * 4]; /* and large enough for marks */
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

    /* The edge line follows the curb, leaves no stub at a corner of zebras... */
    CHECK(get_paint(465.5f, -150.0f) > 200.0f);
    CHECK(get_paint(465.5f, -54.5f) == 0.0f);
    /* ...and does not run across the other road. */
    CHECK(get_paint(500.0f, -54.5f) == 0.0f);
    CHECK(get_paint(465.5f, 0.0f) == 0.0f);
}

/* An island over most of the chunks around the origin, and sea in the east. */
#define COAST                                                                 \
    "sea\nisland meadow\n-2500 -2500\n300 -2400 60\n420 0 120\n"              \
    "200 700\n-2500 2500\nclose\n"                                             \
    "area grass stone\n-460 -500\n-150 -520\n-170 -340\n-480 -330\nclose\n"   \
    "area fairway\n-700 -160\n-430 -200\n-330 60\n-690 40\nclose\n"           \
    "area paving\n100 -700\n600 -800\n500 -400\nclose\n"                      \
    "zone sand -240 -200 120 90\nzone grass 640 -640 60 60 square\n"           \
    "path 40 planks\n330 -20\n700 60\n730 260\nend\n"                         \
    "path 120 quay\n150 560\n620 520\nend\n"                                  \
    "path 100 lot\n-600 400\n-250 380\nend\n"                                 \
    "path 54 wheat\n-700 200\n-420 190\n-390 260\nend\n"                      \
    "path 54 crop\n-700 280\n-450 270\nend\n"                                 \
    "path 26 gravel\n-100 500\n0 700\n-100 760\nclose\n"                      \
    "path 150 runway\n-760 640\n-160 600\nend\n"                              \
    "road 80\n-300 -900\n-40 0\n-80 900\nend\n"                                \
    /* Two bridges that meet over the sea */                                  \
    "road 104\n150 -640\n500 -700\n900 -560\n1300 -900\nend\n"              \
    "road 80\n870 -580\n1000 -200\n1250 300\nend\n"

/*
 * What a block is told to be from its corners is so inside it: plain ones have
 * nothing painted, and the shore and the paths change evenly in smooth ones.
 */
static void test_blocks(const PC_GROUND_ART *art)
{
    const float reach = 0.7072f * (PC_BAKE_BLOCK - 1) / PC_TEXELS_PER_PIXEL;
    char error[128];
    int counts[_PC_BLOCK_DETAILED + 1] = {0}, painted = 0, off = 0, x, y, i, k;

    CHECK(pc_parse_level(&level, COAST, error, sizeof(error)));
    CHECK(pc_build_road_network(&network, &level));
    for (y = -1280; y < 1280; y += 3 * PC_BAKE_BLOCK) {
        for (x = -1280; x < 1280; x += PC_BAKE_BLOCK) {
            PC_SPOT corners[4], even;
            _PC_BLOCK kind;

            for (i = 0; i < 4; i++) {
                pc_get_level_spot(
                    &corners[i], &level, &network,
                    _pc_to_world(x + (i & 1) * (PC_BAKE_BLOCK - 1)),
                    _pc_to_world(y + (i >> 1) * (PC_BAKE_BLOCK - 1)));
            }
            kind = _pc_classify_block(corners, reach);
            counts[kind]++;
            for (i = 0; i < PC_BAKE_BLOCK * PC_BAKE_BLOCK; i += 5) {
                const int gx = x + i % PC_BAKE_BLOCK;
                const int gy = y + i / PC_BAKE_BLOCK;
                float full[3], plain[3];
                PC_SPOT spot;

                pc_get_level_spot(&spot, &level, &network, _pc_to_world(gx),
                                  _pc_to_world(gy));
                if (kind == _PC_BLOCK_PLAIN) {
                    _pc_paint_ground(full, art, &spot, false, 0.0f, gx, gy);
                    _pc_paint_ground(plain, art, &corners[0], true, 0.0f, gx,
                                     gy);
                    for (k = 0; k < 3; k++) {
                        painted += full[k] != plain[k];
                    }
                } else if (kind == _PC_BLOCK_SMOOTH) {
                    even = corners[0];
                    _pc_mix_shore(
                        &even, corners,
                        (float)(i % PC_BAKE_BLOCK) / (PC_BAKE_BLOCK - 1),
                        (float)(i / PC_BAKE_BLOCK) / (PC_BAKE_BLOCK - 1));
                    off += spot.surface != even.surface || spot.bridge ||
                           spot.shadow != even.shadow ||
                           spot.strip.path != even.strip.path ||
                           fabsf(spot.shore - even.shore) > 0.7f ||
                           (spot.strip.path != NULL &&
                            hypotf(spot.strip.along - even.strip.along,
                                   spot.strip.across - even.strip.across) >
                                2.0f); /* at a sharp bend */
                }
            }
        }
    }
    CHECK(painted < 10); /* a ragged edge may cut a block's side by a texel */
    CHECK(off == 0);
    for (i = 0; i <= _PC_BLOCK_DETAILED; i++) {
        CHECK(counts[i] > 100);
    }
}

static bool is_same_picture(void)
{
    int row;

    for (row = 0; row < PC_CHUNK_IMAGE; row++) {
        if (memcmp(first + row * PITCH, second + row * PITCH,
                   PC_CHUNK_IMAGE * 4) != 0) {
            return false;
        }
    }
    return true;
}

/*
 * Baked in parts, from what is near alone, a chunk is the same to the byte.
 * The level has something of each across the sides of the chunks.
 */
static void check_parts(const PC_GROUND_ART *art, const char *text,
                        float west, int *roads, int *open)
{
    static PC_NEARBY nearby;
    char error[128];
    int i, first_row;

    CHECK(pc_parse_level(&level, text, error, sizeof(error)));
    CHECK(pc_build_road_network(&network, &level));
    for (i = 0; i < 25; i++) {
        const float left = west + i % 5 * PC_CHUNK_PIXELS;
        const float top = -800.0f + i / 5 * PC_CHUNK_PIXELS;

        pc_bake_chunk(&level, &network, art, left, top, first, PITCH);
        pc_find_nearby(&nearby, &level, &network, left, top);
        CHECK(nearby.level.zone_count < level.zone_count);
        CHECK(level.building_count == 0 ||
              nearby.level.building_count < level.building_count);
        CHECK(level.cover_count == 0 ||
              nearby.roads.cover_count < level.cover_count);
        *roads += nearby.roads.count;
        memset(second, 7, sizeof(second));
        for (first_row = 0; first_row < PC_CHUNK_ROWS; first_row += 7) {
            pc_bake_chunk_rows(&nearby.level, &nearby.roads, art, left, top,
                               second, PITCH, first_row, 7);
        }
        CHECK(is_same_picture());
        if (nearby.open_sea) { /* the same as far away, where it is used */
            (*open)++;
            pc_bake_chunk(&level, &network, art, 100000.0f, 100000.0f, second,
                          PITCH);
            CHECK(is_same_picture());
        }
    }
}

static void test_parts(const PC_GROUND_ART *art)
{
    int roads = 0, open = 0;

    memset(first, 0, sizeof(first)); /* past its rows too */
    check_parts(
        art,
        "zone sand -400 -100 900 500\nzone grass 200 -300 300 700\n"
        "zone water 325 40 200 90 square\nzone mud 1000 1000 100 100\n"
        "building 1000 1000 40 40\nbuilding 260 200 150 100\n"
        "building -60 -90 80 81\nbuilding 100 340 60 60 shop\n"
        "building 226 312 90 40\n"
        /* By name, turned, over the chunks' sides */
        "building market 790 330 angle 33\nbuilding house -480 -455 angle 200\n"
        "building office -165 470 angle 45\nbuilding hangar 140 -470 angle 80\n"
        "road 80\n-900 1090\n-400 1090\nend\n"
        "road 230 boulevard lanes 4\n-900 -200\n900 -200\nend\n"
        "road 80 avenue lanes 2\n-700 -700\n700 -700\n700 700\n-700 700\nclose\n"
        "road 110 parking\n-300 -900\n0 0\n250 150\n420 800\nend\n",
        -800.0f, &roads, &open);
    CHECK(roads > 0 && roads < 60); /* the ring is not near every chunk */
    CHECK(open == 0);
    check_parts(art, COAST, -480.0f, &roads, &open);
    CHECK(open > 0 && open < 10);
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
    static PC_GROUND_ART art;
    int i, transparent = 0, touched = 0;

    fill(natural, sizeof(natural), 60, 120);
    fill(wang, sizeof(wang), 30, 30);
    fill(paving, sizeof(paving), 150, 30);
    fill(detail, sizeof(detail), 118, 21);
    fill(sea, sizeof(sea), 20, 20);
    for (i = 0; i < PC_NATURAL_PICTURES; i++) {
        art.pictures[i] = (PC_SOURCE){natural, PC_SOURCE_SIDE * 4};
    }
    art.pictures[PC_PICTURE_DETAIL] = (PC_SOURCE){detail, PC_SOURCE_SIDE * 4};
    art.pictures[PC_PICTURE_FOAM] = (PC_SOURCE){natural, PC_SOURCE_SIDE * 4};
    art.pictures[PC_PICTURE_SEA] = (PC_SOURCE){sea, PC_SEA_SIDE * 4};
    art.pictures[PC_PICTURE_WANG] = (PC_SOURCE){wang, WANG_SIDE * 4};
    art.pictures[PC_PICTURE_PAVING] = (PC_SOURCE){paving, WANG_SIDE * 4};
    art.pictures[PC_PICTURE_QUAY] = (PC_SOURCE){paving, WANG_SIDE * 4};
    art.pictures[PC_PICTURE_PLANKS] = (PC_SOURCE){paving, WANG_SIDE * 4};
    art.pictures[PC_PICTURE_MARKS] = (PC_SOURCE){sea, PC_SEA_SIDE * 4};
    art.pictures[PC_PICTURE_JOINT] = (PC_SOURCE){paving, WANG_SIDE * 4};
    art.pictures[PC_PICTURE_RAILING] = (PC_SOURCE){natural, PC_SOURCE_SIDE * 4};
    level.zone_count = 1;
    level.zones[0] = (PC_ZONE){PC_SURFACE_GRASS, -400, -100, 700, 90,
                               false, 0};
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
    test_blocks(&art);
    test_border(&art, 100.0f, 400.0f); /* the coast, and its quay */
    test_border(&art, 700.0f, -760.0f); /* the bridges */
    test_overview(&art);

    return report();
}
