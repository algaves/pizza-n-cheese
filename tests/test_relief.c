/*
 * The land's edge of the shipped level, as it is drawn and as it stops a car:
 * where the baked picture has it, and in one unbroken line.
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "level_internal.h"
#include "pc/world.h"
#include "read_level.h"

#define MOST_OFF 1.5f /* pixels between the land's edge and the level's */
/* In a sharp corner a chord cuts more off: seldom, and never more than this. */
#define CORNER_OFF 5.0f
#define MAX_EDGES (PC_MAX_FINE_CELLS * 8)

static PC_LEVEL level;
static PC_ROAD_NETWORK network;
static PC_WORLD world;
static PC_PLAYER *const player = &world.players[0];
static PC_VEC2 from[MAX_EDGES], to[MAX_EDGES];

static float get_inland(float x, float y)
{
    PC_SPOT coast;

    _pc_get_coast(&coast, &network, x, y);
    return coast.shore - coast.beach;
}

/*
 * True if the land ends within reach of a point. The distance alone does
 * not tell: it jumps where another part of the shore becomes the nearest.
 */
static bool is_at_edge(float x, float y, float reach)
{
    const bool land = get_inland(x, y) > 0.0f;
    int i;

    for (i = 0; i < 16; i++) {
        const float turn = (float)i * 6.2831853f / 16.0f;

        if ((get_inland(x + reach * cosf(turn), y + reach * sinf(turn)) >
             0.0f) != land) {
            return true;
        }
    }
    return false;
}

/* What is under the ramps, whose own heights are not the coast's. */
static void test_heights(void)
{
    const PC_HEIGHTS *h = &world.heights;
    const int ramps = h->ramp_count;
    int i, k, points = 0, off = 0, wrong = 0;

    world.heights.ramp_count = 0;
    for (i = 0; i < PC_HEIGHT_SIDE * PC_HEIGHT_SIDE; i++) {
        if (h->fine_at[i] == 0 || h->flat[i]) {
            continue;
        }
        for (k = 0; k < 64; k++) {
            const float x = PC_HEIGHT_ORIGIN +
                            (i % PC_HEIGHT_SIDE + (k % 8 + 0.5f) / 8.0f) *
                                PC_HEIGHT_CELL;
            const float y = PC_HEIGHT_ORIGIN +
                            (i / PC_HEIGHT_SIDE + (k / 8 + 0.5f) / 8.0f) *
                                PC_HEIGHT_CELL;
            const bool land = pc_get_height(h, x, y) >= 0.0f;

            points++;
            if (land != (get_inland(x, y) > 0.0f)) {
                off += !is_at_edge(x, y, MOST_OFF);
                wrong += !is_at_edge(x, y, CORNER_OFF);
            }
        }
    }
    world.heights.ramp_count = ramps;
    printf("%d of %d cells, %d of %d points off, %d wrong\n",
           h->fine_count, PC_MAX_FINE_CELLS, off, points, wrong);
    CHECK(points > 50000);
    CHECK(wrong == 0);
    CHECK(off < points / 1000);
}

/* No cell without a finer grid has the land's edge in it. */
static void test_missed(void)
{
    const PC_HEIGHTS *h = &world.heights;
    int i, k, missed = 0;

    for (i = 0; i < PC_HEIGHT_SIDE * PC_HEIGHT_SIDE; i++) {
        PC_COAST c[4];
        int land = 0;

        pc_get_bare_cell(h, i % PC_HEIGHT_SIDE, i / PC_HEIGHT_SIDE, c);
        for (k = 0; k < 4; k++) {
            land += c[k].inland > 0.0f;
        }
        missed += h->fine_at[i] == 0 && land > 0 && land < 4;
    }
    CHECK(missed == 0);
}

static int compare(const void *a, const void *b)
{
    return memcmp(a, b, sizeof(PC_VEC2));
}

/*
 * Each piece of the edge begins just where another ends, also in the next
 * cell, and its middle is on the level's coast.
 */
