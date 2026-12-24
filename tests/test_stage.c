#include "pc/stage.h"

#include <string.h>

#include "check.h"
#include "pc/timestep.h"

static PC_STAGE stage;
static const PC_CONTROLS idle;

/* What the callbacks did, one letter each. */
static char calls[64];
static int handled;

static void record(char letter)
{
    const size_t length = strlen(calls);

    if (length + 1 < sizeof(calls)) {
        calls[length] = letter;
        calls[length + 1] = '\0';
    }
}

static void reset(void)
{
    pc_stop_stage(&stage);
    calls[0] = '\0';
    handled = 0;
}

static void push(int type, PC_NODE_ID node)
{
    const PC_EVENT event = {.type = (uint16_t)type, .node = node};

    pc_push_event(&stage.events, &event);
}

static bool fail(PC_STAGE *s)
{
    (void)s;
    record('f');

    return false;
}

/* --- a: leaves a node and an event behind; b: checks they are gone --- */

static PC_NODE_ID left_behind;
static int state_a, state_b;

static bool init_a(PC_STAGE *s)
{
    record('a');
    CHECK(s->state == &state_a);
    left_behind = pc_create_node(&s->nodes, PC_NO_NODE, 0);
    pc_get_node(&s->nodes, left_behind)->local.position[0] = 8.0f;

    return true;
}

static void step_a(PC_STAGE *s, const PC_CONTROLS *input, float dt)
{
    (void)s;
    record('s');
    CHECK(input == &idle);
    CLOSE(dt, PC_STEP_MS / 1000.0, 1e-9);
}

static void draw_a(const PC_STAGE *s, float alpha, void *context)
{
    CHECK(s == &stage && alpha == 0.5f && context == &state_b);
    record('d');
}

static void quit_a(PC_STAGE *s)
{
    record('q');
    CHECK(s->state == &state_a);
    CHECK(pc_get_node(&s->nodes, left_behind) != NULL);
    pc_stop_stage(s); /* must not run quit again */
}

static bool init_b(PC_STAGE *s)
{
    PC_EVENT event;

    record('b');
    CHECK(s->state == &state_b);
    CHECK(pc_get_node(&s->nodes, left_behind) == NULL);
    CHECK(s->nodes.used == 0);
    CHECK(!pc_pop_event(&s->events, &event));

    return true;
}

static void step_b(PC_STAGE *s, const PC_CONTROLS *input, float dt)
{
    (void)s, (void)input, (void)dt;
    record('t');
}

static const PC_SCENE scene_a = {init_a, step_a, NULL, draw_a, quit_a};
static const PC_SCENE scene_b = {.init = init_b, .step = step_b};
static const PC_SCENE failing = {fail, step_a, NULL, draw_a, quit_a};
static const PC_SCENE empty = {0};

static void test_scenes(void)
{
    reset();
    pc_step_stage(&stage, &idle); /* not started: nothing to run */
    pc_draw_stage(&stage, 0.5f, &state_b);

    CHECK(pc_start_stage(&stage, &scene_a, &state_a));
    CHECK(stage.running);
    /* placed before the first step */
    CHECK(pc_get_node(&stage.nodes, left_behind)->world.position[0] == 8.0f);
    CHECK(pc_get_node(&stage.nodes, left_behind)->previous.position[0] ==
          8.0f);
    pc_draw_stage(&stage, 0.5f, &state_b);
    pc_step_stage(&stage, &idle);
    CHECK(strcmp(calls, "ads") == 0);

    /* the change waits for the next step, which already runs the new scene */
    push(PC_EVENT_USER, PC_NO_NODE);
    pc_set_stage_scene(&stage, &scene_b, &state_b);
    CHECK(strcmp(calls, "ads") == 0);
    pc_step_stage(&stage, &idle);
    CHECK(strcmp(calls, "adsqbt") == 0);
    pc_step_stage(&stage, &idle);
    CHECK(strcmp(calls, "adsqbtt") == 0);
}

static void test_failed_init(void)
{
    reset();
    CHECK(!pc_start_stage(&stage, &failing, NULL));
    CHECK(!stage.running);
    pc_step_stage(&stage, &idle);
    pc_draw_stage(&stage, 0.5f, &state_b);
    pc_stop_stage(&stage);
    CHECK(strcmp(calls, "f") == 0); /* and no quit */

    /* the same through a change */
    reset();
    CHECK(pc_start_stage(&stage, &scene_a, &state_a));
    pc_set_stage_scene(&stage, &failing, NULL);
    pc_step_stage(&stage, &idle);
    CHECK(!stage.running);
    pc_stop_stage(&stage);
    CHECK(strcmp(calls, "aqf") == 0);
}

