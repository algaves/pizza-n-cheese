/*
 * The customers (customers.c) and their pictures: with the people of the same
 * layer, each with its shadow on the accelerated renderer.
 */
#include <stdio.h>
#include <string.h>

#include "drive_scene_internal.h"

#define SHADOW_SIDE 16.0f /* world pixels */
#define SOUTH_EAST 2.5f   /* from the feet, in the world */

bool _pc_load_customers(PC_DRIVE_SCENE *scene, PC_GRAPHICS *g)
{
    static const uint8_t kinds[] = {
        PC_PERSON_SHOPPER, PC_PERSON_PARASOL, PC_PERSON_STUDENT,
        PC_PERSON_SUNHAT, PC_PERSON_TWOPIECE, PC_PERSON_STRAWHAT};
    bool broken = false;
    size_t i;

    for (i = 0; i < sizeof(kinds); i++) {
        const PC_PERSON_LOOK *look = &pc_people[kinds[i]];
        char path[64];

        /* Without a sea there is no beach to order from. */
        if ((look->atlases & (1u << PC_ATLAS_BEACH)) && !scene->level.sea) {
            continue;
        }
        snprintf(path, sizeof(path), "sprites/person_%s_catch.png",
                 look->name);
        scene->catch_art[kinds[i]] =
            _pc_load_picture(g, path, 1, 1.0f, &broken);
    }
    return !broken;
}

void _pc_unload_customers(PC_DRIVE_SCENE *scene)
{
    int i;

    for (i = 0; i < PC_PERSON_KINDS; i++) {
        pc_destroy_texture(scene->catch_art[i]);
        scene->catch_art[i] = NULL;
    }
}

bool _pc_is_towel_taken(const PC_DRIVE_SCENE *scene, const PC_PERSON *bather)
{
    int i;

    for (i = 0; i < PC_MAX_CUSTOMERS; i++) {
        const PC_CUSTOMER *c = &scene->customers.all[i];

        if (c->person.alive && c->towel == bather->spot &&
            scene->catch_art[c->person.kind] != NULL) {
            return true;
        }
    }
    return false;
}

void _pc_draw_customers(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                        const _PC_SCOPE *scope, bool low)
{
    const bool software = strcmp(pc_get_graphics_name(g), "software") == 0;
    _PC_PERSON_QUADS quads;
    int i;

    quads.g = g;
    quads.count = 0;
    for (i = 0; i < PC_MAX_CUSTOMERS; i++) {
        const PC_CUSTOMER *c = &scene->customers.all[i];
        const PC_TEXTURE *texture = scene->catch_art[c->person.kind];
        PC_VEC2 at;
        float size;

        if (texture == NULL || !_pc_get_person_place(scene, &c->person, scope,
                                                     low, at, &size)) {
            continue;
        }
        if (scene->walker_shadow != NULL) { /* not on the CPU renderer */
            quads.texture = scene->walker_shadow;
            _pc_add_person_quad(&quads, at[0] + SOUTH_EAST * size,
                                at[1] + SOUTH_EAST * size, SHADOW_SIDE * size,
                                0.0f, 0.0f, 1.0f, 1.0f);
            _pc_flush_person_quads(&quads);
        }
        quads.texture = texture;
        _pc_draw_person(g, &c->person, texture, false, c->column, at, size,
                        scope, software ? NULL : &quads);
        _pc_flush_person_quads(&quads);
    }
}
