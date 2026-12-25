/* The buildings over the ground: walls with windows, then the raised roof. */
#include <math.h>

#include "pc/building_view.h"
#include "pc/shape.h"

#include "drive_scene_internal.h"

#define BAY 26.0f /* world pixels of wall per window */

/* A point of a wall: along it from 0 to 1, height above the ground. */
static void wall_point(const PC_VEC2 from, const PC_VEC2 to, float along,
                       float height, const PC_VEC2 center, float *x, float *y)
{
    const PC_VEC2 ground = {from[0] + (to[0] - from[0]) * along,
                            from[1] + (to[1] - from[1]) * along};
    PC_VEC2 out;

    pc_project_point(out, ground, center, pc_get_height_scale(height));
    *x = out[0];
    *y = out[1];
}

static void wall_quad(PC_GRAPHICS *g, const PC_VEC2 from, const PC_VEC2 to,
                      const PC_VEC2 center, float left, float right,
                      float low, float high, PC_COLOR color)
{
    float x[4], y[4];

    wall_point(from, to, left, low, center, &x[0], &y[0]);
    wall_point(from, to, right, low, center, &x[1], &y[1]);
    wall_point(from, to, right, high, center, &x[2], &y[2]);
    wall_point(from, to, left, high, center, &x[3], &y[3]);
    pc_draw_filled_polygon(g, x, y, 4, color);
}

static void draw_wall(PC_GRAPHICS *g, const PC_BUILDING *b, PC_WALL_SIDE side,
                      int floors, const PC_VEC2 center)
{
    static const PC_COLOR walls[PC_BUILDING_KINDS] = {
        [PC_BUILDING_PLAIN] = {168, 156, 138, 255},
        [PC_BUILDING_HOME] = {206, 170, 122, 255},
        [PC_BUILDING_SHOP] = {188, 112, 84, 255},
        [PC_BUILDING_OFFICE] = {126, 140, 160, 255},
        [PC_BUILDING_WAREHOUSE] = {140, 146, 150, 255},
        [PC_BUILDING_CLOCK] = {190, 160, 112, 255},
        [PC_BUILDING_MARKET] = {164, 84, 66, 255},
    };
    static const PC_COLOR glass = {44, 66, 98, 255};
    /* The sun is in the north west. */
    static const float light[PC_WALL_SIDES] = {1.0f, 0.62f, 0.52f, 0.86f};
    PC_COLOR color = walls[b->kind];
    PC_VEC2 from, to;
    int bays, floor, i;

    color.r = (uint8_t)(color.r * light[side]);
    color.g = (uint8_t)(color.g * light[side]);
    color.b = (uint8_t)(color.b * light[side]);
    pc_get_wall_ends(b, side, from, to);
    wall_quad(g, from, to, center, 0.0f, 1.0f, 0.0f, floors * PC_FLOOR_HEIGHT,
              color);
    bays = (int)(hypotf(to[0] - from[0], to[1] - from[1]) / BAY);
    for (floor = 0; floor < floors; floor++) {
        const float base = floor * PC_FLOOR_HEIGHT;

        for (i = 0; i < bays; i++) {
            wall_quad(g, from, to, center, (i + 0.25f) / bays,
                      (i + 0.75f) / bays, base + 0.3f * PC_FLOOR_HEIGHT,
                      base + 0.75f * PC_FLOOR_HEIGHT, glass);
        }
    }
}

/* True if the footprint or the roof may be within radius of (cx, cy). */
static bool is_in_view(const PC_BUILDING *b, const PC_VEC2 center, float cx,
                       float cy, float radius)
{
    const float k = pc_get_height_scale(b->floors * PC_FLOOR_HEIGHT);
    const PC_VEC2 near = {b->left, b->top};
    const PC_VEC2 far = {b->left + b->width, b->top + b->height};
    PC_VEC2 roof_near, roof_far;

    pc_project_point(roof_near, near, center, k);
    pc_project_point(roof_far, far, center, k);
    return cx + radius > fminf(near[0], roof_near[0]) &&
           cx - radius < fmaxf(far[0], roof_far[0]) &&
           cy + radius > fminf(near[1], roof_near[1]) &&
           cy - radius < fmaxf(far[1], roof_far[1]);
}

void _pc_draw_buildings(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                        const PC_VEC2 center, float cx, float cy, float radius,
                        float scale)
{
    const PC_LEVEL *level = &scene->level;
    /* Roofs lean away from center: if one shows, its walls lead back to it. */
    const PC_VEC2 low = {fminf(cx - radius, center[0]),
                         fminf(cy - radius, center[1])};
    const PC_VEC2 high = {fmaxf(cx + radius, center[0]),
                          fmaxf(cy + radius, center[1])};
    uint16_t found[PC_MAX_CELL_ITEMS];
    const int near =
        pc_find_in_cells(&scene->world.building_cells, low, high, found);
    int which[PC_MAX_BUILDINGS], order[PC_MAX_BUILDINGS];
    int count = 0, i, side;

    for (i = 0; i < near; i++) {
        if (is_in_view(&level->buildings[found[i]], center, cx, cy, radius)) {
            which[count++] = found[i];
        }
    }
    if (count == 0) {
        return;
    }
    pc_sort_buildings(level->buildings, which, count, center, order);
    for (i = 0; i < count; i++) {
        const PC_BUILDING *b = &level->buildings[order[i]];

        for (side = 0; side < PC_WALL_SIDES; side++) {
            if (pc_is_wall_visible(b, (PC_WALL_SIDE)side, center)) {
                draw_wall(g, b, (PC_WALL_SIDE)side, b->floors, center);
            }
        }
        /* The roof is the part of the ground's picture under it, raised. */
        _pc_draw_raised_ground(
            g, scene, b, center,
            pc_get_height_scale(b->floors * PC_FLOOR_HEIGHT), scale);
    }
}
