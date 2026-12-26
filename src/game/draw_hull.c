/* What lies around the van that sails, drawn from where it is. */
#include <math.h>

#include "draw_tracks_internal.h"

bool _pc_get_player_craft(const PC_DRIVE_SCENE *scene, const PC_POSE *pose,
                          PC_CRAFT *c)
{
    const PC_VEHICLE *car = &scene->world.car;
    const float angle = pose->angle * 3.14159265358979323846f / 180.0f;

    c->at[0] = pose->position[0];
    c->at[1] = pose->position[1];
    c->axis[0] = cosf(angle);
    c->axis[1] = sinf(angle);
    c->f = (float)car->velocity[0] * car->ppu / 9.0f;
    c->r = (float)car->velocity[1] * car->ppu / 9.0f;
    c->yaw = (float)car->angular_velocity;
    c->length = pc_fleet[PC_PLAYER_KIND].length;
    c->width = pc_fleet[PC_PLAYER_KIND].width;
    return scene->world.sails;
}

/* The sailing van's strips without memory: ripples, or its line of foam. */
void _pc_draw_hull(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                   _PC_LAYER layer, const float eye[2],
                   const _PC_SCOPE *scope, bool collar)
{
    const float z = scene->world.car_z;
    PC_QUAD pieces[2 * PC_OUTLINE];
    int count = 2 * PC_OUTLINE;
    PC_CRAFT c;
    _PC_BUFFER buffer;
    int i;

    if (!_pc_get_player_craft(scene, &scope->car, &c) ||
        _pc_is_low(z, false) != (layer == _PC_LAYER_LOW)) {
        return;
    }
    if (collar) {
        count = PC_OUTLINE;
        if (pc_get_collar(&scene->world, &c, scene->tracks.step, pieces) <=
            0.0f) {
            return;
        }
    } else {
        /* Standing, its middle on the water. */
        if (hypotf(c.f, c.r) >= 1.2f || !scene->tracks.wheels[0].wet ||
            fabsf(pc_get_height(&scene->world.heights, c.at[0], c.at[1]) -
                  z) >= 4.0f) {
            return;
        }
        pc_get_ripples(&c, scene->tracks.step, pieces);
    }
    buffer.quads = 0;
    for (i = 0; i < count; i++) {
        pieces[i].z[0] = pieces[i].z[1] = z;
        _pc_add_piece(g, scene->tracks_texture, &buffer, &pieces[i], eye);
    }
    _pc_flush(g, scene->tracks_texture, &buffer);
}
