/* The driving scene's picture: the camera's view and its nodes by layer. */
#include <math.h>
#include <stddef.h>

#include "pc/drive_scene.h"
#include "pc/shape.h"

#include "drive_scene_internal.h"

#define DEG_TO_RAD (3.14159265358979323846f / 180.0f)

/* The camera's zoom is for this size; other sizes scale the whole view. */
#define VIEW_WIDTH 640.0f
#define VIEW_HEIGHT 480.0f

/* Turns and moves the polygon from its own pose to the given one. */
static void draw_polygon(PC_GRAPHICS *g, const PC_POLYGON *shape,
                         const PC_POSE *pose, PC_COLOR color)
{
    float x[PC_MAX_VERTICES], y[PC_MAX_VERTICES];
    PC_TRANSFORM place;
    int i;

    pc_identity_transform(&place);
    pc_translate_transform(&place, -shape->center[0], -shape->center[1]);
    pc_rotate_transform(&place, (pose->angle - shape->angle) * DEG_TO_RAD);
    pc_translate_transform(&place, pose->position[0], pose->position[1]);
    for (i = 0; i < shape->count; i++) {
        x[i] = shape->x[i];
        y[i] = shape->y[i];
        pc_transform_coordinates(&place, &x[i], &y[i]);
    }
    pc_draw_filled_polygon(g, x, y, shape->count, color);
}

/* The wall has no picture. */
static void draw_body(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene, int body,
                      const PC_POSE *pose)
{
    static const PC_COLOR wall = {200, 40, 40, 255};
    int picture;

    switch (body) {
    case PC_WORLD_WALL:
        draw_polygon(g, &scene->world.bodies[body].shape, pose, wall);
        return;
    case PC_WORLD_CRATE:
        picture = PC_DRIVE_CRATE;
        break;
    case PC_WORLD_HEAVY_CRATE:
        picture = PC_DRIVE_HEAVY_CRATE;
        break;
    case PC_WORLD_BOULDER:
        picture = PC_DRIVE_BOULDER;
        break;
    default:
        picture = PC_DRIVE_CONE;
        break;
    }
    pc_draw_sprite(g, &scene->body_sprites[picture], pose->position[0],
                   pose->position[1], pose->angle * DEG_TO_RAD);
}

/*
 * The vehicles' shadows, and a plain one under each loose body: its outline
 * cast to the south east.
 */
static void draw_shadows(PC_GRAPHICS *g, const PC_STAGE *s, float alpha)
{
    static const PC_COLOR shade = {0, 0, 0, 80};
    const PC_DRIVE_SCENE *scene = s->state;
    const PC_NODE *node = pc_get_node((PC_NODES *)&s->nodes, scene->sprite);
    PC_POSE pose;
    int i;

    for (i = PC_WORLD_CONE; i < PC_WORLD_BODY_COUNT; i++) {
        const PC_NODE *body =
            pc_get_node((PC_NODES *)&s->nodes, scene->bodies[i]);

        if (body != NULL) {
            pc_mix_pose(&body->previous, &body->world, alpha, &pose);
            pose.position[0] += 5.0f;
            pose.position[1] += 5.0f;
            draw_polygon(g, &scene->world.bodies[i].shape, &pose, shade);
        }
    }
    for (i = 0; i < scene->world.parked_count; i++) {
        const PC_NODE *parked =
            pc_get_node((PC_NODES *)&s->nodes, scene->parked[i]);

        if (parked != NULL) {
            pc_mix_pose(&parked->previous, &parked->world, alpha, &pose);
            _pc_draw_vehicle_shadow(g, scene, scene->level.parked[i].kind,
                                    &pose);
        }
    }
    if (node != NULL) {
        pc_mix_pose(&node->previous, &node->world, alpha, &pose);
        _pc_draw_vehicle_shadow(g, scene, PC_FLEET_SEDAN, &pose);
    }
}

static void draw_node(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                      const PC_NODE *node, float alpha, float zoom)
{
    PC_POSE pose;

    pc_mix_pose(&node->previous, &node->world, alpha, &pose);
    switch (node->kind) {
    case _PC_DRIVE_BODY:
        draw_body(g, scene, node->link, &pose);
        break;
    case _PC_DRIVE_PARKED:
        _pc_draw_vehicle(g, scene, scene->level.parked[node->link].kind,
                         &scene->world.parked_damage[node->link], &pose, zoom);
        break;
    case _PC_DRIVE_SPRITE:
        _pc_draw_vehicle(g, scene, PC_FLEET_SEDAN, &scene->world.car_damage,
                         &pose, zoom);
        break;
    default:
        break;
    }
}

void _pc_draw_drive_scene(const PC_STAGE *s, float alpha, void *context)
{
    PC_GRAPHICS *g = context;
    const PC_DRIVE_SCENE *scene = s->state;
    PC_CAMERA camera;
    uint16_t order[PC_MAX_NODES];
    PC_TRANSFORM view;
    float radius, zoom;
    int width, height, count, i;

    pc_get_graphics_size(g, &width, &height);
    if (width <= 0 || height <= 0) {
        return;
    }
    pc_mix_camera(&scene->previous_view, &scene->world.view, alpha, &camera);
    zoom = camera.zoom *
           fminf(width / VIEW_WIDTH, height / VIEW_HEIGHT);
    /* Half the screen diagonal covers every rotation. */
    radius = hypotf((float)width, (float)height) / 2.0f / zoom;

    pc_identity_transform(&view);
    pc_translate_transform(&view, -camera.position[0], -camera.position[1]);
    pc_rotate_transform(&view, camera.angle * DEG_TO_RAD);
    pc_scale_transform(&view, zoom, zoom);
    pc_translate_transform(&view, width / 2.0f, height / 2.0f);
    pc_set_graphics_view(g, &view);

    count = pc_sort_nodes(&s->nodes, order, PC_MAX_NODES);
    for (i = 0; i < count; i++) {
        const PC_NODE *node = &s->nodes.nodes[order[i]];

        if (node->kind == _PC_DRIVE_TERRAIN) {
            _pc_draw_terrain(g, scene, &view, camera.position[0],
                             camera.position[1], radius);
        } else if (node->kind == _PC_DRIVE_SHADOWS) {
            draw_shadows(g, s, alpha);
        } else if (node->kind == _PC_DRIVE_EXHAUST ||
                   node->kind == _PC_DRIVE_ENGINE_SMOKE) {
            _pc_draw_smoke(g, scene, node->kind == _PC_DRIVE_ENGINE_SMOKE,
                           alpha);
        } else if (node->kind == _PC_DRIVE_BUILDINGS) {
            /* Walls lean away from where the car is drawn: never over it. */
            const PC_NODE *car = pc_get_node(
                (PC_NODES *)&s->nodes, scene->sprite);
            PC_POSE pose;

            if (car != NULL) {
                pc_mix_pose(&car->previous, &car->world, alpha, &pose);
                _pc_draw_buildings(g, scene, pose.position,
                                   camera.position[0], camera.position[1],
                                   radius, zoom);
            }
        } else {
            draw_node(g, scene, node, alpha, zoom);
        }
    }
    pc_set_graphics_view(g, NULL);
}
