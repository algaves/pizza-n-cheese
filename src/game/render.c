#include "pc/render.h"

#include <math.h>

#include <allegro5/allegro.h>
#include <allegro5/allegro_primitives.h>

#include "pc/world.h"

#define CAR_SCALE (1.0f / 24.0f)
#define GRID_STEP 80.0f
#define DEG_TO_RAD (ALLEGRO_PI / 180.0)

static float mix(float from, float to, float alpha)
{
    return from + (to - from) * alpha;
}

/*
 * A triangle fan fills any convex polygon whatever its winding;
 * al_draw_filled_polygon draws nothing for the order used here.
 */
static void draw_polygon(const PC_POLYGON *previous,
                         const PC_POLYGON *current, float alpha,
                         ALLEGRO_COLOR color)
{
    float x[PC_MAX_VERTICES];
    float y[PC_MAX_VERTICES];
    int i;

    for (i = 0; i < current->count; i++) {
        x[i] = mix(previous->x[i], current->x[i], alpha);
        y[i] = mix(previous->y[i], current->y[i], alpha);
    }

    for (i = 1; i + 1 < current->count; i++) {
        al_draw_filled_triangle(x[0], y[0], x[i], y[i], x[i + 1], y[i + 1],
                                color);
    }
}

/* The terrain tiles within radius of (cx, cy); asphalt is the background. */
static void draw_terrain(const PC_WORLD *w, float cx, float cy, float radius)
{
    static const unsigned char colors[PC_TERRAIN_COUNT][3] = {
        {150, 150, 150}, /* ASPHALT */
        {168, 125, 80},  /* DIRT */
        {190, 180, 160}, /* GRAVEL */
        {105, 170, 80},  /* GRASS */
        {235, 210, 130}, /* SAND */
        {100, 75, 55},   /* MUD */
        {80, 140, 215},  /* WATER */
        {205, 240, 250}, /* ICE */
    };
    const PC_TERRAIN_MAP map = pc_get_world_map(w);
    const float size = map.tile_size;
    int left = (int)floorf((cx - radius - map.origin_x) / size);
    int top = (int)floorf((cy - radius - map.origin_y) / size);
    int right = (int)floorf((cx + radius - map.origin_x) / size);
    int bottom = (int)floorf((cy + radius - map.origin_y) / size);
    int column, row;

    al_clear_to_color(al_map_rgb(colors[0][0], colors[0][1], colors[0][2]));

    left = left > 0 ? left : 0;
    top = top > 0 ? top : 0;
    right = right < map.columns - 1 ? right : map.columns - 1;
    bottom = bottom < map.rows - 1 ? bottom : map.rows - 1;

    for (row = top; row <= bottom; row++) {
        for (column = left; column <= right; column++) {
            const unsigned char *c = colors[map.tiles[row * map.columns +
                                                      column]];
            const float x = map.origin_x + column * size;
            const float y = map.origin_y + row * size;

            if (c != colors[PC_TERRAIN_ASPHALT]) {
                al_draw_filled_rectangle(x, y, x + size, y + size,
                                         al_map_rgb(c[0], c[1], c[2]));
            }
        }
    }
}

/* Ground grid around (cx, cy), so that the camera's motion can be seen. */
static void draw_grid(float cx, float cy, float radius)
{
    const ALLEGRO_COLOR color = al_map_rgba(0, 0, 0, 30);
    const float left = floorf((cx - radius) / GRID_STEP) * GRID_STEP;
    const float top = floorf((cy - radius) / GRID_STEP) * GRID_STEP;
    const int lines = (int)(2.0f * radius / GRID_STEP) + 2;
    int i;

    for (i = 0; i < lines; i++) {
        const float x = left + i * GRID_STEP;
        const float y = top + i * GRID_STEP;

        al_draw_line(x, cy - radius, x, cy + radius, color, 1.0f);
        al_draw_line(cx - radius, y, cx + radius, y, color, 1.0f);
    }
}

static ALLEGRO_COLOR body_color(int body)
{
    if (body == PC_WORLD_WALL) {
        return al_map_rgb(200, 40, 40);
    }
    if (body == PC_WORLD_CRATE) {
        return al_map_rgb(225, 150, 50);
    }
    if (body == PC_WORLD_HEAVY_CRATE) {
        return al_map_rgb(40, 50, 160);
    }
    if (body == PC_WORLD_BOULDER) {
        return al_map_rgb(55, 55, 55);
    }
    return al_map_rgb(255, 90, 0); /* cones */
}

void pc_draw_world(const PC_WORLD *previous, const PC_WORLD *current,
                   float alpha,
                  ALLEGRO_BITMAP *car_image, int screen_width,
                  int screen_height)
{
    const float width = (float)al_get_bitmap_width(car_image);
    const float height = (float)al_get_bitmap_height(car_image);
    const double angle = previous->car.chassis.angle +
                         (current->car.chassis.angle -
                          previous->car.chassis.angle) * alpha;
    const PC_CAMERA *from = &previous->view;
    const PC_CAMERA *to = &current->view;
    const float cx = mix(from->position[0], to->position[0], alpha);
    const float cy = mix(from->position[1], to->position[1], alpha);
    const float zoom = mix(from->zoom, to->zoom, alpha);
    /* Half the screen diagonal covers every rotation. */
    const float radius =
        hypotf((float)screen_width, (float)screen_height) / 2.0f / zoom;
    ALLEGRO_TRANSFORM view, identity;
    int i;

    al_identity_transform(&view);
    al_translate_transform(&view, -cx, -cy);
    al_rotate_transform(&view,
                        (float)(mix(from->angle, to->angle, alpha) *
                                DEG_TO_RAD));
    al_scale_transform(&view, zoom, zoom);
    al_translate_transform(&view, screen_width / 2.0f, screen_height / 2.0f);

    al_use_transform(&view);

    draw_terrain(current, cx, cy, radius);
    draw_grid(cx, cy, radius);
    for (i = 0; i < PC_WORLD_BODY_COUNT; i++) {
        draw_polygon(&previous->bodies[i].shape, &current->bodies[i].shape,
                     alpha, body_color(i));
    }
    draw_polygon(&previous->car.collider, &current->car.collider, alpha,
                 al_map_rgb(0, 255, 0));
    draw_polygon(&previous->sensor, &current->sensor, alpha,
                 current->sensor_hit ? al_map_rgb(0, 255, 255)
                                     : al_map_rgb(255, 0, 255));

    al_draw_scaled_rotated_bitmap(
        car_image, width / 2, height / 2,
        mix(previous->car.collider.center[0], current->car.collider.center[0],
            alpha),
        mix(previous->car.collider.center[1], current->car.collider.center[1],
            alpha),
        CAR_SCALE, CAR_SCALE, (float)(-angle * DEG_TO_RAD), 0);

    al_identity_transform(&identity);
    al_use_transform(&identity);
}
