/*
 * A long run of the shipped level by keys and held controls alone, through the
 * scene as the game plays it: on foot, in the van, in a boat. With a file as
 * argument it writes what each step leaves in the world there, a line a step,
 * to compare with another build's: a change that must not alter the game
 * leaves the same file. A copy of the world gets the same PC_INPUTs and
 * nothing else, and stays the same. Then, what is asked for once is done once.
 */
#include <math.h>
#include <string.h>

#include "pc/drive_scene.h"
#include "pc/image.h"

#include "check.h"
#include "drive_scene_internal.h"
#include "world_digest.h"
#include "world_internal.h"

#define SECOND 120

static PC_STAGE stage;
static PC_DRIVE_SCENE state;
static PC_PLAYER *const player = &state.world.players[0];
static FILE *record;
static PC_WORLD twin; /* of the scene's, given its inputs alone */
static int steps, strays;

/* Before the events, which the stage gives after the step. */
static void step_and_note(PC_STAGE *s, const PC_CONTROLS *input, float dt)
{
    PC_INPUT given = state.input;
    DIGEST d, other;
    int i;

    given.controls = *input;
    pc_step_world(&twin, &given);
    digest_world(&other, &twin);
    pc_drive_scene.step(s, input, dt);
    digest_world(&d, &state.world);
    strays += memcmp(&d, &other, sizeof(d)) != 0;
    steps++;
    if (record != NULL) {
        fprintf(record, "%d", steps);
        for (i = 0; i < DIGEST_PARTS; i++) {
            fprintf(record, " %016llx", (unsigned long long)d.parts[i]);
        }
        fputc('\n', record);
    }
}

static void hold(const PC_CONTROLS *input, int count)
{
    while (count-- > 0) {
        pc_step_stage(&stage, input);
    }
}

static void push(int type, int code, float value)
{
    PC_EVENT event = {0};

    event.type = (uint16_t)type;
    event.code = code;
    event.value = value;
    CHECK(pc_push_event(&stage.events, &event));
}

/* The event, and the step that it comes after. */
static void send(int type, int code, float value, const PC_CONTROLS *input)
{
    push(type, code, value);
    hold(input, 1);
}

static void press(int code, const PC_CONTROLS *input)
{
    send(PC_EVENT_KEY_DOWN, code, 0.0f, input);
    send(PC_EVENT_KEY_UP, code, 0.0f, input);
}

/* Runs straight to a place; true if he arrives. */
static bool run_to(const PC_VEC2 to)
{
    const PC_PERSON *p = &player->walker.person;
    int i;

    for (i = 0; i < 30 * SECOND; i++) {
        const float dx = to[0] - p->place[0], dy = to[1] - p->place[1];
        const float a = player->view.angle * 0.01745329f;
        const float far = hypotf(dx, dy);
        const PC_CONTROLS input = {
            .walk_x = (cosf(a) * dx - sinf(a) * dy) / far,
            .walk_y = -(sinf(a) * dx + cosf(a) * dy) / far,
            .sprint = far > 40.0f};

        if (far < 4.0f) {
            return true;
        }
        hold(&input, 1);
    }
    return false;
}

