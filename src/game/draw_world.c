/* The driving scene's picture: the camera's view and its nodes by layer. */
#include <math.h>
#include <stddef.h>

#include "pc/drive_scene.h"
#include "pc/shape.h"

#include "pc/building_view.h"

#include "draw_solid_internal.h"

#define DEG_TO_RAD (3.14159265358979323846f / 180.0f)

/* The camera's zoom is for this size; other sizes scale the whole view. */
#define VIEW_WIDTH 640.0f
#define VIEW_HEIGHT 480.0f
/* What a node draws comes no farther from it: the largest shadow's corner. */
#define REACH 80.0f
/* The same for a prop or a light, on any side of the screen. */
#define PROP_REACH 180.0f

void _pc_draw_posed_polygon(PC_GRAPHICS *g, const PC_POLYGON *shape,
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

static void draw_body(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene, int body,
                      const PC_POSE *pose, const _PC_SCOPE *scope)
{
    int picture;

    if (_pc_has_solid_art(scene, body)) {
        /* A fallen cone stays under the vehicles; the rest go over them. */
        if (_pc_is_cone(body) && scene->cones[body - PC_WORLD_CONE].fallen) {
            _pc_draw_fallen_cone(g, scene, body, pose,
                                 _pc_get_eye(scope)->position);
        }
        return;
    }
    switch (body) {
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

bool _pc_get_visible_pose(const PC_NODE *node, const _PC_SCOPE *scope,
                          PC_POSE *pose)
{
    if (node == NULL) {
        return false;
    }
    pc_mix_pose(&node->previous, &node->world, scope->alpha, pose);

    return hypotf(pose->position[0] - scope->center[0],
                  pose->position[1] - scope->center[1]) <
           scope->radius + REACH;
}

bool _pc_is_in_sight(const _PC_SCOPE *scope, const PC_VEC2 point, float reach)
{
    const float room = reach * scope->zoom;
    float x = point[0], y = point[1];

    pc_transform_coordinates(&scope->view, &x, &y);

    return x > -room && y > -room && x < scope->width + room &&
           y < scope->height + room;
}

int _pc_find_in_sight(const PC_CELLS *cells, const _PC_SCOPE *scope,
                      uint16_t *found)
{
    const float reach = scope->radius + PROP_REACH;
    const PC_VEC2 low = {scope->center[0] - reach, scope->center[1] - reach};
    const PC_VEC2 high = {scope->center[0] + reach, scope->center[1] + reach};

    return pc_find_in_cells(cells, low, high, found);
}

static void draw_player(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                        const PC_POSE *pose, float zoom)
{
    const PC_DAMAGE *damage = &scene->world.car_damage;

    if (scene->tracks.sinking[0].count > 0) {
        _pc_draw_sinking_vehicle(
            g, scene, damage->kind, 0, damage, pose, zoom,
            pc_get_sink_progress(&scene->tracks.sinking[0]));
    } else {
        _pc_draw_vehicle(g, scene, damage->kind, 0, damage, pose, zoom);
        _pc_draw_door(g, scene, pose, zoom);
    }
}

void _pc_draw_low_player(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                         const _PC_SCOPE *scope)
{
    if (pc_is_aboard(&scene->world) ||
        !pc_is_player_under_span(&scene->world)) {
        return;
    }
    _pc_draw_player_shadow(g, scene, scope);
    _pc_set_height_view(g, &scope->view, _pc_get_eye(scope)->position,
                        scene->world.car_z);
    draw_player(g, scene, &scope->car, scope->zoom);
    pc_set_graphics_view(g, &scope->view);
}

static void draw_node(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                      const PC_NODE *node, const _PC_SCOPE *scope)
{
    const float zoom = scope->zoom;
    PC_POSE pose;

    if (!_pc_get_visible_pose(node, scope, &pose)) {
        return;
    }
    switch (node->kind) {
    case _PC_DRIVE_BODY:
        draw_body(g, scene, node->link, &pose, scope);
        break;
    case _PC_DRIVE_PARKED:
        _pc_draw_vehicle(g, scene,
                         scene->world.parked_damage[node->link].kind, 0,
                         &scene->world.parked_damage[node->link], &pose, zoom);
        break;
    case _PC_DRIVE_TRAFFIC:
        if (scene->tracks.sinking[1 + node->link].count > 0) {
            _pc_draw_sinking_vehicle(
                g, scene, scene->world.traffic.cars[node->link].kind,
                scene->world.traffic.cars[node->link].paint,
                &scene->world.traffic_damage[node->link], &pose, zoom,
                pc_get_sink_progress(&scene->tracks.sinking[1 + node->link]));
            break;
        }
        _pc_draw_vehicle(g, scene,
                         scene->world.traffic.cars[node->link].kind,
                         scene->world.traffic.cars[node->link].paint,
                         &scene->world.traffic_damage[node->link], &pose,
                         zoom);
        _pc_draw_beacons(g, scene, node->link, &pose);
        break;
    case _PC_DRIVE_SPRITE:
        if (!pc_is_aboard(&scene->world) && /* else with the boats */
            !pc_is_player_under_span(&scene->world)) {
            draw_player(g, scene, &pose, zoom);
        }
        break;
    default:
        break;
    }
}

void _pc_set_height_view(PC_GRAPHICS *g, const PC_TRANSFORM *view,
                         const PC_VEC2 at, float z)
{
    /* Below the land it looks smaller: the eye is over it. */
    const float k = pc_get_height_scale(z);
    PC_TRANSFORM low = *view;
    float x = at[0], y = at[1];

    pc_transform_coordinates(view, &x, &y);
    low.a *= k;
    low.b *= k;
    low.c *= k;
    low.d *= k;
    low.tx = x - (low.a * at[0] + low.c * at[1]);
    low.ty = y - (low.b * at[0] + low.d * at[1]);
    pc_set_graphics_view(g, &low);
}

/* How high the vehicle of a node is drawn; 0 for all others. */
static float get_drawn_height(const PC_DRIVE_SCENE *scene, const PC_NODE *node,
                              const PC_VEC2 at)
{
    if (node->kind == _PC_DRIVE_SPRITE) {
        return scene->world.car_z;
    }
    if (node->kind == _PC_DRIVE_TRAFFIC &&
        scene->tracks.sinking[1 + node->link].count > 0) {
        return pc_get_height(&scene->world.heights, at[0], at[1]);
    }
    return 0.0f;
}

float _pc_get_view_zoom(const PC_GRAPHICS *g, const PC_CAMERA *camera,
                        float *radius)
{
    float zoom;
    int width, height;

    pc_get_graphics_size(g, &width, &height);
    if (width <= 0 || height <= 0) {
        return 0.0f;
    }
    zoom = camera->zoom * fminf(width / VIEW_WIDTH, height / VIEW_HEIGHT);
    /* Half the screen diagonal covers every rotation. */
    *radius = hypotf((float)width, (float)height) / 2.0f / zoom;

    return zoom;
}

void _pc_draw_drive_scene(const PC_STAGE *s, float alpha, void *context)
{
    PC_GRAPHICS *g = context;
    PC_DRIVE_SCENE *scene = s->state;
    PC_CAMERA camera;
    const PC_NODE *car = pc_get_node((PC_NODES *)&s->nodes, scene->sprite);
    PC_POSE pose; /* the car's, as it is drawn */
    PC_VEC2 eye;  /* what the heights are seen from above */
    uint16_t order[PC_MAX_NODES];
    PC_TRANSFORM view;
    _PC_SCOPE scope;
    float radius, zoom;
    int width, height, count, i;

    _pc_send_sound(scene);
    if (_pc_is_window_open(scene)) { /* still: nothing is between two steps */
        alpha = 1.0f;
    }
    pc_mix_camera(&scene->previous_view, &scene->world.view, alpha, &camera);
    zoom = _pc_get_view_zoom(g, &camera, &radius);
    if (zoom <= 0.0f) {
        return;
    }
    pc_get_graphics_size(g, &width, &height);

    scope.center[0] = camera.position[0];
    scope.center[1] = camera.position[1];
    scope.radius = radius;
    scope.zoom = zoom;
    scope.alpha = alpha;
    if (car != NULL) {
        pc_mix_pose(&car->previous, &car->world, alpha, &pose);
    }

    pc_identity_transform(&view);
    pc_translate_transform(&view, -camera.position[0], -camera.position[1]);
    pc_rotate_transform(&view, camera.angle * DEG_TO_RAD);
    pc_scale_transform(&view, zoom, zoom);
    pc_translate_transform(&view, width / 2.0f, height / 2.0f);
    pc_set_graphics_view(g, &view);
    scope.view = view;
    scope.width = (float)width;
    scope.height = (float)height;

    eye[0] = car != NULL ? pose.position[0] : camera.position[0];
    eye[1] = car != NULL ? pose.position[1] : camera.position[1];

    scope.car.position[0] = eye[0];
    scope.car.position[1] = eye[1];
    scope.on_foot = pc_is_on_foot(&scene->world);
    if (scope.on_foot) { /* it is over him: the walls lean away from there */
        const PC_PERSON *p = &scene->world.walker.person;

        eye[0] = p->before[0] + (p->place[0] - p->before[0]) * alpha;
        eye[1] = p->before[1] + (p->place[1] - p->before[1]) * alpha;
        scope.walker.position[0] = eye[0];
        scope.walker.position[1] = eye[1];
        scope.walker.angle = p->heading;
    }
    scope.car.angle = car != NULL ? pose.angle : 0.0f;

    count = pc_sort_nodes(&s->nodes, order, PC_MAX_NODES);
    for (i = 0; i < count; i++) {
        const PC_NODE *node = &s->nodes.nodes[order[i]];

        if (node->kind == _PC_DRIVE_TERRAIN) {
            _pc_draw_terrain(g, scene, &view, camera.position[0],
                             camera.position[1], radius,
                             eye, &scope);
        } else if (node->kind == _PC_DRIVE_TRACKS) {
            _pc_draw_effects(g, scene, _PC_LAYER_GROUND, eye, &scope);
        } else if (node->kind == _PC_DRIVE_SHADOWS) {
            _pc_draw_shadows(g, s, &scope);
            _pc_draw_items(g, scene, &scope);
            _pc_draw_delivery_marks(g, scene, &scope,
                                    _PC_MARKS_GROUND);
            _pc_draw_ovens(g, scene, &scope);
            /* All over the vehicles' shadows, and under the vehicles. */
            _pc_draw_people_shadows(g, scene, &scope, false);
            _pc_draw_people(g, scene, &scope, false);
            _pc_draw_customers(g, scene, &scope, false);
            _pc_draw_walker(g, scene, &scope);
        } else if (node->kind == _PC_DRIVE_EXHAUST ||
                   node->kind == _PC_DRIVE_ENGINE_SMOKE) {
            _pc_draw_smoke(g, scene, node->kind == _PC_DRIVE_ENGINE_SMOKE,
                           alpha);
        } else if (node->kind == _PC_DRIVE_SOLIDS) {
            _pc_draw_solids(g, s, &scope);
        } else if (node->kind == _PC_DRIVE_LIGHTS) {
            if (car != NULL) {
                _pc_draw_station_roofs(g, scene, eye, &scope);
                _pc_draw_canopies(g, scene, eye, &scope);
            }
            _pc_draw_cranes(g, scene, false, &scope);
            _pc_draw_lights(g, scene, &scope); /* no tree hides a lamp */
            /* A door's mark: no post's arm or tree's leaves cover it. */
            _pc_draw_delivery_marks(g, scene, &scope, _PC_MARKS_BEHIND);
        } else if (node->kind == _PC_DRIVE_BUILDINGS) {
            /* Walls lean away from where the player is drawn: never over him. */
            if (car != NULL) {
                _pc_draw_buildings(g, scene, eye, &scope);
            }
            _pc_draw_near_posts(g, scene, &scope);
            _pc_draw_delivery_marks(g, scene, &scope, _PC_MARKS_NEAR);
        } else if (node->kind == _PC_DRIVE_SPRAY ||
                   node->kind == _PC_DRIVE_SPRAY_OVER) {
            _pc_draw_effects(g, scene,
                             node->kind == _PC_DRIVE_SPRAY ? _PC_LAYER_AIR
                                                           : _PC_LAYER_OVER,
                             eye, &scope);
        } else {
            const float z =
                get_drawn_height(scene, node, node->world.position);

            if (z != 0.0f) {
                PC_POSE at;

                pc_mix_pose(&node->previous, &node->world, alpha, &at);
                /* His van too is seen from where he is. */
                _pc_set_height_view(g, &view,
                                    node->kind == _PC_DRIVE_SPRITE
                                        ? _pc_get_eye(&scope)->position
                                        : at.position,
                                    z);
                draw_node(g, scene, node, &scope);
                pc_set_graphics_view(g, &view);
            } else {
                draw_node(g, scene, node, &scope);
            }
        }
    }
    _pc_draw_tosses(g, scene, alpha, &scope); /* in the air, over all */
    pc_set_graphics_view(g, NULL);
    if (car != NULL) {
        _pc_draw_instrument(g, scene, pose.position, pose.angle, camera.angle);
    }
    _pc_draw_delivery_guide(g, scene, &scope);
    _pc_draw_wanted(g, scene, &scope);
    if (scene->menu.window != PC_MENU_NONE) {
        _pc_draw_menu(g, scene);
    } else if (scene->start.open) {
        _pc_draw_start(g, scene);
    }
}
