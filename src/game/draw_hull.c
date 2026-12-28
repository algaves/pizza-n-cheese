/* What lies around the van that sails and the boats, from where they are. */
#include <math.h>

#include "draw_tracks_internal.h"

#define MAX_RIPPLED 24

bool _pc_get_player_craft(const PC_DRIVE_SCENE *scene, const PC_POSE *pose,
                          PC_CRAFT *c)
{
    const PC_PLAYER *p = &scene->world.players[0];
    const PC_VEHICLE *car = &p->car;
    const float angle = pose->angle * 3.14159265358979323846f / 180.0f;

    c->at[0] = pose->position[0];
    c->at[1] = pose->position[1];
    c->axis[0] = cosf(angle);
    c->axis[1] = sinf(angle);
    c->f = (float)car->velocity[0] * car->ppu / 9.0f;
    c->r = (float)car->velocity[1] * car->ppu / 9.0f;
    c->yaw = (float)car->angular_velocity;
    c->length = pc_fleet[p->car_damage.kind].length;
    c->width = pc_fleet[p->car_damage.kind].width;
    return p->sails && !pc_is_aboard(p);
}

/* The ripples or the foam of one, z from the land. */
static void draw_strips(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                        const PC_HULL *hull, const PC_CRAFT *c, float z,
                        const float eye[2], bool collar)
{
    PC_QUAD pieces[2 * PC_OUTLINE];
    const int count = collar ? PC_OUTLINE : 2 * PC_OUTLINE;
    _PC_BUFFER buffer;
    int i;

    if (!collar) {
        pc_get_ripples(hull, c, scene->tracks.step, pieces);
    } else if (pc_get_collar(&scene->world, hull, c, scene->tracks.step,
                             pieces) <= 0.0f) {
        return;
    }
    buffer.quads = 0;
    for (i = 0; i < count; i++) {
        pieces[i].z[0] = pieces[i].z[1] = z;
        _pc_add_piece(g, scene->tracks_texture, &buffer, &pieces[i], eye);
    }
    _pc_flush(g, scene->tracks_texture, &buffer);
}

/* The sailing van's strips without memory: ripples, or its line of foam. */
void _pc_draw_hull(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                   _PC_LAYER layer, const float eye[2],
                   const _PC_SCOPE *scope, bool collar)
{
    const PC_PLAYER *p = &scene->world.players[0];
    const float z = p->car_z;
    PC_CRAFT c;

    if (!_pc_get_player_craft(scene, &scope->car, &c) ||
        _pc_is_low(z, false) != (layer == _PC_LAYER_LOW)) {
        return;
    }
    /* Ripples standing, its middle on the water. */
    if (!collar &&
        (hypotf(c.f, c.r) >= 1.2f || !scene->tracks.wheels[0].wet ||
         fabsf(pc_get_world_height(&scene->world, c.at[0], c.at[1],
                                   pc_is_player_low(&scene->world, p)) -
               z) >= 4.0f)) {
        return;
    }
    draw_strips(g, scene, &pc_van_hull, &c, z, eye, collar);
}

/*
 * The foam of the boats that leave a wake, and the ripples of a few that lie
 * still: on the CPU renderer the player's or the nearest under way alone.
 */
void _pc_draw_boat_foam(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                        const float eye[2], const _PC_SCOPE *scope,
                        bool software)
{
    const PC_BOATS *boats = &scene->world.boats;
    const int aboard = scene->world.players[0].aboard;
    const float z = -scene->world.heights.drop;
    int i, left = software ? 0 : MAX_RIPPLED;

    for (i = 0; i < boats->count; i++) {
        const PC_BOAT *b = &boats->items[i];
        const bool under_way =
            aboard == i + 1 ||
            (scene->tracks.boats[0].boat == i + 1 &&
             !(software && aboard > 0)) ||
            (scene->tracks.boats[1].boat == i + 1 && !software);
        PC_CRAFT c;
        PC_POSE pose;

        if ((!under_way && (b->state != PC_BOAT_MOORED || left == 0)) ||
            !_pc_get_boat_pose(b, eye, 0.0f, scope, &pose)) {
            continue;
        }
        pc_get_boat_craft(b, &c);
        c.at[0] = pose.position[0]; /* not lowered yet: the strips are */
        c.at[1] = pose.position[1];
        if (aboard == i + 1) {
            c.at[0] = scope->car.position[0];
            c.at[1] = scope->car.position[1];
        }
        left -= !under_way;
        draw_strips(g, scene, &pc_boat_hulls[b->kind], &c, z, eye, under_way);
    }
}