static void walk_and_drive(void)
{
    static const PC_CONTROLS idle, horn = {.horn = true},
                             in = {.throttle = 1.0f, .zoom = 1.0f},
                             turn = {.throttle = 1.0f, .steering = 0.4f},
                             back = {.throttle = -1.0f, .steering = -0.3f},
                             stop = {.handbrake = true};
    const PC_WORLD *w = &state.world;
    const PC_DELIVERY *job = &w->players[0].delivery;
    const uint32_t before = job->random;
    static const PC_VEC2 corners[] = {{-25.0f, -120.0f}, {-25.0f, -345.0f}};
    PC_VEC2 van, door; /* his way between them goes round the building */
    float factor;
    int i;

    CHECK(w->players[0].walker.seat == PC_SEAT_ON_FOOT);
    hold(&idle, SECOND);
    van[0] = w->players[0].walker.person.place[0];
    van[1] = w->players[0].walker.person.place[1];
    memcpy(door, w->stops.bases[0].door, sizeof(door));
    CHECK(run_to(corners[0]) && run_to(corners[1]) && run_to(door));
    CHECK(w->players[0].walker.person.move == PC_MOVE_WALK);
    for (i = 0; i < 30 * SECOND && job->pizzas == 0; i++) {
        hold(&idle, 1);
    }
    CHECK(job->pizzas > 0);
    CHECK(run_to(corners[1]) && run_to(corners[0]) && run_to(van));
    press('f', &idle);
    hold(&idle, 6 * SECOND);
    CHECK(!pc_is_on_foot(&w->players[0]));

    factor = w->players[0].view.zoom_factor;
    send(PC_EVENT_ZOOM, 0, -2.0f, &idle);
    hold(&idle, 1);
    CHECK(w->players[0].view.zoom_factor < factor);
    hold(&in, SECOND);
    CHECK(w->players[0].view.zoom_factor > factor);
    hold(&horn, SECOND / 2);
    for (i = 0; i < 40 && pc_get_player_health(&w->players[0]) == 1.0f; i++) {
        hold(&turn, SECOND);
    }
    CHECK(pc_get_player_health(&w->players[0]) < 1.0f &&
          w->players[0].fuel < 1.0f);
    CHECK(job->random != before && job->order_count > 0);
    press('r', &back);
    hold(&back, 1);
    CHECK(pc_get_player_health(&w->players[0]) == 1.0f &&
          w->players[0].fuel > 0.99f);
    hold(&back, 2 * SECOND);
    press('b', &turn);
    hold(&turn, 1);
    CHECK(w->players[0].sails);
    hold(&turn, 5 * SECOND);
    press('b', &turn);
    hold(&turn, 1);
    CHECK(!w->players[0].sails);
    hold(&stop, 5 * SECOND);
}

/* Beside a moored boat, by hand: too far to drive there. */
static bool stand_by_boat(void)
{
    static const PC_VEC2 east = {1.0f, 0.0f};
    PC_WORLD *w = &state.world;
    const PC_TERRAIN_MAP map = pc_get_world_map(w);
    int i, k;

    for (i = 0; i < w->boats.count; i++) {
        const PC_BOAT *b = &w->boats.items[i];

        for (k = 0; k < 16 && b->state == PC_BOAT_MOORED &&
                    b->kind < PC_BOAT_CARGO; k++) {
            const float a = (float)k * 0.3926991f;
            const PC_VEC2 at = {b->vehicle.collider.center[0] + 50 * cosf(a),
                                b->vehicle.collider.center[1] + 50 * sinf(a)};

            if (pc_get_height(&w->heights, at[0], at[1]) == 0.0f &&
                pc_get_terrain_at(&map, at[0], at[1]) != PC_TERRAIN_SEA) {
                _pc_stand_vehicle(&w->players[0].car,
                                  (PC_FLEET_KIND)w->players[0].car_damage.kind,
                                  at, east);
                return true;
            }
        }
    }
    return false;
}

static void sail(void)
{
    static const PC_CONTROLS idle, ahead = {.throttle = 1.0f},
                             astern = {.throttle = -1.0f, .steering = 0.2f};
    const PC_WORLD *w = &state.world;
    int i;

    CHECK(stand_by_boat());
    twin = state.world;
    hold(&idle, SECOND / 2);
    press('f', &idle);
    hold(&idle, 1);
    CHECK(pc_is_aboard(&w->players[0]));
    hold(&astern, 2 * SECOND);
    hold(&ahead, SECOND);
    for (i = 0; i < 20 && pc_is_aboard(&w->players[0]); i++) {
        hold(&idle, SECOND);
        press('f', &idle);
        hold(&idle, 1);
    }
    CHECK(!pc_is_aboard(&w->players[0]));
    push(PC_EVENT_KEY_DOWN, 'f', 0.0f); /* all of them in one frame */
    push(PC_EVENT_KEY_DOWN, 'r', 0.0f);
    push(PC_EVENT_KEY_DOWN, 'b', 0.0f);
    push(PC_EVENT_ZOOM, 0, 1.0f);
    hold(&idle, 2);
    CHECK(pc_is_aboard(&w->players[0]) && w->players[0].sails &&
          pc_get_player_health(&w->players[0]) == 1.0f);
    hold(&astern, 3 * SECOND);
}

static void start(PC_GRAPHICS *g, const PC_SCENE *scene)
{
    memset(&state, 0, sizeof(state));
    CHECK(pc_load_drive_scene(&state, g, NULL));
    CHECK(pc_start_stage(&stage, scene, &state));
}

static void stop(void)
{
    pc_stop_stage(&stage);
    pc_unload_drive_scene(&state);
}

