/*
 * The pizza boxes thrown from the van (delivery_toss.c): each on an arc from it
 * to the door, spinning, seen larger the higher it is, over its shadow.
 */
#include <math.h>

#include "pc/building_view.h"

#include "drive_scene_internal.h"

#define SIDE 14.0f /* world px of the box on the ground */
#define ARC 45.0f  /* px high at the middle of the way */
#define SPINS 2.0f /* turns on the way */

void _pc_draw_tosses(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene, float alpha,
                     const _PC_SCOPE *scope)
{
    static const PC_COLOR shade = {0, 0, 0, 90};
    const PC_DELIVERY *d = &scene->world.players[0].delivery;
    const float *eye = _pc_get_eye(scope)->position;
    float eye_x = eye[0], eye_y = eye[1];
    int i;

    pc_transform_coordinates(&scope->view, &eye_x, &eye_y);
    pc_set_graphics_view(g, NULL);
    for (i = 0; i < PC_MAX_PIZZAS; i++) {
        const PC_TOSS *toss = &d->tosses[i];
        float t, z, k, x, y, half;

        if (toss->steps == 0) {
            continue;
        }
        t = fminf(((float)toss->age + alpha) / (float)toss->steps, 1.0f);
        x = toss->from[0] + t * (toss->to[0] - toss->from[0]);
        y = toss->from[1] + t * (toss->to[1] - toss->from[1]);
        z = toss->from_z + t * (toss->to_z - toss->from_z);
        pc_transform_coordinates(&scope->view, &x, &y);
        /* Its shadow, on the way from one ground to the other. */
        k = pc_get_height_scale(z);
        half = SIDE * scope->zoom * k / 3.0f;
        {
            const float sx = eye_x + k * (x - eye_x);
            const float sy = eye_y + k * (y - eye_y);
            const PC_VERTEX v[4] = {{sx - half, sy, 0, 0, shade},
                                    {sx, sy - half, 0, 0, shade},
                                    {sx + half, sy, 0, 0, shade},
                                    {sx, sy + half, 0, 0, shade}};
            static const int indices[6] = {0, 1, 2, 0, 2, 3};

            pc_draw_geometry(g, NULL, v, 4, indices, 6);
        }
        k = pc_get_height_scale(z + ARC * 4.0f * t * (1.0f - t));
        x = eye_x + k * (x - eye_x);
        y = eye_y + k * (y - eye_y);
        if (scene->toss_art != NULL) {
            /* The arc again, past what the eye alone would show. */
            const float size = SIDE * scope->zoom * k *
                               (1.0f + 2.0f * t * (1.0f - t));
            const PC_SPRITE box = {scene->toss_art, size, size};

            pc_draw_sprite(g, &box, x, y, t * SPINS * 6.2831853f);
        }
    }
    pc_set_graphics_view(g, &scope->view);
}
