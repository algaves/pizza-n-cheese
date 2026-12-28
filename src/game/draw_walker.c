/*
 * The player on foot: the courier, with a box while pizzas are with him and
 * else empty-handed, over the people.
 */
#include <string.h>

#include "draw_tracks_internal.h"
#include "drive_scene_internal.h"

#define SHADOW_SIDE 16.0f /* world pixels */
#define SOUTH_EAST 2.5f   /* from the feet, in the world */

void _pc_draw_walker(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                     const _PC_SCOPE *scope)
{
    const PC_PERSON *p = &scene->world.walker.person;
    const PC_PERSON_FRAME frame = pc_get_person_frame(p);
    const PC_WALKER *walker = &scene->world.walker;
    const bool at_door = walker->seat != PC_SEAT_ON_FOOT;
    const int loaded =
        at_door ? walker->boxes : scene->world.delivery.pizzas > 0;
    const PC_TEXTURE *texture =
        scene->walker_art[loaded][frame.atlas == PC_ATLAS_RUN];
    _PC_PERSON_QUADS quads;
    float size;
    PC_VEC2 at;
    int column = frame.column;
    int sheet = -1; /* the column of the _van sheet */

    if (!scope->on_foot) {
        return;
    }
    /* With the stack in hand he stands with it: the sheet is empty-handed. */
    if (at_door && walker->column >= 0 && scene->walker_van != NULL &&
        !(walker->boxes && (walker->column <= 1 || walker->column == 6))) {
        /* Column 5 pokes through a door that is closed or barely open. */
        sheet = walker->column == 5 && walker->door < 2 ? 4 : walker->column;
    } else if (at_door && (walker->column == 4 || walker->column == 5)) {
        return; /* seated: without the sheet, under the roof */
    }
    if (sheet >= 0) {
        texture = scene->walker_van;
        column = sheet;
    } else if (texture == NULL) { /* no run picture: he walks fast */
        texture = scene->walker_art[loaded][0];
    }
    at[0] = scope->walker.position[0];
    at[1] = scope->walker.position[1];
    size = scene->world.walker.z < 0.0f
               ? pc_get_height_scale(scene->world.walker.z)
               : 1.0f; /* the eye is over him: only smaller */
    if (texture == NULL) {
        return;
    }
    quads.g = g;
    quads.count = 0;
    if (scene->walker_shadow != NULL) {
        const float away = (SOUTH_EAST + frame.lift) * size;

        quads.texture = scene->walker_shadow;
        _pc_add_person_quad(&quads, at[0] + away, at[1] + away,
                            SHADOW_SIDE * size, 0.0f, 0.0f, 1.0f, 1.0f);
        _pc_flush_person_quads(&quads);
    }
    quads.texture = texture;
    if (strcmp(pc_get_graphics_name(g), "software") == 0) {
        _pc_draw_person(g, p, texture, false, column, at, size, scope, NULL);
    } else {
        _pc_draw_person(g, p, texture, false, column, at, size, scope, &quads);
        _pc_flush_person_quads(&quads);
    }
}
