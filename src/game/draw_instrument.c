/*
 * The instrument in the corner: the map turning with the camera, the speed,
 * the fuel, the health and what is damaged. A plain stand-in for its art; its
 * numbers, for a 640 x 480 window, are all here.
 */
#include <math.h>
#include <stdio.h>

#include "pc/shape.h"

#include "drive_scene_internal.h"

#define DEG_TO_RAD (3.14159265358979323846f / 180.0f)
#define MARGIN 10.0f
#define RADIUS 56.0f       /* of the map's disc */
#define SEEN 1200.0f       /* world pixels from its middle to its rim */
#define SIDES 32
#define BAR_WIDTH 8.0f
#define GAP 5.0f

static const PC_COLOR rim = {58, 60, 66, 255}, dark = {24, 26, 30, 230},
                      white = {240, 240, 232, 255}, red = {214, 64, 52, 255},
                      amber = {232, 176, 56, 255}, good = {108, 190, 96, 255};

static void draw_box(PC_GRAPHICS *g, float x, float y, float w, float h,
                     PC_COLOR color)
{
    const float xs[4] = {x, x + w, x + w, x}, ys[4] = {y, y, y + h, y + h};

    pc_draw_filled_polygon(g, xs, ys, 4, color);
}

static void draw_disc(PC_GRAPHICS *g, float x, float y, float radius,
                      PC_COLOR color)
{
    float xs[SIDES], ys[SIDES];
    int i;

    for (i = 0; i < SIDES; i++) {
        xs[i] = x + radius * cosf(i * 360.0f / SIDES * DEG_TO_RAD);
        ys[i] = y + radius * sinf(i * 360.0f / SIDES * DEG_TO_RAD);
    }
    pc_draw_filled_polygon(g, xs, ys, SIDES, color);
}

/* angle turns the world into the screen, as the camera's. */
static void draw_map(PC_GRAPHICS *g, const PC_TEXTURE *map, float x, float y,
                     float radius, const float at[2], float angle)
{
    const float side = 2.0f * _PC_MINIMAP_REACH;
    const float c = cosf(angle * DEG_TO_RAD), s = sinf(angle * DEG_TO_RAD);
    PC_VERTEX v[SIDES + 1];
    int indices[SIDES * 3];
    int i;

    for (i = 0; i <= SIDES; i++) {
        const float turn = i * 360.0f / SIDES * DEG_TO_RAD;
        const float dx = i == SIDES ? 0.0f : cosf(turn);
        const float dy = i == SIDES ? 0.0f : sinf(turn);

        v[i].x = x + radius * dx;
        v[i].y = y + radius * dy;
        v[i].u = (at[0] + SEEN * (c * dx + s * dy) + _PC_MINIMAP_REACH) / side;
        v[i].v = (at[1] + SEEN * (c * dy - s * dx) + _PC_MINIMAP_REACH) / side;
        v[i].color = (PC_COLOR){255, 255, 255, 255};
    }
    for (i = 0; i < SIDES; i++) {
        indices[3 * i] = SIDES;
        indices[3 * i + 1] = i;
        indices[3 * i + 2] = (i + 1) % SIDES;
    }
    pc_draw_geometry(g, map, v, SIDES + 1, indices, SIDES * 3);
}

/* A triangle pointing along angle, as degrees on the screen. */
static void draw_arrow(PC_GRAPHICS *g, float x, float y, float angle,
                       float size, PC_COLOR color)
{
    const float c = cosf(angle * DEG_TO_RAD), s = sinf(angle * DEG_TO_RAD);
    const float xs[3] = {x + c * size, x - c * size * 0.7f - s * size * 0.7f,
                         x - c * size * 0.7f + s * size * 0.7f};
    const float ys[3] = {y + s * size, y - s * size * 0.7f + c * size * 0.7f,
                         y - s * size * 0.7f - c * size * 0.7f};

    pc_draw_filled_polygon(g, xs, ys, 3, color);
}

static PC_COLOR get_wear(float damage)
{
    return damage >= PC_WRECKED_FROM ? red
           : damage >= PC_DENTED_FROM ? amber
                                      : good;
}

static void draw_bar(PC_GRAPHICS *g, float x, float y, float height,
                     float width, float level, PC_COLOR color)
{
    draw_box(g, x, y, width, height, dark);
    draw_box(g, x, y + height * (1.0f - level), width, height * level, color);
}

void _pc_draw_instrument(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                         const float at[2], float heading, float angle)
{
    const PC_WORLD *w = &scene->world;
    const float *zones = w->car_damage.zones;
    float scale, r, x, y, left, top, bar;
    int width, height, size;
    char text[16];

    pc_get_graphics_size(g, &width, &height);
    scale = fminf(width / 640.0f, height / 480.0f);
    r = RADIUS * scale;
    x = width - (MARGIN * scale) - r - 3.0f * scale;
    y = height - (MARGIN * scale) - r - 3.0f * scale;
    bar = BAR_WIDTH * scale;

    draw_disc(g, x, y, r + 3.0f * scale, rim);
    draw_map(g, scene->minimap, x, y, r, at, angle);
    draw_arrow(g, x, y, heading + angle, 6.0f * scale, red);
    draw_arrow(g, x + (r - 2.0f * scale) * sinf(angle * DEG_TO_RAD),
               y - (r - 2.0f * scale) * cosf(angle * DEG_TO_RAD),
               angle - 90.0f, 6.0f * scale, white); /* north */

    /* Left of the map: fuel and health, then the car's zones and engine. */
    top = y - r;
    left = x - r - 3.0f * scale - 2.0f * (bar + GAP * scale);
    draw_bar(g, left, top, 2.0f * r, bar, w->fuel, amber);
    draw_bar(g, left + bar + GAP * scale, top, 2.0f * r, bar,
             pc_get_player_health(w), good);
    left -= 34.0f * scale;
    draw_box(g, left - 2.0f * scale, y - 6.0f * scale, 30.0f * scale,
             r + 6.0f * scale, dark);
    draw_box(g, left + 7.0f * scale, y - 2.0f * scale, 12.0f * scale,
             9.0f * scale, get_wear(zones[PC_ZONE_FRONT]));
    draw_box(g, left + 1.0f * scale, y + 9.0f * scale, 5.0f * scale,
             24.0f * scale, get_wear(zones[PC_ZONE_LEFT]));
    draw_box(g, left + 20.0f * scale, y + 9.0f * scale, 5.0f * scale,
             24.0f * scale, get_wear(zones[PC_ZONE_RIGHT]));
    draw_box(g, left + 7.0f * scale, y + 35.0f * scale, 12.0f * scale,
             9.0f * scale, get_wear(zones[PC_ZONE_REAR]));
    draw_box(g, left + 9.0f * scale, y + 14.0f * scale, 8.0f * scale,
             12.0f * scale, get_wear(w->car_damage.engine));

    snprintf(text, sizeof(text), "%3.0f", pc_get_player_speed(w));
    size = scale < 1.5f ? 2 : (int)(2.0f * scale);
    left -= 8.0f * 3 * size + 8.0f * scale;
    draw_box(g, left - 3.0f * scale, y + r - 30.0f * scale,
             8.0f * 3 * size + 6.0f * scale, 30.0f * scale, dark);
    pc_draw_debug_text(g, (int)left, (int)(y + r - 28.0f * scale), size, text,
                       white);
    pc_draw_debug_text(g, (int)left, (int)(y + r - 10.0f * scale), 1, "km/h",
                       white);
}
