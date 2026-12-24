/* The driving scene's picture: the camera's view and its nodes by layer. */
#include <math.h>
#include <stddef.h>

#include "pc/drive_scene.h"
#include "pc/shape.h"

#include "drive_scene_internal.h"

#define DEG_TO_RAD (3.14159265358979323846f / 180.0f)

static float mix(float from, float to, float alpha)
{
    return from + (to - from) * alpha;
}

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

static PC_COLOR body_color(int body)
{
    static const PC_COLOR wall = {200, 40, 40, 255};
    static const PC_COLOR cone = {255, 90, 0, 255};
    static const PC_COLOR crate = {225, 150, 50, 255};
    static const PC_COLOR heavy_crate = {40, 50, 160, 255};
    static const PC_COLOR boulder = {55, 55, 55, 255};

    switch (body) {
    case PC_WORLD_WALL:
        return wall;
    case PC_WORLD_CRATE:
        return crate;
    case PC_WORLD_HEAVY_CRATE:
        return heavy_crate;
    case PC_WORLD_BOULDER:
        return boulder;
    default:
        return cone;
    }
}

static void draw_node(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                      const PC_NODE *node, float alpha)
{
    static const PC_COLOR green = {0, 255, 0, 255};
    static const PC_COLOR cyan = {0, 255, 255, 255};
    static const PC_COLOR magenta = {255, 0, 255, 255};
    const PC_WORLD *w = &scene->world;
    PC_POSE pose;

    pc_mix_pose(&node->previous, &node->world, alpha, &pose);
    switch (node->kind) {
    case _PC_DRIVE_BODY:
        draw_polygon(g, &w->bodies[node->link].shape, &pose,
                     body_color(node->link));
        break;
    case _PC_DRIVE_CAR:
        draw_polygon(g, &w->car.collider, &pose, green);
        break;
    case _PC_DRIVE_SENSOR:
        draw_polygon(g, &w->sensor, &pose, w->sensor_hit ? cyan : magenta);
        break;
    case _PC_DRIVE_SPRITE:
        pc_draw_sprite(g, &scene->car_sprite, pose.position[0],
                       pose.position[1], pose.angle * DEG_TO_RAD);
        break;
    default:
        break;
    }
}

void _pc_draw_drive_scene(const PC_STAGE *s, float alpha, void *context)
{
    PC_GRAPHICS *g = context;
    const PC_DRIVE_SCENE *scene = s->state;
    const PC_CAMERA *from = &scene->previous_view;
    const PC_CAMERA *to = &scene->world.view;
    const float cx = mix(from->position[0], to->position[0], alpha);
    const float cy = mix(from->position[1], to->position[1], alpha);
    const float zoom = mix(from->zoom, to->zoom, alpha);
    uint16_t order[PC_MAX_NODES];
    PC_TRANSFORM view;
    float radius;
    int width, height, count, i;

    pc_get_graphics_size(g, &width, &height);
    /* Half the screen diagonal covers every rotation. */
    radius = hypotf((float)width, (float)height) / 2.0f / zoom;

    pc_identity_transform(&view);
    pc_translate_transform(&view, -cx, -cy);
    pc_rotate_transform(&view, mix(from->angle, to->angle, alpha) *
                                   DEG_TO_RAD);
    pc_scale_transform(&view, zoom, zoom);
    pc_translate_transform(&view, width / 2.0f, height / 2.0f);
    pc_set_graphics_view(g, &view);

    count = pc_sort_nodes(&s->nodes, order, PC_MAX_NODES);
    for (i = 0; i < count; i++) {
        const PC_NODE *node = &s->nodes.nodes[order[i]];

        if (node->kind == _PC_DRIVE_TERRAIN) {
            _pc_draw_terrain(g, &scene->world, cx, cy, radius);
        } else if (node->kind == _PC_DRIVE_GRID) {
            _pc_draw_grid(g, cx, cy, radius, 1.0f / zoom);
        } else {
            draw_node(g, scene, node, alpha);
        }
    }
    pc_set_graphics_view(g, NULL);
}