static void test_run(PC_GRAPHICS *g)
{
    PC_SCENE scene = pc_drive_scene;

    scene.step = step_and_note;
    start(g, &scene);
    CHECK(player->walker.doors != 0);
    twin = state.world;
    walk_and_drive();
    sail();
    CHECK(steps > 5000 && strays == 0);
    stop();
}

/* A frame has no step, or several: what is asked for is done once. */
static void test_once(PC_GRAPHICS *g)
{
    static const PC_CONTROLS idle;
    const PC_WORLD *w = &state.world;
    float factor;

    push(PC_EVENT_KEY_DOWN, 'b', 0.0f);
    push(PC_EVENT_ZOOM, 0, 1.0f);
    pc_draw_stage(&stage, 0.5f, g);
    hold(&idle, 1);
    pc_draw_stage(&stage, 0.5f, g); /* and two more frames without any */
    pc_draw_stage(&stage, 0.9f, g);
    CHECK(!w->players[0].sails && state.input.sail &&
          state.input.notches == 1.0f);
    factor = w->players[0].view.zoom_factor;
    hold(&idle, 1);
    CHECK(w->players[0].sails && w->players[0].view.zoom_factor > factor);
    factor = w->players[0].view.zoom_factor;
    hold(&idle, 8);
    CHECK(w->players[0].sails && w->players[0].view.zoom_factor == factor);

    push(PC_EVENT_KEY_DOWN, 'b', 0.0f); /* with its steps in one frame */
    push(PC_EVENT_KEY_DOWN, 'f', 0.0f);
    hold(&idle, 8);
    CHECK(!w->players[0].sails &&
          w->players[0].walker.seat == PC_SEAT_GETTING_IN);
    hold(&idle, 8 * SECOND);
    CHECK(!w->players[0].sails && w->players[0].walker.seat == PC_SEAT_DRIVING);
}

/* What was asked for before a window waits for it; its keys are its own. */
static void test_window(void)
{
    static const PC_CONTROLS idle;
    static PC_WORLD before;
    const PC_WORLD *w = &state.world;

    push(PC_EVENT_KEY_DOWN, 'b', 0.0f);
    push(PC_EVENT_KEY_DOWN, 27, 0.0f);
    hold(&idle, 1);
    CHECK(state.menu.window == PC_MENU_PAUSE);
    before = *w;
    press('b', &idle);
    press('f', &idle);
    press('r', &idle);
    send(PC_EVENT_ZOOM, 0, 1.0f, &idle);
    hold(&idle, SECOND);
    CHECK(memcmp(&before, w, sizeof(before)) == 0);
    CHECK(state.input.sail && !state.input.seat && !state.input.repair &&
          state.input.notches == 0.0f);
    send(PC_EVENT_KEY_DOWN, 27, 0.0f, &idle);
    CHECK(state.menu.window == PC_MENU_NONE && !w->players[0].sails);
    hold(&idle, 8);
    CHECK(w->players[0].sails && w->players[0].walker.seat == PC_SEAT_DRIVING);

    push(PC_EVENT_KEY_DOWN, 'b', 0.0f); /* a new game forgets it */
    hold(&idle, 1);
    CHECK(state.input.sail);
    pc_stop_stage(&stage);
    CHECK(pc_start_stage(&stage, &pc_drive_scene, &state));
    hold(&idle, 2);
    CHECK(!w->players[0].sails);
}

/* No event changes the world by itself. */
static void test_events(void)
{
    static PC_WORLD before;
    PC_EVENT event = {0};
    int type;

    before = state.world;
    for (type = PC_EVENT_KEY_DOWN; type <= PC_EVENT_CLICK; type++) {
        event.type = (uint16_t)type;
        event.value = 1.0f;
        for (event.code = 1; event.code < 128; event.code++) {
            state.menu.window = PC_MENU_NONE;
            pc_drive_scene.handle(&stage, &event);
        }
    }
    CHECK(memcmp(&before, &state.world, sizeof(before)) == 0);
}

int main(int argc, char **argv)
{
    PC_IMAGE *target = pc_create_image(320, 240);
    PC_GRAPHICS *g = pc_create_image_graphics(target);

    CHECK(g != NULL);
    if (argc > 1) {
        record = fopen(argv[1], "w");
        CHECK(record != NULL);
    }
    test_run(g);
    if (record != NULL) {
        fclose(record);
    }
    start(g, &pc_drive_scene);
    test_once(g);
    test_window();
    test_events();
    stop();

    pc_destroy_graphics(g);
    pc_destroy_image(target);
    return report();
}
