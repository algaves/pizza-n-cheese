/*
 * Their shadows, on the accelerated renderer: the CPU one leaves them out, as
 * they would double the copies.
 */
#include "pc/people.h"

#include "drive_scene_internal.h"

#define SIDE 16.0f  /* world pixels */
#define SOUTH_EAST 2.5f /* from the feet, in the world */

void _pc_draw_people_shadows(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                             const _PC_SCOPE *scope, bool low)
{
    _PC_PERSON_QUADS quads;
    int i;
    float size;
    PC_VEC2 at;

    if (scene->person_shadow == NULL) {
        return; /* the CPU renderer does not load it */
    }
    quads.g = g;
    quads.texture = scene->person_shadow;
    quads.count = 0;
    for (i = 0; i < PC_MAX_PEOPLE; i++) {
        const PC_PERSON *p = &scene->world.people.all[i];

        /* None of who lies flat or is in the water. */
        if (p->move != PC_MOVE_LIE && p->move != PC_MOVE_PRONE &&
            p->move != PC_MOVE_TREAD && p->move != PC_MOVE_CRAWL &&
            _pc_get_person_place(scene, p, scope, low, at, &size)) {
            /* Farther away from one in the air. */
            const float away =
                (SOUTH_EAST + pc_get_person_frame(p).lift) * size;

            _pc_add_person_quad(&quads, at[0] + away, at[1] + away,
                                SIDE * size, 0.0f,
                                0.0f, 1.0f, 1.0f);
        }
    }
    _pc_flush_person_quads(&quads);
}
