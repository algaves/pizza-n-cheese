#include "pc/drive_scene.h"

#include <math.h>
#include <stddef.h>
#include <stdio.h>

#include "drive_scene_internal.h"
#include "mark_fade.h"
#include "relief_internal.h"

/* Full volume within this distance, then falling as its inverse. */
#define PIXELS_PER_UNIT 80.0f

static PC_NODE_ID add_node(PC_STAGE *s, int kind, int link)
{
    const PC_NODE_ID id = pc_create_node(&s->nodes, PC_NO_NODE, kind);
    PC_NODE *node = pc_get_node(&s->nodes, id);

    if (node != NULL) {
        node->layer = (uint8_t)kind;
        node->link = (int16_t)link;
    }
    return id;
}

/* What moves farther than this in a step was put there: it does not blend. */
#define JUMP 20.0f /* pixels */

static void mirror_polygon(PC_NODES *nodes, PC_NODE_ID id,
                           const PC_POLYGON *shape)
{
    PC_NODE *node = pc_get_node(nodes, id);

    if (node != NULL) {
        if (hypotf(shape->center[0] - node->local.position[0],
                   shape->center[1] - node->local.position[1]) > JUMP) {
            pc_snap_node(nodes, id);
        }
        node->local.position[0] = shape->center[0];
        node->local.position[1] = shape->center[1];
        node->local.angle = shape->angle;
    }
}

/* Every node is a root: the world already has them all in world space. */
static void mirror_world(PC_STAGE *s)
{
    const PC_DRIVE_SCENE *scene = s->state;
    const PC_WORLD *w = &scene->world;
    float position[3];
    int i;

    for (i = 0; i < PC_WORLD_BODY_COUNT; i++) {
        mirror_polygon(&s->nodes, scene->bodies[i], &w->bodies[i].shape);
    }
    for (i = 0; i < w->parked_count; i++) {
        mirror_polygon(&s->nodes, scene->parked[i], &w->parked[i].shape);
    }
    for (i = 0; i < w->traffic.count; i++) {
        mirror_polygon(&s->nodes, scene->traffic[i],
                       &w->traffic.cars[i].vehicle.collider);
    }
    mirror_polygon(&s->nodes, scene->car, &w->car.collider);
    mirror_polygon(&s->nodes, scene->sensor, &w->sensor);
    mirror_polygon(&s->nodes, scene->sprite, &w->car.collider);

    pc_get_listener_position(position,
                             w->bodies[PC_WORLD_BOULDER].shape.center,
                             w->view.position, w->view.angle,
                             PIXELS_PER_UNIT);
    pc_set_voice_position(scene->boulder_voice, position);
}

static bool init_scene(PC_STAGE *s)
{
    PC_DRIVE_SCENE *scene = s->state;
    const char *problem = NULL;
    int i;

    pc_init_world(&scene->world);
    scene->input = (PC_INPUT){.seat = false};
    if (scene->level.zone_count > 0 || scene->level.road_count > 0 ||
        scene->level.building_count > 0 || scene->level.parked_count > 0 ||
        scene->level.sea || scene->level.cover_count > 0 ||
        scene->level.prop_count > 0 || scene->level.item_count > 0) {
        problem = pc_apply_level(&scene->world, &scene->level, &scene->roads);
    }
    if (problem != NULL) {
        fprintf(stderr, "The level: %s\n", problem);
        return false;
    }
    if (scene->world.traffic.count < scene->level.traffic_count) {
        fprintf(stderr, "The level: room for %d of its %d vehicles\n",
                scene->world.traffic.count, scene->level.traffic_count);
    }
    if (scene->world.props.on_road > 0) {
        fprintf(stderr, "The level: %d trees or lamps stand on a road, and are left out\n",
                scene->world.props.on_road);
    }
    if (scene->world.boats.ashore > 0) {
        fprintf(stderr, "The level: %d boats are not on water, and are left out\n",
                scene->world.boats.ashore);
    }
    scene->world.walker.doors = _pc_get_doors(scene);
    scene->world.walker.man = scene->start.man;
    if (pc_get_out(&scene->world)) { /* he starts beside the van */
        pc_snap_view(&scene->world);
    }
    scene->previous_view = scene->world.view;
    pc_init_smoke(&scene->smoke);
    pc_init_tracks(&scene->tracks);
    for (i = 0; i < PC_WORLD_CONES; i++) {
        pc_init_cone(&scene->cones[i], &scene->world.bodies[PC_WORLD_CONE + i]);
    }
    scene->customers = (PC_CUSTOMERS){0};
    scene->water.count = 0;
    _pc_fill_wall_light(scene);

    add_node(s, _PC_DRIVE_TERRAIN, 0);
    add_node(s, _PC_DRIVE_TRACKS, 0);
    add_node(s, _PC_DRIVE_SHADOWS, 0);
    add_node(s, _PC_DRIVE_EXHAUST, 0);
    add_node(s, _PC_DRIVE_SPRAY, 0);
    for (i = 0; i < PC_WORLD_BODY_COUNT; i++) {
        scene->bodies[i] = add_node(s, _PC_DRIVE_BODY, i);
    }
    for (i = 0; i < scene->world.parked_count; i++) {
        scene->parked[i] = add_node(s, _PC_DRIVE_PARKED, i);
    }
    for (i = 0; i < scene->world.traffic.count; i++) {
        scene->traffic[i] = add_node(s, _PC_DRIVE_TRAFFIC, i);
    }
    scene->car = add_node(s, _PC_DRIVE_CAR, 0);
    scene->sensor = add_node(s, _PC_DRIVE_SENSOR, 0);
    scene->sprite = add_node(s, _PC_DRIVE_SPRITE, 0);
    add_node(s, _PC_DRIVE_SPRAY_OVER, 0);
    add_node(s, _PC_DRIVE_SOLIDS, 0);
    add_node(s, _PC_DRIVE_ENGINE_SMOKE, 0);
    add_node(s, _PC_DRIVE_LIGHTS, 0);
    add_node(s, _PC_DRIVE_BUILDINGS, 0);

    mirror_world(s);
    _pc_fill_ground(scene);
    pc_play_voice(scene->boulder_voice, scene->boulder_sample, true);
    pc_init_sound_mix(&scene->sound);
    _pc_start_sound(scene);

    return true;
}

