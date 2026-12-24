#include "pc/stage.h"

#include <stddef.h>

#include "pc/timestep.h"

static void enter_scene(PC_STAGE *s, const PC_SCENE *scene, void *state)
{
    pc_stop_stage(s);

    s->scene = scene;
    s->state = state;
    s->next = NULL; /* before init, which may already ask for another scene */
    s->next_state = NULL;
    pc_init_nodes(&s->nodes);
    pc_clear_events(&s->events);

    s->running = scene->init == NULL || scene->init(s);
    if (s->running) {
        pc_update_node_poses(&s->nodes);
    }
}

bool pc_start_stage(PC_STAGE *s, const PC_SCENE *scene, void *state)
{
    enter_scene(s, scene, state);

    return s->running;
}

void pc_set_stage_scene(PC_STAGE *s, const PC_SCENE *scene, void *state)
{
    s->next = scene;
    s->next_state = state;
}

void pc_step_stage(PC_STAGE *s, const PC_CONTROLS *input)
{
    PC_EVENT event;

    if (s->running && s->next != NULL) {
        enter_scene(s, s->next, s->next_state);
    }
    if (!s->running) {
        return;
    }

    pc_begin_node_step(&s->nodes);
    if (s->scene->step != NULL) {
        s->scene->step(s, input, (float)(PC_STEP_MS / 1000.0));
    }
    /* A callback may stop the stage: its scene must not be called again. */
    for (int i = 0; i < PC_MAX_EVENTS && s->running &&
                    pc_pop_event(&s->events, &event); i++) {
        if (s->scene->handle != NULL) {
            s->scene->handle(s, &event);
        }
    }
    pc_flush_nodes(&s->nodes);
    pc_update_node_poses(&s->nodes);
}

void pc_draw_stage(const PC_STAGE *s, float alpha, void *context)
{
    if (s->running && s->scene->draw != NULL) {
        s->scene->draw(s, alpha, context);
    }
}

void pc_stop_stage(PC_STAGE *s)
{
    if (!s->running) {
        return;
    }
    s->running = false; /* first, so that quit cannot run itself again */
    if (s->scene->quit != NULL) {
        s->scene->quit(s);
    }
}
