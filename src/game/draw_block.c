/* A building without pictures: walls with windows, then the raised roof. */
#include <math.h>

#include "pc/building_view.h"
#include "pc/shape.h"

#include "draw_building_internal.h"

#define DEG_TO_RAD 0.017453293f
#define BAY 26.0f /* world pixels of wall per window */

/* From where it is in the building as if not turned, to where it is. */
static void turn_point(const PC_BUILDING *b, float *x, float *y)
{
    PC_TRANSFORM turn;

    if (b->angle != 0.0f) {
        const float middle_x = b->left + b->width / 2.0f;
        const float middle_y = b->top + b->height / 2.0f;

        pc_identity_transform(&turn);
        pc_translate_transform(&turn, -middle_x, -middle_y);
        pc_rotate_transform(&turn, b->angle * DEG_TO_RAD);
        pc_translate_transform(&turn, middle_x, middle_y);
        pc_transform_coordinates(&turn, x, y);
    }
}

/* A point of a wall: along it from 0 to 1, height above the ground. */
static void wall_point(const PC_BUILDING *b, const PC_VEC2 from,
                       const PC_VEC2 to, float along, float height,
                       const PC_VEC2 center, float *x, float *y)
{
    const PC_VEC2 ground = {from[0] + (to[0] - from[0]) * along,
                            from[1] + (to[1] - from[1]) * along};
    PC_VEC2 out;

    pc_project_point(out, ground, center, pc_get_height_scale(height));
    *x = out[0];
    *y = out[1];
    turn_point(b, x, y);
}

static void wall_quad(PC_GRAPHICS *g, const PC_BUILDING *b, const PC_VEC2 from,
                      const PC_VEC2 to, const PC_VEC2 center, float left, float right,
                      float low, float high, PC_COLOR color)
{
    float x[4], y[4];

    wall_point(b, from, to, left, low, center, &x[0], &y[0]);
    wall_point(b, from, to, right, low, center, &x[1], &y[1]);
    wall_point(b, from, to, right, high, center, &x[2], &y[2]);
    wall_point(b, from, to, left, high, center, &x[3], &y[3]);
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
    wall_quad(g, b, from, to, center, 0.0f, 1.0f, 0.0f, floors * PC_FLOOR_HEIGHT,
              color);
    bays = (int)(hypotf(to[0] - from[0], to[1] - from[1]) / BAY);
    for (floor = 0; floor < floors; floor++) {
        const float base = floor * PC_FLOOR_HEIGHT;

        for (i = 0; i < bays; i++) {
            wall_quad(g, b, from, to, center, (i + 0.25f) / bays,
                      (i + 0.75f) / bays, base + 0.3f * PC_FLOOR_HEIGHT,
                      base + 0.75f * PC_FLOOR_HEIGHT, glass);
        }
    }
}

/* One colour, as its picture is not in the ground's. */
static void draw_flat_roof(PC_GRAPHICS *g, const PC_BUILDING *b,
                           const PC_VEC2 center, float k)
{
    static const PC_COLOR color = {150, 146, 138, 255};
    PC_VEC2 from, to;
    float x[4], y[4];
    int i;

    for (i = 0; i < 4; i++) {
        pc_get_wall_ends(b, i < 2 ? PC_WALL_NORTH : PC_WALL_SOUTH, from, to);
        pc_project_point(from, i == 0 || i == 3 ? from : to, center, k);
        x[i] = from[0];
        y[i] = from[1];
        turn_point(b, &x[i], &y[i]);
    }
    pc_draw_filled_polygon(g, x, y, 4, color);
}

void _pc_draw_block(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                    const PC_BUILDING *b, const PC_VEC2 center, float scale)
{
    const float k = pc_get_height_scale(b->floors * PC_FLOOR_HEIGHT);
    PC_BUILDING back = *b;
    PC_VEC2 eye = {center[0], center[1]};
    int side;

    back.angle = -b->angle;
    turn_point(&back, &eye[0], &eye[1]);
    for (side = 0; side < PC_WALL_SIDES; side++) {
        if (pc_is_wall_visible(b, (PC_WALL_SIDE)side, eye)) {
            draw_wall(g, b, (PC_WALL_SIDE)side, b->floors, eye);
        }
    }
    if (b->look != NULL) {
        draw_flat_roof(g, b, eye, k);
    } else {
        /* The roof is the part of the ground's picture under it, raised. */
        _pc_draw_raised_ground(g, scene, b, eye, k, scale);
    }
}
