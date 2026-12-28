/*
 * Vehicles' pictures by heading: 8 x 8 atlases, row by row, of the body and of
 * its shadow on the ground. Frame i is the vehicle facing right, lit as when
 * it heads i steps clockwise of east. Reduced copies stand in for mipmaps.
 */
#include <limits.h>
#include <math.h>
#include <string.h>

#include "drive_scene_internal.h"

/*
 * Past this on screen the CPU renderer draws nothing from the full atlas: its
 * arithmetic overflows. The next copy is used instead.
 */
#define MAX_SHARP 700.0f

/*
 * The smallest copy whose cells are not smaller than the vehicle on screen,
 * among those at most max_width texels wide.
 */
static const PC_TEXTURE *choose_level(PC_TEXTURE *const *levels,
                                      float on_screen, int max_width)
{
    int i = PC_CAR_LEVELS - 1;

    while (i > 0 && pc_get_texture_width(levels[i - 1]) <= max_width &&
           (float)pc_get_texture_width(levels[i]) / _PC_ATLAS_COLUMNS <
               on_screen) {
        i--;
    }
    return levels[i];
}

void _pc_draw_heading_cell(PC_GRAPHICS *g, const PC_TEXTURE *atlas,
                           float width, float height, const PC_POSE *pose)
{
    const int frame = pc_get_heading_frame(pose->angle);
    const float u = 0.5f / (float)pc_get_texture_width(atlas);
    const float v = 0.5f / (float)pc_get_texture_height(atlas);
    const PC_SPRITE sprite = {atlas, width, height};

    /* Half a texel in, so that filtering stays inside the cell. */
    pc_draw_sprite_part(
        g, &sprite, pose->position[0], pose->position[1],
        pose->angle * 3.14159265358979323846f / 180.0f,
        (float)(frame % _PC_ATLAS_COLUMNS) / _PC_ATLAS_COLUMNS + u,
        (float)(frame / _PC_ATLAS_COLUMNS) / _PC_ATLAS_COLUMNS + v,
        (float)(frame % _PC_ATLAS_COLUMNS + 1) / _PC_ATLAS_COLUMNS - u,
        (float)(frame / _PC_ATLAS_COLUMNS + 1) / _PC_ATLAS_COLUMNS - v);
}

/*
 * A cell drawn as strips across, from the tail to the nose, each corner with
 * its cut's colour.
 */
static void draw_strips(PC_GRAPHICS *g, const PC_TEXTURE *atlas, float width,
                        float height, const PC_POSE *pose,
                        const PC_SINK_CUT *cuts, int count)
{
    const int frame = pc_get_heading_frame(pose->angle);
    const float angle = pose->angle * 3.14159265358979323846f / 180.0f;
    const float c = cosf(angle), s = sinf(angle);
    const float inset_u = 0.5f / (float)pc_get_texture_width(atlas);
    const float inset_v = 0.5f / (float)pc_get_texture_height(atlas);
    const float cell = 1.0f / _PC_ATLAS_COLUMNS;
    const float left = (float)(frame % _PC_ATLAS_COLUMNS) * cell;
    const float top = (float)(frame / _PC_ATLAS_COLUMNS) * cell;
    static const int indices[6] = {0, 1, 2, 0, 2, 3};
    int i, k;

    for (i = 0; i + 1 < count; i++) {
        PC_VERTEX v[4];

        for (k = 0; k < 4; k++) {
            const PC_SINK_CUT *cut = &cuts[i + (k == 1 || k == 2)];
            const float side = k >= 2 ? 0.5f : -0.5f;
            const float x = cut->x * width;
            const float y = side * height * cut->width;

            v[k].x = pose->position[0] + c * x - s * y;
            v[k].y = pose->position[1] + s * x + c * y;
            v[k].u = left + fminf(fmaxf((cut->along + 0.5f) * cell, inset_u),
                                  cell - inset_u);
            v[k].v = top + (k >= 2 ? cell - inset_v : inset_v);
            v[k].color = (PC_COLOR){(uint8_t)(cut->red * 255.0f),
                                    (uint8_t)(cut->green * 255.0f),
                                    (uint8_t)(cut->blue * 255.0f),
                                    (uint8_t)(cut->alpha * 255.0f)};
        }
        pc_draw_geometry(g, atlas, v, 4, indices, 6);
    }
}

/* A kind without a picture of its own looks like the player's. */
static PC_FLEET_KIND get_drawn_kind(const PC_DRIVE_SCENE *scene,
                                    PC_FLEET_KIND kind)
{
    return scene->fleet[kind].levels[PC_INTACT][0] != NULL ? kind
                                                           : PC_PLAYER_KIND;
}

void _pc_draw_vehicle_shadow(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                             PC_FLEET_KIND kind, const PC_POSE *pose)
{
    const PC_VEHICLE_ART *art = &scene->fleet[get_drawn_kind(scene, kind)];

    if (art->shadow != NULL) {
        _pc_draw_heading_cell(g, art->shadow, art->shadow_width,
                              art->shadow_height, pose);
    }
}

