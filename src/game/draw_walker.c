/*
 * The player on foot: the courier, empty-handed or with as many boxes as the
 * pizzas with him show, over the people.
 */
#include <math.h>
#include <string.h>

#include "draw_tracks_internal.h"
#include "drive_scene_internal.h"

#define SHADOW_SIDE 16.0f /* world pixels */
#define SOUTH_EAST 2.5f   /* from the feet, in the world */
#define TUCKED 4.0f       /* px back, seated in a wrecked La Caja */
#define DEG_TO_RAD (3.14159265f / 180.0f)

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

/* The worst look of any zone: the CPU renderer draws the whole body with it. */
static PC_DAMAGE_LOOK get_worst_look(const PC_DAMAGE *damage)
{
    PC_DAMAGE_LOOK look = PC_INTACT;
    int i;

    for (i = 0; i < PC_DAMAGE_ZONES; i++) {
        const PC_DAMAGE_LOOK of = pc_get_zone_look(damage, (PC_DAMAGE_ZONE)i);

        look = of > look ? of : look;
    }
    return look;
}

/* Column 5 reaches out: through a door that is not wide open or is bent
 * short, and on the passenger's side of all but La Bola through the driver's. */
static int get_sheet_column(const PC_WALKER *walker, const PC_DAMAGE *damage)
{
    const bool pokes =
        walker->door < 4 || get_worst_look(damage) != PC_INTACT ||
        (walker->side != 0 && damage->kind != PC_FLEET_DELIVERY_A);

    return walker->column == 5 && pokes ? 4 : walker->column;
}

/* La Caja's bent or crumpled front no longer hides the feet of who sits. */
static bool shows_feet(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene)
{
    const PC_PLAYER *p = &scene->world.players[0];
    const PC_DAMAGE *damage = &p->car_damage;
    const int column = p->walker.column;
    const bool software = strcmp(pc_get_graphics_name(g), "software") == 0;

    return damage->kind == PC_FLEET_DELIVERY_C &&
           (column == 4 || column == 5) &&
           (software ? get_worst_look(damage)
                     : pc_get_zone_look(damage, PC_ZONE_FRONT)) >= PC_DENTED;
}

void _pc_draw_walker(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                     const _PC_SCOPE *scope)
{
    const PC_PLAYER *player = &scene->world.players[0];
    const PC_PERSON *p = &player->walker.person;
    const PC_WALKER *walker = &player->walker;
    const bool at_door = walker->seat != PC_SEAT_ON_FOOT;
    int pile = !at_door || walker->boxes
                   ? get_pile(player->delivery.pizzas)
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
        sheet = get_sheet_column(walker, &player->car_damage);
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
    if (at_door && shows_feet(g, scene)) {
        at[0] -= TUCKED * cosf(p->heading * DEG_TO_RAD);
        at[1] -= TUCKED * sinf(p->heading * DEG_TO_RAD);
    }
    size = player->walker.z < 0.0f
               ? pc_get_height_scale(player->walker.z)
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