static void step_scene(PC_STAGE *s, const PC_CONTROLS *input, float dt)
{
    PC_DRIVE_SCENE *scene = s->state;
    const bool was_hit = scene->world.sensor_hit;
    const int crowded = scene->world.crowded;
    static const PC_CONTROLS none;
    const PC_CONTROLS *driven; /* what the van hears of them */

    (void)dt; /* always PC_STEP_MS, as pc_step_world's */
    if (_pc_is_window_open(scene)) { /* the world waits behind it */
        if (scene->menu.window == PC_MENU_NONE) {
            _pc_step_start(scene, input);
        }
        _pc_step_ground(scene); /* the window may be resized */
        if (scene->instrument.sources[0] != NULL) {
            _pc_fit_instrument(scene, scene->ground.graphics);
        }
        return;
    }
    scene->previous_view = scene->world.view;
    scene->input.controls = *input;
    pc_step_world(&scene->world, &scene->input);
    scene->input = (PC_INPUT){.seat = false}; /* done, once */
    if (scene->world.sunk) { /* a cut: nothing is between the two places */
        scene->previous_view = scene->world.view;
    }
    if (crowded == 0 && scene->world.crowded > 0) { /* once is enough */
        fprintf(stderr, "More things touch, or are near, than fit\n");
    }
    driven = pc_is_on_foot(&scene->world) ? &none : input;
    pc_step_tracks(&scene->tracks, &scene->world, &scene->level,
                   &scene->roads, driven);
    pc_step_sound_mix(&scene->sound, &scene->world, &scene->tracks, driven);
    _pc_step_smoke(scene);
    for (int cone = 0; cone < PC_WORLD_CONES; cone++) {
        pc_step_cone(&scene->cones[cone],
                     &scene->world.bodies[PC_WORLD_CONE + cone]);
    }
    _pc_step_mark_fade(scene->mark_faded, &scene->world);
    pc_step_customers(&scene->customers, &scene->world);
    _pc_step_ground(scene);
    _pc_step_water_picture(scene);
    if (scene->instrument.sources[0] != NULL) {
        _pc_fit_instrument(scene, scene->ground.graphics);
    }
    if (scene->world.swapped) { /* two vans changed places: no blending */
        int i;

        pc_snap_node(&s->nodes, scene->car);
        pc_snap_node(&s->nodes, scene->sprite);
        for (i = 0; i < scene->world.parked_count; i++) {
            pc_snap_node(&s->nodes, scene->parked[i]);
        }
    }
    mirror_world(s);

    if (scene->world.sensor_hit != was_hit) {
        PC_EVENT event = {0};

        event.type = PC_EVENT_SENSOR;
        event.node = scene->sensor;
        event.code = scene->world.sensor_hit;
        pc_push_event(&s->events, &event);
    }
}

/* In play it only notes, in scene->input, what the next step will do. */
static void handle_event(PC_STAGE *s, const PC_EVENT *event)
{
    PC_DRIVE_SCENE *scene = s->state;
    const bool key = event->type == PC_EVENT_KEY_DOWN;
    PC_EVENT in_window;

    /* A button that is Enter or Back in a window, and an action in play. */
    if (key && event->value != 0.0f &&
        (scene->menu.window != PC_MENU_NONE || scene->start.open)) {
        in_window = *event;
        in_window.code = (int32_t)event->value;
        event = &in_window;
    }

    if (event->type != PC_EVENT_KEY_UP) { /* a release shows nothing */
        scene->menu.stale = true;
    }
    if (key && event->code == 'm') {
        scene->muted = !scene->muted;
        pc_set_audio_muted(scene->audio, scene->muted);
    } else if (scene->menu.window != PC_MENU_NONE) {
        _pc_handle_menu(scene, event);
        if (scene->menu.quit_asked) {
            pc_stop_stage(s); /* and with it the program ends */
        }
    } else if (scene->start.open) {
        if (key && (event->code == 27 || event->code == '\b')) {
            _pc_open_menu(&scene->menu, PC_MENU_MAIN);
        } else {
            _pc_handle_start(scene, event);
        }
    } else if (key && (event->code == 27 || event->code == 'p')) {
        _pc_open_menu(&scene->menu, PC_MENU_PAUSE);
    } else if (event->type == PC_EVENT_KEY_DOWN && event->code == 'u') {
        scene->instrument.miles = !scene->instrument.miles;
    } else if (event->type == PC_EVENT_KEY_DOWN && event->code == 'r') {
        scene->input.repair = true;
    } else if (event->type == PC_EVENT_KEY_DOWN && event->code == 'b') {
        scene->input.sail = !scene->input.sail; /* twice is not at all */
    } else if (event->type == PC_EVENT_KEY_DOWN && event->code == 'f') {
        scene->input.seat = true;
    } else if (event->type == PC_EVENT_ZOOM) {
        scene->input.notches += event->value;
    }
}

static void quit_scene(PC_STAGE *s)
{
    PC_DRIVE_SCENE *scene = s->state;

    pc_stop_voice(scene->boulder_voice);
    _pc_stop_sound(scene);
}

const PC_SCENE pc_drive_scene = {init_scene, step_scene, handle_event,
                                 _pc_draw_drive_scene, quit_scene};