void _pc_draw_faded_shadow(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                           PC_FLEET_KIND kind, const PC_POSE *pose,
                           float alpha)
{
    const PC_VEHICLE_ART *art = &scene->fleet[get_drawn_kind(scene, kind)];
    const PC_SINK_CUT whole[2] = {
        {-0.5f, -0.5f, 1.0f, 1.0f, 1.0f, 1.0f, alpha},
        {0.5f, 0.5f, 1.0f, 1.0f, 1.0f, 1.0f, alpha}};

    if (art->shadow != NULL && alpha > 0.0f) {
        draw_strips(g, art->shadow, art->shadow_width, art->shadow_height,
                    pose, whole, 2);
    }
}

/* A look without a picture is drawn as the next milder one. */
static PC_DAMAGE_LOOK get_shown_look(const PC_VEHICLE_ART *art,
                                     const PC_DAMAGE *damage, int zone)
{
    PC_DAMAGE_LOOK look = damage != NULL
                              ? pc_get_zone_look(damage, (PC_DAMAGE_ZONE)zone)
                              : PC_INTACT;

    while (look > PC_INTACT && art->levels[look][0] == NULL) {
        look--;
    }
    return look;
}

/* Every zone's picture, all at the same size so that they match at the cuts. */
static void draw_mixed(PC_GRAPHICS *g, const PC_VEHICLE_ART *art,
                       const PC_FLEET_VEHICLE *size,
                       const PC_DAMAGE_LOOK *looks, const PC_POSE *pose,
                       float zoom)
{
    const PC_TEXTURE *atlases[PC_DAMAGE_ZONES];
    int max_width = INT_MAX;
    int i;

    for (i = 0; i < PC_DAMAGE_ZONES; i++) {
        const int width = pc_get_texture_width(art->levels[looks[i]][0]);

        max_width = width < max_width ? width : max_width;
    }
    for (i = 0; i < PC_DAMAGE_ZONES; i++) {
        atlases[i] = choose_level(art->levels[looks[i]],
                                  size->cell_width * zoom, max_width);
    }
    _pc_draw_mixed_cell(g, atlases, size, pose);
}

void _pc_draw_vehicle(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                      PC_FLEET_KIND kind, int paint, const PC_DAMAGE *damage,
                      const PC_POSE *pose, float zoom)
{
    const PC_FLEET_KIND drawn = get_drawn_kind(scene, kind);
    const bool painted =
        paint > 0 && drawn == kind &&
        scene->paints[kind][paint - 1].levels[PC_INTACT][0] != NULL;
    const PC_VEHICLE_ART *art =
        painted ? &scene->paints[kind][paint - 1] : &scene->fleet[drawn];
    const PC_FLEET_VEHICLE *size = &pc_fleet[drawn];
    PC_DAMAGE_LOOK looks[PC_DAMAGE_ZONES], worst = PC_INTACT;
    PC_TEXTURE *const *levels;
    const float on_screen = size->cell_width * zoom;
    bool mixed = false;
    int i;

    if (art->levels[PC_INTACT][0] == NULL) {
        pc_draw_sprite(g, &scene->car_sprite, pose->position[0],
                       pose->position[1],
                       pose->angle * 3.14159265358979323846f / 180.0f);
        return;
    }
    for (i = 0; i < PC_DAMAGE_ZONES; i++) {
        looks[i] = get_shown_look(art, damage, i);
        worst = looks[i] > worst ? looks[i] : worst;
        mixed = mixed || looks[i] != looks[0];
    }
    /* Six pieces are too slow for the CPU: there the worst look covers all. */
    if (mixed && strcmp(pc_get_graphics_name(g), "software") != 0) {
        draw_mixed(g, art, size, looks, pose, zoom);
        return;
    }
    levels = art->levels[worst];
    _pc_draw_heading_cell(g,
                          choose_level(levels, on_screen,
                                       on_screen > MAX_SHARP
                                           ? pc_get_texture_width(levels[1])
                                           : INT_MAX),
                          size->cell_width, size->cell_height, pose);
}

void _pc_draw_sinking_vehicle(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                              PC_FLEET_KIND kind, int paint,
                              const PC_DAMAGE *damage, const PC_POSE *pose,
                              float zoom, float p)
{
    const PC_FLEET_KIND drawn = get_drawn_kind(scene, kind);
    const bool painted =
        paint > 0 && drawn == kind &&
        scene->paints[kind][paint - 1].levels[PC_INTACT][0] != NULL;
    const PC_VEHICLE_ART *art =
        painted ? &scene->paints[kind][paint - 1] : &scene->fleet[drawn];
    const PC_FLEET_VEHICLE *size = &pc_fleet[drawn];
    PC_DAMAGE_LOOK worst = PC_INTACT;
    PC_SINK_CUT cuts[PC_SINK_CUTS];
    int i;

    if (art->levels[PC_INTACT][0] == NULL || p >= PC_SINK_GONE) {
        return;
    }
    for (i = 0; i < PC_DAMAGE_ZONES; i++) {
        const PC_DAMAGE_LOOK look = get_shown_look(art, damage, i);

        worst = look > worst ? look : worst;
    }
    for (i = 0; i < PC_SINK_CUTS; i++) {
        pc_get_sink_cut(p, i, &cuts[i]);
    }
    draw_strips(g,
                choose_level(art->levels[worst], size->cell_width * zoom,
                             size->cell_width * zoom > MAX_SHARP
                                 ? pc_get_texture_width(art->levels[worst][1])
                                 : INT_MAX),
                size->cell_width, size->cell_height, pose, cuts, PC_SINK_CUTS);
}