static void test_edge(void)
{
    static PC_LAND_CUT cut;
    int i, k, count = 0, off = 0, wrong = 0, open = 0;

    for (i = 0; i < PC_HEIGHT_SIDE * PC_HEIGHT_SIDE; i++) {
        const int column = i % PC_HEIGHT_SIDE, row = i / PC_HEIGHT_SIDE;
        const PC_FINE_CELL *fine =
            pc_find_fine_cell(&world.heights, column, row);

        if (fine == NULL) {
            continue;
        }
        pc_cut_land(&cut, fine, column, row);
        CHECK(cut.piece_count > 0 && cut.edge_count > 0);
        for (k = 0; k < cut.edge_count && count < MAX_EDGES; k++, count++) {
            const PC_LAND_EDGE *e = &cut.edges[k];
            const float x = (e->from[0] + e->to[0]) / 2.0f;
            const float y = (e->from[1] + e->to[1]) / 2.0f;

            memcpy(from[count], e->from, sizeof(PC_VEC2));
            memcpy(to[count], e->to, sizeof(PC_VEC2));
            off += !is_at_edge(x, y, MOST_OFF);
            wrong += !is_at_edge(x, y, CORNER_OFF);
        }
    }
    qsort(from, (size_t)count, sizeof(PC_VEC2), compare);
    qsort(to, (size_t)count, sizeof(PC_VEC2), compare);
    for (i = 0; i < count; i++) {
        open += compare(from[i], to[i]) != 0;
    }
    printf("%d pieces of edge, %d off, %d wrong, %d open\n", count, off,
           wrong, open);
    CHECK(count > 5000 && count < MAX_EDGES);
    CHECK(open == 0);
    CHECK(wrong == 0);
    CHECK(off < count / 200);
}

static bool is_seawall(int i)
{
    PC_SPOT coast;

    _pc_get_coast(&coast, &network, -1430.0f + 0.5f * (float)(i % 300),
                  -2530.0f + 0.5f * (float)(i / 300));
    return coast.seawall;
}

/*
 * Where a sea wall gives way to a beach, by a bend of the coast: for a whole
 * fan of points inland the bend is the nearest place, and both the pieces of
 * coast that meet there are as near. The ground must not come out in specks.
 */
static void test_specks(void)
{
    static bool walls[300 * 240];
    int i, specks = 0, count = 0;

    for (i = 0; i < 300 * 240; i++) {
        walls[i] = is_seawall(i);
        count += walls[i];
    }
    CHECK(count > 1000 && count < 71000);
    for (i = 300; i < 300 * 239; i++) {
        specks += i % 300 > 0 && i % 300 < 299 &&
                  walls[i] != walls[i - 1] && walls[i] != walls[i + 1] &&
                  walls[i] != walls[i - 300] && walls[i] != walls[i + 300];
    }
    CHECK(specks == 0);
}

/* From past its foot, the player's car gets up each ramp and mound. */
static void test_climbs(void)
{
    static const PC_CONTROLS go = {.throttle = 1.0f};
    int i, k, failed = 0;

    world.traffic.count = world.props.count = world.parked_count = 0;
    world.item_count = 0;
    pc_index_world(&world);
    for (i = 0; i < world.heights.ramp_count; i++) {
        const PC_RAMP *r = &world.heights.ramps[i];
        const float out = r->length + 5.0f;
        const float heading =
            atan2f(-r->axis[1], -r->axis[0]) * 57.29577951f;
        PC_VEC2 at = {r->top[0] + r->axis[0] * out,
                            r->top[1] + r->axis[1] * out};
        PC_VEHICLE *v = &player->car;
        float down = out;

        pc_set_polygon_position(&v->collider, at);
        v->chassis.position[0] = at[0] / v->ppu;
        v->chassis.position[1] = at[1] / v->ppu;
        v->chassis.angle = -heading;
        pc_set_polygon_angle(&v->collider, heading);
        v->velocity[0] = v->velocity[1] = v->angular_velocity = 0.0f;
        player->car_z = pc_get_height(&world.heights, at[0], at[1]);
        player->car_vz = 0.0f;
        player->fuel = 1.0f;
        for (k = 0; k < 900 && down > -5.0f; k++) {
            pc_step_world(&world, &(PC_INPUT){.controls = go});
            down = (v->collider.center[0] - r->top[0]) * r->axis[0] +
                   (v->collider.center[1] - r->top[1]) * r->axis[1];
        }
        if (down > -5.0f || player->car_z < -4.0f) {
            printf("ramp %d at %.0f %.0f: %.0f down, z %.1f\n", i, r->top[0],
                   r->top[1], down, player->car_z);
            failed++;
        }
    }
    CHECK(world.heights.ramp_count > 30);
    CHECK(failed == 0);
}

int main(void)
{
    char error[128] = "";

    CHECK(pc_parse_level(&level, read_level_text(PC_MAP_FILE), error,
                         sizeof(error)));
    CHECK(pc_build_road_network(&network, &level));
    pc_init_world(&world);
    CHECK(pc_apply_level(&world, &level, &network) == NULL);
    test_missed();
    test_heights();
    test_edge();
    test_specks();
    test_climbs();
    return report();
}
