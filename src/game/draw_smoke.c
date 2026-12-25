/* Smoke in the scene: its atlas, who emits it and its two layers. */
#include <math.h>

#include "drive_scene_internal.h"

/*
 * Engines that smoke at once, the player's and the nearest: with its exhaust
 * they fit in the ring, so nobody's smoke is cut short.
 */
#define MAX_ENGINES 3
#define OUT_OF_SIGHT 900.0f /* pixels from the camera's place */

bool _pc_load_smoke(PC_DRIVE_SCENE *scene, PC_GRAPHICS *g)
{
    bool broken = false;
    PC_IMAGE *image = _pc_load_optional_image("smoke", "", &broken);

    if (image != NULL) {
        scene->smoke_texture = pc_create_texture(g, image);
        broken = scene->smoke_texture == NULL;
        pc_destroy_image(image);
    }
    return !broken;
}

/* The nearest parked vehicles' engines, count of them at most. */
static void emit_parked(PC_DRIVE_SCENE *scene, int count)
{
    const PC_WORLD *w = &scene->world;
    const float *eye = w->view.position;
    bool done[PC_MAX_PARKED] = {false};

    for (; count > 0; count--) {
        PC_HIT_REF ref = {PC_HIT_PARKED, -1};
        PC_WORLD_VEHICLE vehicle;
        float nearest = OUT_OF_SIGHT;
        int i;

        for (i = 0; i < w->parked_count; i++) {
            const float *place = w->parked[i].shape.center;
            const float distance = hypotf(place[0] - eye[0], place[1] - eye[1]);

            if (!done[i] && distance < nearest &&
                w->parked_damage[i].engine >= PC_THIN_SMOKE_FROM) {
                nearest = distance;
                ref.index = (int16_t)i;
            }
        }
        if (!pc_get_world_vehicle(w, ref, &vehicle)) {
            return;
        }
        done[ref.index] = true;
        pc_emit_engine_smoke(&scene->smoke, 1 + ref.index, &vehicle);
    }
}

void _pc_step_smoke(PC_DRIVE_SCENE *scene)
{
    const PC_HIT_REF car = {PC_HIT_CAR, 0};
    PC_WORLD_VEHICLE vehicle;

    pc_step_smoke(&scene->smoke);
    if (pc_get_world_vehicle(&scene->world, car, &vehicle)) {
        pc_emit_exhaust(&scene->smoke, 0, &vehicle);
        pc_emit_engine_smoke(&scene->smoke, 0, &vehicle);
    }
    emit_parked(scene, MAX_ENGINES - 1);
}

void _pc_draw_smoke(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene, bool engine,
                    float alpha)
{
    const PC_SMOKE *smoke = &scene->smoke;
    int i;

    if (scene->smoke_texture == NULL) {
        return;
    }
    for (i = 0; i < PC_MAX_PUFFS; i++) {
        const int index = (smoke->next + i) % PC_MAX_PUFFS; /* oldest first */
        const int row = smoke->puffs[index].tone;
        PC_VEC2 at;
        float size;
        int column;

        if ((row != PC_SMOKE_EXHAUST) == engine &&
            pc_get_puff(smoke, index, alpha, at, &size, &column)) {
            pc_draw_upright_part(g, scene->smoke_texture, at[0], at[1], size,
                                 (float)column / PC_SMOKE_COLUMNS,
                                 (float)row / PC_SMOKE_TONES,
                                 (float)(column + 1) / PC_SMOKE_COLUMNS,
                                 (float)(row + 1) / PC_SMOKE_TONES);
        }
    }
}
