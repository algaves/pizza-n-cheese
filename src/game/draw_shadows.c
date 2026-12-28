#include <math.h>
/* The layer of shadows on the ground, under everything that casts one. */
#include <string.h>

#include "drive_scene_internal.h"

static const PC_COLOR shade = {0, 0, 0, 80};

/* A sinking vehicle's shadow fades away first. */
static float get_sink_shade(float p)
{
    return fmaxf(1.0f - p / 0.12f, 0.0f);
}

/* An outline cast to the south east. */
static void draw_plain(PC_GRAPHICS *g, const PC_POLYGON *shape, PC_POSE pose)
{
    pose.position[0] += 5.0f;
    pose.position[1] += 5.0f;
    _pc_draw_posed_polygon(g, shape, &pose, shade);
}

/* On the CPU the traffic's are plain: there may be many, and theirs are big. */
static void draw_traffic(PC_GRAPHICS *g, const PC_STAGE *s,
                         const _PC_SCOPE *scope)
{
    const PC_DRIVE_SCENE *scene = s->state;
    const bool plain = strcmp(pc_get_graphics_name(g), "software") == 0;
    PC_POSE pose;
    int i;

    for (i = 0; i < scene->world.traffic.count; i++) {
        const PC_TRAFFIC_CAR *car = &scene->world.traffic.cars[i];

        if (!_pc_get_visible_pose(
                pc_get_node((PC_NODES *)&s->nodes, scene->traffic[i]), scope,
                &pose)) {
            continue;
        }
        if (scene->tracks.sinking[1 + i].count > 0) {
            const float sunk =
                pc_get_sink_progress(&scene->tracks.sinking[1 + i]);
            const float z = pc_get_height(&scene->world.heights,
                                          pose.position[0], pose.position[1]);

            _pc_set_height_view(g, &scope->view, pose.position, z);
            _pc_draw_faded_shadow(g, scene, car->kind, &pose,
                                  get_sink_shade(sunk));
            pc_set_graphics_view(g, &scope->view);
        } else if (plain) {
            draw_plain(g, &car->vehicle.collider, pose);
        } else {
            _pc_draw_vehicle_shadow(g, scene, car->kind, &pose);
        }
    }
}

/* What the heights of the player's van are seen from. */
static const float *get_from(const _PC_SCOPE *scope, const PC_POSE *van)
{
    return scope->on_foot ? scope->walker.position : van->position;
}

void _pc_draw_player_shadow(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                            const _PC_SCOPE *scope)
{
    const PC_WORLD *w = &scene->world;
    const PC_PLAYER *p = &w->players[0];
    PC_POSE pose = scope->car;
    const float ground =
        pc_get_world_height(w, pose.position[0], pose.position[1],
                            pc_is_player_low(w, p));
    /* In the air the shadow stays on what is below. */
    const float high = fmaxf(p->car_z - ground, 0.0f);
    PC_QUAD collar[PC_OUTLINE];
    PC_CRAFT craft;
    float wet;

    if (pc_is_aboard(p)) {
        return;
    }
    pose.position[0] += 0.7f * high;
    pose.position[1] += 0.7f * high;
    if (scene->tracks.sinking[0].count > 0) {
        _pc_set_height_view(g, &scope->view, get_from(scope, &pose), p->car_z);
        _pc_draw_faded_shadow(
            g, scene, p->car_damage.kind, &pose,
            get_sink_shade(pc_get_sink_progress(&scene->tracks.sinking[0])));
    } else if (_pc_get_player_craft(scene, &scope->car, &craft) &&
               (wet = pc_get_collar(w, &pc_van_hull, &craft,
                                    scene->tracks.step, collar)) > 0.0f) {
        /* On water it barely shows, and lies nearer. */
        pose.position[0] -= 2.0f * wet;
        pose.position[1] -= 2.0f * wet;
        _pc_set_height_view(g, &scope->view, get_from(scope, &pose), p->car_z);
        _pc_draw_faded_shadow(g, scene, p->car_damage.kind, &pose,
                              1.0f - 0.5f * wet);
    } else { /* on what is below, which may be the sea */
        _pc_set_height_view(g, &scope->view, get_from(scope, &pose),
                            pc_get_world_height(w, pose.position[0],
                                                pose.position[1],
                                                pc_is_player_low(w, p)));
        _pc_draw_vehicle_shadow(g, scene, p->car_damage.kind, &pose);
        _pc_draw_door_shadow(g, scene, &pose);
    }
    pc_set_graphics_view(g, &scope->view);
}

void _pc_draw_shadows(PC_GRAPHICS *g, const PC_STAGE *s,
                      const _PC_SCOPE *scope)
{
    const PC_DRIVE_SCENE *scene = s->state;
    PC_NODES *nodes = (PC_NODES *)&s->nodes;
    PC_POSE pose;
    int i;

    _pc_draw_light_shadows(g, scene, scope);
    _pc_draw_tree_shadows(g, scene, scope);
    _pc_draw_cranes(g, scene, true, scope);
    _pc_draw_pumps(g, scene, scope);
    for (i = PC_WORLD_CONE; i < PC_WORLD_BODY_COUNT; i++) {
        if (_pc_get_visible_pose(pc_get_node(nodes, scene->bodies[i]), scope,
                                 &pose)) {
            draw_plain(g, &scene->world.bodies[i].shape, pose);
        }
    }
    for (i = 0; i < scene->world.parked_count; i++) {
        if (_pc_get_visible_pose(pc_get_node(nodes, scene->parked[i]), scope,
                                 &pose)) {
            _pc_draw_vehicle_shadow(
                g, scene, scene->world.parked_damage[i].kind, &pose);
        }
    }
    draw_traffic(g, s, scope);
    /* Else with the boats. */
    if (!pc_is_player_under_span(&scene->world, &scene->world.players[0])) {
        _pc_draw_player_shadow(g, scene, scope);
    }
    _pc_draw_tree_bases(g, scene, scope);
    _pc_draw_post_feet(g, scene, scope);
}
