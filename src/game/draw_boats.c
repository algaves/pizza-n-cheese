/*
 * The boats and ships, on the sea's plane: drawn between the water and the
 * walls, piers and bridges, which hide them. And the cranes over the piers.
 */
#include <math.h>
#include <string.h>

#include "pc/timestep.h"

#include "draw_tracks_internal.h"

#define DEGREES 57.2957795f
#define MAX_SHARP 700.0f /* px: see vehicle_art.c */
#define LARGE 100.0f     /* px: no shadow on the CPU renderer */
#define CRANE_SHADOW_WIDTH 240.0f
#define CRANE_SHADOW_LENGTH 384.0f

static bool is_software(const PC_GRAPHICS *g)
{
    return strcmp(pc_get_graphics_name(g), "software") == 0;
}

/* The cell of the heading: around the clock, or a ship's to east or west. */
static int find_cell(const PC_BOAT_ART *art, float angle)
{
    const int count = art->columns * art->rows;
    const float turned = angle - 360.0f * floorf(angle / 360.0f);

    if (art->columns == 1) {
        return art->rows > 1 && turned > 90.0f && turned < 270.0f;
    }
    return (int)(turned / 360.0f * (float)count + 0.5f) % count;
}

static void draw_cell(PC_GRAPHICS *g, const PC_TEXTURE *texture,
                      const PC_BOAT_ART *art, float width, float height,
                      const PC_POSE *pose)
{
    const int cell = find_cell(art, pose->angle);
    const float u = 0.5f / (float)pc_get_texture_width(texture);
    const float v = 0.5f / (float)pc_get_texture_height(texture);
    const float left = (float)(cell % art->columns) / (float)art->columns;
    const float top = (float)(cell / art->columns) / (float)art->rows;
    const PC_SPRITE sprite = {texture, width, height};

    /* Half a texel in, so that filtering stays inside the cell. */
    pc_draw_sprite_part(g, &sprite, pose->position[0], pose->position[1],
                        pose->angle / DEGREES, left + u, top + v,
                        left + 1.0f / (float)art->columns - u,
                        top + 1.0f / (float)art->rows - v);
}

/* The smallest copy that is not smaller than what shows on screen. */
static const PC_TEXTURE *choose_level(PC_TEXTURE *const *levels, int columns,
                                      float on_screen)
{
    int i = PC_BOAT_LEVELS - 1;

    while (i > (on_screen > MAX_SHARP) &&
           (float)pc_get_texture_width(levels[i]) / (float)columns <
               on_screen) {
        i--;
    }
    return levels[i];
}

void _pc_draw_boat(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                   const PC_BOAT *b, const PC_POSE *pose, float zoom,
                   bool shadow)
{
    const PC_BOAT_LOOK *look = &pc_boats[b->kind];
    const PC_BOAT_ART *art = &scene->boats[b->kind];
    PC_TEXTURE *const *body =
        art->bodies[art->bodies[b->paint][0] != NULL ? b->paint : 0];

    if (body[0] == NULL) { /* no picture: its outline */
        if (!shadow) {
            _pc_draw_posed_polygon(g, &b->vehicle.collider, pose,
                                   (PC_COLOR){226, 214, 190, 255});
        }
        return;
    }
    if (!shadow) {
        draw_cell(g,
                  choose_level(body, art->columns, look->cell[0] * zoom), art,
                  look->cell[0], look->cell[1], pose);
    } else if (!is_software(g)) {
        if (art->shadow != NULL) {
            draw_cell(g, art->shadow, art, look->shadow[0], look->shadow[1],
                      pose);
        }
    } else if (look->length < LARGE) {
        PC_POSE under = *pose;

        under.position[0] += 3.0f;
        under.position[1] += 3.0f;
        _pc_draw_posed_polygon(g, &b->vehicle.collider, &under,
                               (PC_COLOR){0, 0, 0, 80});
    }
}

bool _pc_get_boat_pose(const PC_BOAT *b, const float eye[2], float z,
                       const _PC_SCOPE *scope, PC_POSE *pose)
{
    const float back = (scope->alpha - 1.0f) * (float)(PC_STEP_MS / 1000.0);
    const PC_POLYGON *shape = &b->vehicle.collider;
    PC_VEC2 velocity;

    if (hypotf(shape->center[0] - scope->center[0],
               shape->center[1] - scope->center[1]) >
        scope->radius * 1.4f + 200.0f) {
        return false; /* cheaply: most are */
    }
    pc_get_boat_velocity(&b->vehicle, velocity);
    pose->position[0] = shape->center[0] + velocity[0] * back;
    pose->position[1] = shape->center[1] + velocity[1] * back;
    pose->angle = shape->angle +
                  (float)b->vehicle.angular_velocity * DEGREES * back;
    _pc_lower(pose->position, z, eye);

    return _pc_is_in_sight(scope, pose->position,
                           pc_boats[b->kind].shadow[0] * 0.6f);
}

void _pc_draw_boats(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                    const float eye[2], const _PC_SCOPE *scope)
{
    const PC_BOATS *boats = &scene->world.boats;
    const float z = -scene->world.heights.drop;
    const int aboard = scene->world.players[0].aboard;
    int pass, i;

    for (pass = 0; pass < 2; pass++) { /* every shadow under every boat */
        for (i = 0; i < boats->count; i++) {
            PC_POSE pose;

            if (_pc_get_boat_pose(&boats->items[i], eye, z, scope, &pose)) {
                if (aboard == i + 1) { /* right under the eye */
                    pose = scope->car;
                }
                _pc_set_height_view(g, &scope->view, pose.position, z);
                _pc_draw_boat(g, scene, &boats->items[i], &pose, scope->zoom,
                              pass == 0);
            }
        }
    }
    pc_set_graphics_view(g, &scope->view);
}

void _pc_draw_cranes(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene, bool shadow,
                     const _PC_SCOPE *scope)
{
    const PC_BOATS *boats = &scene->world.boats;
    const PC_BOAT_ART *art = &scene->crane;
    int i;

    if (art->bodies[0][0] == NULL ||
        (shadow && (art->shadow == NULL || is_software(g)))) {
        return;
    }
    for (i = 0; i < boats->crane_count; i++) {
        const PC_POSE pose = {
            {boats->cranes[i].at[0], boats->cranes[i].at[1]},
            boats->cranes[i].angle};

        if (!_pc_is_in_sight(scope, pose.position, 230.0f)) {
            continue;
        }
        if (shadow) {
            draw_cell(g, art->shadow, art, CRANE_SHADOW_WIDTH,
                      CRANE_SHADOW_LENGTH, &pose);
        } else {
            draw_cell(g,
                      choose_level(art->bodies[0], 1,
                                   _PC_CRANE_WIDTH * scope->zoom),
                      art, _PC_CRANE_WIDTH, _PC_CRANE_LENGTH, &pose);
        }
    }
}
