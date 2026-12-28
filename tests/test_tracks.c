/* What tyres leave and throw up. */
#include <string.h>

#include "check.h"
#include "pc/tracks.h"
#include "pc/tyre_slip.h"

static PC_LEVEL level;
static PC_ROAD_NETWORK network;
static PC_WORLD world;
static PC_PLAYER *const player = &world.players[0];
static PC_TRACKS tracks, twin;

static void load(const char *text)
{
    char error[128] = "";

    CHECK(pc_parse_level(&level, text, error, sizeof(error)));
    CHECK(pc_build_road_network(&network, &level));
    pc_init_world(&world);
    CHECK(pc_apply_level(&world, &level, &network) == NULL);
    pc_init_tracks(&tracks);
}

/* Facing east at x, y, at speed m/s. */
static void put(float x, float y, float speed)
{
    PC_VEHICLE *v = &player->car;
    PC_VEC2 at = {x, y};

    v->chassis.position[0] = x / v->ppu;
    v->chassis.position[1] = y / v->ppu;
    v->chassis.angle = 0.0;
    v->velocity[0] = speed * player->handling.pixels_per_meter / v->ppu;
    v->velocity[1] = v->angular_velocity = 0.0;
    pc_set_polygon_position(&v->collider, at);
    pc_set_polygon_angle(&v->collider, 0.0f);
}

static void step(float throttle, float steering, bool handbrake, int steps)
{
    const PC_CONTROLS controls = {.throttle = throttle, .steering = steering, .handbrake = handbrake};
    int i;

    for (i = 0; i < steps; i++) {
        pc_step_world(&world, &(PC_INPUT){.controls = controls});
        pc_step_tracks(&tracks, &world, &level, &network, &controls);
    }
}

/* Pieces with some length. */
static int count_marks(int row)
{
    uint32_t i;
    int n = 0;

    for (i = 0; i < tracks.mark_count && i < PC_MAX_MARKS; i++) {
        const PC_MARK *m = &tracks.marks[i];

        n += m->row == row && m->at[0][0] != m->at[1][0];
    }
    return n;
}

static void test_asphalt(void)
{
    /* A road so wide that nothing but it is under the car. */
    load("road 800\n-2000 0\n2000 0\nend\n");
    put(-500.0f, 0.0f, 10.0f);
    step(0.2f, 0.0f, false, 120);
    CHECK(tracks.mark_count == 0);
    step(-1.0f, 0.0f, false, 100);
    CHECK(count_marks(PC_TRACK_RUBBER) > 4);
}

static void test_grounds(void)
{
    int straight, i;

    load("zone sand -3000 -3000 6000 6000");
    put(0.0f, 0.0f, 3.0f);
    step(0.2f, 0.0f, false, 180);
    straight = count_marks(PC_TRACK_SAND);
    CHECK(straight > 4);
    /* The rear two wheels alone: two lines. */
    for (i = 0; i < 4; i++) {
        CHECK((tracks.wheels[0].wheel[i].open != 0) == (i >= 2));
    }
    step(0.3f, 1.0f, false, 60);
    CHECK(tracks.wheels[0].wheel[0].open != 0);

    /* Pieces share the corners of their joint, and none is long. */
    for (i = 0; i < (int)tracks.mark_count; i++) {
        const PC_MARK *m = &tracks.marks[i];

        CHECK(hypotf(m->at[1][0] - m->at[0][0],
                     m->at[1][1] - m->at[0][1]) <= 16.0f);
    }
    put(1000.0f, 1000.0f, 3.0f);
    step(0.2f, 0.0f, false, 60);
    for (i = 0; i < (int)tracks.mark_count; i++) {
        const PC_MARK *m = &tracks.marks[i];

        CHECK(hypotf(m->at[1][0] - m->at[0][0],
                     m->at[1][1] - m->at[0][1]) <= 16.0f);
    }
}

/* Wet tyres mark the road for PC_WET_FOR px. */
static void test_wet(void)
{
    float last = 0.0f;
    uint32_t i;

    load("zone water -300 -150 300 300\nroad 200\n0 0\n2000 0\nend\n");
    put(-100.0f, 0.0f, 6.0f);
    step(0.6f, 0.0f, false, 900);
    CHECK(player->car.collider.center[0] > PC_WET_FOR + 100.0f);
    CHECK(count_marks(PC_TRACK_WET) > 0);
    for (i = 0; i < tracks.mark_count; i++) {
        if (tracks.marks[i].row == PC_TRACK_WET) {
            last = fmaxf(last, tracks.marks[i].at[1][0]);
        }
    }
    CHECK(last < PC_WET_FOR + 2.0f * PC_PIECE);
}

static void test_same(void)
{
    load("zone dirt -3000 -3000 6000 6000");
    put(0.0f, 0.0f, 8.0f);
    step(0.5f, 1.0f, true, 100);
    twin = tracks;
    load("zone dirt -3000 -3000 6000 6000");
    put(0.0f, 0.0f, 8.0f);
    step(0.5f, 1.0f, true, 100);
    CHECK(memcmp(&twin, &tracks, sizeof(tracks)) == 0);
    CHECK(tracks.next_puff > 0);

    { /* the ring comes round */
        int i;

        for (i = 0; i < 100; i++) {
            put(0.0f, 0.0f, 8.0f);
            step(0.5f, 1.0f, true, 100);
        }
    }
    CHECK(tracks.mark_count > PC_MAX_MARKS);
}

/* The rule that the marks follow, as others call it. */
static void test_slip(void)
{
    PC_TYRE_MOTION m = {10.0f, 0.0f, 0.0f, 0.0f, 0.0f, false};
    PC_TYRE_SLIP s;
    PC_HANDLING h;

    pc_init_handling(&h);
    pc_get_tyre_slip(&s, &h, &m, false, 0, PC_TYRE_HARD);
    CHECK(s.slip < pc_slip_rules[PC_TYRE_HARD].from);
    m.handbrake = true;
    pc_get_tyre_slip(&s, &h, &m, false, 0, PC_TYRE_HARD);
    CLOSE(s.slip, 10.0, 1e-5);
    pc_get_tyre_slip(&s, &h, &m, true, 0, PC_TYRE_HARD);
    CLOSE(s.slip, 0.0, 1e-5);
}

int main(void)
{
    test_slip();
    test_asphalt();
    test_grounds();
    test_wet();
    test_same();
    return report();
}
