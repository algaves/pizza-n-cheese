/* Smoke in the scene: its atlas, who emits it and its two layers. */
#include <math.h>

#include "drive_scene_internal.h"

/*
 * Engines that smoke at once, the player's and the nearest: with its exhaust
 * they fit in the ring, so nobody's smoke is cut short. The traffic's exhaust
 * comes last, from the nearest too, and only while half the ring is free.
 */
#define MAX_ENGINES 3
#define MAX_EXHAUSTS 4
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

/* Every vehicle but the player's: the parked ones, then the traffic. */
static PC_HIT_REF get_ref(const PC_WORLD *w, int index)
{
    PC_HIT_REF ref = {PC_HIT_PARKED, (int16_t)index};

    if (index >= w->parked_count) {
        ref.type = PC_HIT_TRAFFIC;
        ref.index = (int16_t)(index - w->parked_count);
    }
    return ref;
}

/* Its engine smokes, or it drives and shows its exhaust. */
static bool is_smoking(const PC_WORLD *w, PC_HIT_REF ref, bool engine)
{
    if (ref.type == PC_HIT_TRAFFIC &&
        w->traffic.cars[ref.index].sea_steps > 0) {
        return false; /* drowned */
    }
    if (engine) {
        return (ref.type == PC_HIT_PARKED
                    ? w->parked_damage[ref.index].engine
                    : w->traffic_damage[ref.index].engine) >=
               PC_THIN_SMOKE_FROM;
    }
    return ref.type == PC_HIT_TRAFFIC &&
           w->traffic.cars[ref.index].state != PC_TRAFFIC_STUCK;
}

/* The nearest vehicles that smoke, count of them at most. */
static void emit_nearest(PC_DRIVE_SCENE *scene, int count, bool engine)
{
    const PC_WORLD *w = &scene->world;
    const float *eye = w->players[0].view.position;
    const int vehicles = w->parked_count + w->traffic.count;
    bool done[PC_MAX_PARKED + PC_MAX_TRAFFIC] = {false};

    for (; count > 0; count--) {
        float nearest = OUT_OF_SIGHT;
        PC_WORLD_VEHICLE vehicle;
        int i, found = -1;

        for (i = 0; i < vehicles; i++) {
            const PC_HIT_REF ref = get_ref(w, i);
            const float *place =
                ref.type == PC_HIT_PARKED
                    ? w->parked[ref.index].shape.center
                    : w->traffic.cars[ref.index].vehicle.collider.center;
            const float distance = hypotf(place[0] - eye[0], place[1] - eye[1]);

            if (!done[i] && distance < nearest &&
                is_smoking(w, ref, engine)) {
                nearest = distance;
                found = i;
            }
        }
        if (found < 0 ||
            !pc_get_world_vehicle(w, get_ref(w, found), &vehicle)) {
            return;
        }
        done[found] = true;
        if (engine) {
            pc_emit_engine_smoke(&scene->smoke, 1 + found, &vehicle);
        } else {
            pc_emit_exhaust(&scene->smoke, 1 + found, &vehicle);
        }
    }
}

static int count_puffs(const PC_SMOKE *smoke)
{
    int i, count = 0;

    for (i = 0; i < PC_MAX_PUFFS; i++) {
        count += smoke->puffs[i].age < smoke->puffs[i].life;
    }
    return count;
}

void _pc_step_smoke(PC_DRIVE_SCENE *scene)
{
    const PC_PLAYER *p = &scene->world.players[0];
    const PC_HIT_REF car = {PC_HIT_CAR, 0};
    PC_WORLD_VEHICLE vehicle;

    pc_step_smoke(&scene->smoke);
    if (scene->tracks.sinking[0].count == 0 && !pc_is_aboard(p) &&
        !pc_is_player_under_span(&scene->world, p) && /* it would be over it */
        pc_get_world_vehicle(&scene->world, car, &vehicle)) {
        if (!pc_is_on_foot(p)) { /* the engine is off */
            pc_emit_exhaust(&scene->smoke, 0, &vehicle);
        }
        pc_emit_engine_smoke(&scene->smoke, 0, &vehicle);
    }
    emit_nearest(scene, MAX_ENGINES - 1, true);
    if (count_puffs(&scene->smoke) < PC_MAX_PUFFS / 2) {
        emit_nearest(scene, MAX_EXHAUSTS, false);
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
