/*
 * Runs one scene: its nodes, its events and its fixed step. No SDL.
 *
 * A step: apply a pending scene change, pc_begin_node_step, step, deliver the
 * events, pc_flush_nodes, pc_update_node_poses. Events pushed while
 * delivering arrive in the same step, at most PC_MAX_EVENTS per step (the
 * rest wait for the next one).
 *
 * A scene change runs the old quit, then pc_init_nodes, pc_clear_events and
 * the new init. Starting and changing call pc_update_node_poses after init,
 * so the scene can be drawn before its first step.
 */
#ifndef PC_STAGE_H
#define PC_STAGE_H

#include <stdbool.h>

#include "pc/controls.h"
#include "pc/event.h"
#include "pc/node.h"

typedef struct PC_STAGE PC_STAGE;

/* Any callback may be NULL. The scene's data is s->state. */
typedef struct PC_SCENE {
    bool (*init)(PC_STAGE *s);
    void (*step)(PC_STAGE *s, const PC_CONTROLS *input, float dt);
    void (*handle)(PC_STAGE *s, const PC_EVENT *event);
    void (*draw)(const PC_STAGE *s, float alpha, void *context);
    void (*quit)(PC_STAGE *s); /* only after a successful init */
} PC_SCENE;

struct PC_STAGE {
    const PC_SCENE *scene, *next;
    void *state, *next_state;
    PC_NODES nodes;
    PC_EVENT_QUEUE events;
    bool running; /* false once a scene's init failed or after stopping */
};

/*
 * Initializes *s and runs the scene's init. Zero *s once before its first use
 * (static storage is enough).
 */
bool pc_start_stage(PC_STAGE *s, const PC_SCENE *scene, void *state);
/* Changes scene at the start of the next step. scene must not be NULL. */
void pc_set_stage_scene(PC_STAGE *s, const PC_SCENE *scene, void *state);
/* One fixed step: the step callback gets PC_STEP_MS / 1000 as dt. */
void pc_step_stage(PC_STAGE *s, const PC_CONTROLS *input);
void pc_draw_stage(const PC_STAGE *s, float alpha, void *context);
/* Runs quit once; calling it again does nothing. */
void pc_stop_stage(PC_STAGE *s);

#endif
