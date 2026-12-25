/* A vehicle whose zones look differently damaged, put together from atlases. */
#include "drive_scene_internal.h"

/* Vertices along the vehicle and across it: the zones' borders. */
#define ALONG 4
#define ACROSS 3
#define VERTICES (ALONG * ACROSS)

/* What each quad of the grid shows, from the rear and from the left. */
static const PC_DAMAGE_ZONE quads[ACROSS - 1][ALONG - 1] = {
    {PC_ZONE_REAR, PC_ZONE_LEFT, PC_ZONE_FRONT},
    {PC_ZONE_REAR, PC_ZONE_RIGHT, PC_ZONE_FRONT}};

/* The same places for every atlas; only the inset depends on its size. */
static void init_grid(PC_VERTEX *grid, const PC_TEXTURE *atlas,
                      const PC_FLEET_VEHICLE *size, const PC_POSE *pose)
{
    const float half_x = size->cell_width / 2.0f;
    const float half_y = size->cell_height / 2.0f;
    const float x[ALONG] = {-half_x, -size->cut, size->cut, half_x};
    const float y[ACROSS] = {-half_y, 0.0f, half_y};
    /* Half a texel in at the cell's border, as when it is drawn whole. */
    const float inset_u = 0.5f / (float)pc_get_texture_width(atlas);
    const float inset_v = 0.5f / (float)pc_get_texture_height(atlas);
    const int frame = pc_get_heading_frame(pose->angle);
    const PC_COLOR white = {255, 255, 255, 255};
    PC_TRANSFORM place;
    int i;

    pc_identity_transform(&place);
    pc_rotate_transform(&place, pose->angle * 3.14159265358979323846f / 180.0f);
    pc_translate_transform(&place, pose->position[0], pose->position[1]);
    for (i = 0; i < VERTICES; i++) {
        const int column = i % ALONG, row = i / ALONG;
        PC_VERTEX *v = &grid[i];

        v->x = x[column];
        v->y = y[row];
        v->u = ((float)(frame % _PC_ATLAS_COLUMNS) + v->x / size->cell_width +
                0.5f) / _PC_ATLAS_COLUMNS;
        v->v = ((float)(frame / _PC_ATLAS_COLUMNS) + v->y / size->cell_height +
                0.5f) / _PC_ATLAS_COLUMNS;
        v->u += column == 0           ? inset_u
                : column == ALONG - 1 ? -inset_u
                                      : 0.0f;
        v->v += row == 0            ? inset_v
                : row == ACROSS - 1 ? -inset_v
                                    : 0.0f;
        v->color = white;
        pc_transform_coordinates(&place, &v->x, &v->y);
    }
}

void _pc_draw_mixed_cell(PC_GRAPHICS *g, const PC_TEXTURE *const *atlases,
                         const PC_FLEET_VEHICLE *size, const PC_POSE *pose)
{
    int zone, k;

    /* One call per atlas, at the first zone that has it. */
    for (zone = 0; zone < PC_DAMAGE_ZONES; zone++) {
        int indices[(ALONG - 1) * (ACROSS - 1) * 6];
        PC_VERTEX grid[VERTICES];
        int count = 0;

        for (k = 0; k < zone && atlases[k] != atlases[zone]; k++) {
        }
        if (k < zone) {
            continue;
        }
        for (k = 0; k < (ALONG - 1) * (ACROSS - 1); k++) {
            const int column = k % (ALONG - 1), row = k / (ALONG - 1);
            const int first = row * ALONG + column;

            if (atlases[quads[row][column]] == atlases[zone]) {
                indices[count++] = first;
                indices[count++] = first + 1;
                indices[count++] = first + ALONG + 1;
                indices[count++] = first;
                indices[count++] = first + ALONG + 1;
                indices[count++] = first + ALONG;
            }
        }
        init_grid(grid, atlases[zone], size, pose);
        pc_draw_geometry(g, atlases[zone], grid, VERTICES, indices, count);
    }
}
