/* Smoke in the scene: its atlas, who emits it and its two layers. */
#include "drive_scene_internal.h"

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

void _pc_step_smoke(PC_DRIVE_SCENE *scene)
{
    const PC_HIT_REF car = {PC_HIT_CAR, 0};
    PC_WORLD_VEHICLE vehicle;

    pc_step_smoke(&scene->smoke);
    if (pc_get_world_vehicle(&scene->world, car, &vehicle)) {
        pc_emit_exhaust(&scene->smoke, 0, &vehicle);
    }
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
