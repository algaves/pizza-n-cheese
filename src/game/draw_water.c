/* The moving water: the sea's frame and the sprites that live on it. */
#include <math.h>

#include "draw_tracks_internal.h"

void _pc_step_water_picture(PC_DRIVE_SCENE *scene)
{
    const PC_PLAYER *p = &scene->world.players[0];
    PC_GROUND_PICTURE *ground = &scene->ground;
    const uint32_t step = scene->tracks.step;
    const float side = PC_CHUNK_PIXELS;
    const float origin = pc_get_ground_origin(&ground->cache);
    float radius, zoom;
    int slot, limit;

    ground->frame = (int)(step / 15u % PC_SEA_FRAMES); /* 8 a second */
    pc_age_water(&scene->water, step);
    zoom = ground->graphics == NULL
               ? 0.0f
               : _pc_get_view_zoom(ground->graphics, &p->view,
                                   &radius);
    if (zoom <= 0.0f) {
        return;
    }
    /* Fewer where they are large: over 40 screen px. */
    limit = 16.0f * zoom > 40.0f ? PC_WATER_SPRITES / 2 : PC_WATER_SPRITES;
    for (slot = 0; slot < PC_GROUND_SLOTS; slot++) {
        const int cell = ground->cache.cells[slot];
        const float *eye = p->view.position;
        float x, y;

        if (cell < 0 || ground->water[slot].count == 0) {
            continue;
        }
        x = origin + (cell % ground->cache.side + 0.5f) * side;
        y = origin + (cell / ground->cache.side + 0.5f) * side;
        if (hypotf(x - eye[0], y - eye[1]) < radius + side) {
            pc_start_water(&scene->water, &ground->water[slot], step, eye,
                           radius, limit);
        }
    }
}

/* The glints and laps, under all else of their layer. */
void _pc_draw_water(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                       _PC_LAYER layer, const float eye[2],
                       const _PC_SCOPE *scope)
{
    int i;

    if (scene->water_texture == NULL) {
        return;
    }
    for (i = 0; i < scene->water.count; i++) {
        const PC_WATER_SPRITE *s = &scene->water.sprites[i];
        const float age = (float)(scene->tracks.step - s->born) -
                          (1.0f - scope->alpha);
        PC_VEC2 at;
        float size, z;
        int column, row;

        if (!pc_get_water_sprite(s, age, at, &size, &column, &row) ||
            column == 0) {
            continue;
        }
        /* The sea's also under a bridge. */
        z = pc_is_on_lake(&s->place) ? 0.0f : -scene->world.heights.drop;
        if (_pc_is_low(z, false) != (layer == _PC_LAYER_LOW)) {
            continue;
        }
        size *= _pc_lower(at, z, eye);
        if (!_pc_is_in_sight(scope, at, size)) {
            continue;
        }
        pc_draw_upright_part(g, scene->water_texture, at[0], at[1], size,
                             (float)column / PC_WATER_COLUMNS,
                             (float)row / PC_WATER_ROWS,
                             (float)(column + 1) / PC_WATER_COLUMNS,
                             (float)(row + 1) / PC_WATER_ROWS);
    }
}
