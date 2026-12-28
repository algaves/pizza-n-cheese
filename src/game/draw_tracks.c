/* The effects' pictures, their layers, and the puffs. */
#include <math.h>
#include <string.h>

#include "draw_tracks_internal.h"

/* At most on the CPU renderer; half where a px is over 2 screen px. */
#define CPU_PUFFS 96

bool _pc_load_tracks(PC_DRIVE_SCENE *scene, PC_GRAPHICS *g)
{
    bool broken = false;
    PC_IMAGE *image = _pc_load_optional_image("spray", "", &broken);

    if (image != NULL) {
        scene->spray_texture = pc_create_texture(g, image);
        broken = scene->spray_texture == NULL;
        pc_destroy_image(image);
    }
    image = _pc_load_optional_image("tracks", "", &broken);
    if (image != NULL) {
        scene->tracks_texture = pc_create_texture(g, image);
        broken = broken || scene->tracks_texture == NULL;
        pc_destroy_image(image);
    }
    image = _pc_load_optional_image("water", "", &broken);
    if (image != NULL) {
        scene->water_texture = pc_create_texture(g, image);
        broken = broken || scene->water_texture == NULL;
        pc_destroy_image(image);
    }
    return !broken;
}

void _pc_unload_tracks(PC_DRIVE_SCENE *scene)
{
    pc_destroy_texture(scene->spray_texture);
    pc_destroy_texture(scene->tracks_texture);
    pc_destroy_texture(scene->water_texture);
    scene->water_texture = NULL;
    scene->spray_texture = scene->tracks_texture = NULL;
}

static bool is_in_layer(const PC_DRIVE_SCENE *scene, const PC_SPRAY_PUFF *p,
                        _PC_LAYER layer)
{
    /* Nothing from under a clear span shows over it. */
    if (p->over && !(_pc_is_low(p->z, p->top) &&
                     pc_has_span(&scene->world.heights, p->at[0], p->at[1]))) {
        return layer == _PC_LAYER_OVER;
    }
    return layer == (_pc_is_low(p->z, p->top) ? _PC_LAYER_LOW : _PC_LAYER_AIR);
}

static void draw_puff(PC_GRAPHICS *g, const PC_TEXTURE *texture,
                      const PC_SPRAY_PUFF *p, const PC_VEC2 at, float size,
                      int column)
{
    const float u = (float)column / PC_SPRAY_COLUMNS;
    const float v = (float)p->row / PC_SPRAY_ROWS;
    const float right = u + 1.0f / PC_SPRAY_COLUMNS;
    const float bottom = v + 1.0f / PC_SPRAY_ROWS;

    if (p->angle != 0.0f) {
        const PC_SPRITE sprite = {texture, size, size};

        pc_draw_sprite_part(g, &sprite, at[0], at[1], p->angle, u, v, right,
                            bottom);
    } else {
        pc_draw_upright_part(g, texture, at[0], at[1], size, u, v, right,
                             bottom);
    }
}

/*
 * From the newest back only what is alive and in sight counts, up to the
 * limit, and the last quarter of a full one shows older. Then oldest first.
 */
static void draw_puffs(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                       _PC_LAYER layer, const float eye[2],
                       const _PC_SCOPE *scope, int limit)
{
    const PC_TRACKS *t = &scene->tracks;
    uint16_t chosen[PC_MAX_SPRAY];
    int count = 0;
    int i;

    if (scene->spray_texture == NULL) {
        return;
    }
    for (i = 1; i <= PC_MAX_SPRAY && count < limit; i++) {
        const int index = (t->next_puff + PC_MAX_SPRAY - i) % PC_MAX_SPRAY;
        PC_VEC2 at;
        float size;
        int column;

        if (pc_get_spray_puff(t, index, scope->alpha, at, &size, &column)) {
            _pc_lower(at, t->puffs[index].z, eye);
            if (_pc_is_in_sight(scope, at, 16.0f + size / 2.0f)) {
                chosen[count++] = (uint16_t)index;
            }
        }
    }
    for (i = count - 1; i >= 0; i--) {
        const PC_SPRAY_PUFF *p = &t->puffs[chosen[i]];
        PC_VEC2 at;
        float size;
        int column, old;

        if (!is_in_layer(scene, p, layer)) {
            continue;
        }
        pc_get_spray_puff(t, chosen[i], scope->alpha, at, &size, &column);
        size *= _pc_lower(at, p->z, eye);
        if (count >= limit && (limit - i) * 4 < limit) {
            old = (int)((PC_SPRAY_COLUMNS - 1) *
                        (1.0f - (float)(limit - i) * 4.0f / (float)limit));
            column = column > old ? column : old;
        }
        draw_puff(g, scene->spray_texture, p, at, size, column);
    }
}

void _pc_draw_effects(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                      _PC_LAYER layer, const float eye[2],
                      const _PC_SCOPE *scope)
{
    const bool software = strcmp(pc_get_graphics_name(g), "software") == 0;
    const bool near = software && scope->zoom > 2.0f;

    if (layer == _PC_LAYER_LOW || layer == _PC_LAYER_GROUND) {
        _pc_draw_water(g, scene, layer, eye, scope);
        _pc_draw_strips(g, scene, layer, eye, scope, software, near);
    }
    if (layer == _PC_LAYER_GROUND) {
        return;
    }
    draw_puffs(g, scene, layer, eye, scope,
               !software ? PC_MAX_SPRAY : near ? CPU_PUFFS / 2 : CPU_PUFFS);
}