static void test_stop(void)
{
    reset();
    CHECK(pc_start_stage(&stage, &scene_a, &state_a));
    pc_stop_stage(&stage);
    pc_stop_stage(&stage);
    CHECK(!stage.running);
    pc_step_stage(&stage, &idle);
    CHECK(strcmp(calls, "aq") == 0);

    /* starting over a running scene quits it first */
    reset();
    CHECK(pc_start_stage(&stage, &scene_a, &state_a));
    CHECK(pc_start_stage(&stage, &empty, NULL));
    CHECK(strcmp(calls, "aq") == 0);

    /* without callbacks events are still consumed */
    push(PC_EVENT_USER, PC_NO_NODE);
    pc_step_stage(&stage, &idle);
    pc_draw_stage(&stage, 0.5f, NULL);
    CHECK(stage.events.count == 0);
    pc_stop_stage(&stage);
}

/* --- an init that asks for another scene right away --- */

static bool init_redirect(PC_STAGE *s)
{
    record('r');
    pc_set_stage_scene(s, &scene_b, &state_b);

    return true;
}

static const PC_SCENE redirect = {.init = init_redirect};

static void test_redirect(void)
{
    reset();
    CHECK(pc_start_stage(&stage, &redirect, NULL));
    pc_step_stage(&stage, &idle);
    CHECK(strcmp(calls, "rbt") == 0);
}

/* --- events --- */

enum { CHAIN = PC_EVENT_USER, FLOOD, KILL, VISIT, STOP };

static PC_NODE_ID victim;
static int visits;

static void step_events(PC_STAGE *s, const PC_CONTROLS *input, float dt)
{
    (void)s, (void)input, (void)dt;
    CHECK(handled == 0); /* the step comes before its events */
}

static void handle_events(PC_STAGE *s, const PC_EVENT *event)
{
    handled++;
    switch (event->type) {
    case CHAIN:
        push(VISIT, victim);
        break;
    case FLOOD:
        push(FLOOD, PC_NO_NODE);
        break;
    case KILL:
        pc_destroy_node(&s->nodes, event->node);
        break;
    case VISIT:
        visits += pc_get_node(&s->nodes, event->node) != NULL;
        break;
    case STOP:
        pc_stop_stage(s);
        break;
    default:
        CHECK(!"unexpected event");
    }
}

static bool init_events(PC_STAGE *s)
{
    victim = pc_create_node(&s->nodes, PC_NO_NODE, 0);
    visits = 0;

    return true;
}

static const PC_SCENE events = {
    .init = init_events, .step = step_events, .handle = handle_events,
};

static void test_events(void)
{
    reset();
    CHECK(pc_start_stage(&stage, &events, NULL));
    push(CHAIN, PC_NO_NODE);
    pc_step_stage(&stage, &idle);
    CHECK(handled == 2 && visits == 1); /* the pushed one, in this step */

    /* a handler that always pushes is cut off, and goes on next step */
    handled = 0;
    push(FLOOD, PC_NO_NODE);
    pc_step_stage(&stage, &idle);
    CHECK(handled == PC_MAX_EVENTS);
    CHECK(stage.events.count == 1);
    handled = 0;
    pc_step_stage(&stage, &idle);
    CHECK(handled == PC_MAX_EVENTS);
    pc_clear_events(&stage.events);

    /* the later event still arrives, with a handle that finds nothing */
    handled = 0;
    visits = 0;
    push(VISIT, victim);
    push(KILL, victim);
    push(VISIT, victim);
    pc_step_stage(&stage, &idle);
    CHECK(handled == 3 && visits == 1);
    CHECK(!(stage.nodes.nodes[victim & 0xffff].flags & PC_NODE_LIVE));

    /* a handler that stops the stage gets no more events */
    handled = 0;
    push(STOP, PC_NO_NODE);
    push(VISIT, victim);
    pc_step_stage(&stage, &idle);
    CHECK(handled == 1 && !stage.running);
}

int main(void)
{
    test_scenes();
    test_failed_init();
    test_stop();
    test_redirect();
    test_events();

    return report();
}
