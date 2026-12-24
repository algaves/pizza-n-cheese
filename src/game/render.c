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

/* Ground grid around (cx, cy), so that the camera's motion can be seen. */
static void draw_grid(float cx, float cy, float radius)
{
    const ALLEGRO_COLOR color = al_map_rgb(220, 220, 220);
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
    ALLEGRO_TRANSFORM view, identity;

    al_identity_transform(&view);
    al_translate_transform(&view, -cx, -cy);
    al_rotate_transform(&view,
                        (float)(mix(from->angle, to->angle, alpha) *
                                DEG_TO_RAD));
    al_scale_transform(&view, zoom, zoom);
    al_translate_transform(&view, screen_width / 2.0f, screen_height / 2.0f);

    al_clear_to_color(al_map_rgb(255, 255, 255));
    al_use_transform(&view);

    /* Half the screen diagonal covers every rotation. */
    draw_grid(cx, cy,
              hypotf((float)screen_width, (float)screen_height) / 2.0f / zoom);
    draw_polygon(&previous->car.collider, &current->car.collider, alpha,
                 al_map_rgb(0, 255, 0));
    draw_polygon(&previous->obstacle, &current->obstacle, alpha,
                 al_map_rgb(0, 0, 255));
    draw_polygon(&previous->wall, &current->wall, alpha,
                 al_map_rgb(255, 0, 0));
    draw_polygon(&previous->sensor, &current->sensor, alpha,
                 current->sensor_hit ? al_map_rgb(0, 255, 255)
                                     : al_map_rgb(255, 0, 255));

    al_draw_scaled_rotated_bitmap(
        car_image, width / 2, height / 2,
        mix(previous->sprite_position[0], current->sprite_position[0], alpha),
        mix(previous->sprite_position[1], current->sprite_position[1], alpha),
        CAR_SCALE, CAR_SCALE, (float)(-angle * DEG_TO_RAD), 0);

    al_identity_transform(&identity);
    al_use_transform(&identity);
}
