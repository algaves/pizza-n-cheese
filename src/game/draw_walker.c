/*
 * The player on foot: the courier, empty-handed or with as many boxes as the
 * pizzas with him show, over the people.
 */
#include <string.h>

#include "draw_tracks_internal.h"
#include "drive_scene_internal.h"

#define SHADOW_SIDE 16.0f /* world pixels */
#define SOUTH_EAST 2.5f   /* from the feet, in the world */

/* Which pile so many pizzas make. */
static int get_pile(int pizzas)
{
    return pizzas <= 0 ? 0 : pizzas == 1 ? 1 : pizzas <= 3 ? 2 : 3;
}

/* A run with a pile has shorter strides: the column is that of the frame the
 * people's stride would reach at this much farther. */
static PC_PERSON_FRAME get_frame(const PC_PERSON *p, int pile)
{
    /* px a frame: the stack and the tower, the woman and the man */
    static const float run[2][2] = {{4.0f, 3.7f}, {3.4f, 3.2f}};
    PC_PERSON stride = *p;

    if (pile >= 2 && p->move == PC_MOVE_RUN) {
        stride.distance *= pc_people[p->kind].run_advance /
                           run[pile - 2][p->kind == PC_PERSON_COURIER_MAN];
    }
    return pc_get_person_frame(&stride);
}

void _pc_draw_walker(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                     const _PC_SCOPE *scope)
{
    const PC_PERSON *p = &scene->world.walker.person;
    const PC_WALKER *walker = &scene->world.walker;
    const bool at_door = walker->seat != PC_SEAT_ON_FOOT;
    int pile = !at_door || walker->boxes
                   ? get_pile(scene->world.delivery.pizzas)
                   : 0;
    const PC_PERSON_FRAME frame = get_frame(p, pile);
    const PC_TEXTURE *texture;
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
    } else {
        while (pile > 0 && scene->walker_art[pile][0] == NULL) {
            pile--; /* without the tower the stack, and so down */
        }
        texture = scene->walker_art[pile][frame.atlas == PC_ATLAS_RUN];
        if (texture == NULL) { /* no run picture: he walks fast */
            texture = scene->walker_art[pile][0];
        }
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
