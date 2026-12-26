/*
 * The filling stations' canopies (DESIGN.md): the shadow and the island under
 * the vehicles, the posts and the roof over them.
 */
#include <math.h>
#include <string.h>

#include "pc/building_view.h"
#include "pc/shape.h"

#include "drive_scene_internal.h"

/* World pixels that the pictures cover. */
#define ROOF_LENGTH 138.0f
#define ROOF_WIDTH 87.0f
#define BASE_LENGTH 108.0f
#define BASE_WIDTH 30.0f
#define SHADOW_LENGTH 180.0f
#define SHADOW_WIDTH 132.0f
#define SHADOW_AWAY 18.0f /* to the south and to the east */

#define ROOF_HEIGHT 42.0f
#define POST_HEIGHT 34.0f
#define POST_AWAY 43.0f /* from the middle of the island */
#define POST_HALF 3.0f

/* From the car's middle to the roof's edge: it fades between these. */
#define UNDER 10.0f
#define CLEAR 30.0f

/* A picture of l by w pixels about at, turned as the station. */
static void draw_picture(PC_GRAPHICS *g, const PC_TEXTURE *texture,
                         const PC_SERVICE *s, const PC_VEC2 at, float l,
                         float w, float opacity)
{
    static const int indices[6] = {0, 1, 2, 0, 2, 3};
    static const float corners[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
    const PC_COLOR white = {255, 255, 255, (uint8_t)(opacity * 255.0f + 0.5f)};
    PC_VERTEX quad[4];
    int i;

    if (texture == NULL) {
        return;
    }
    for (i = 0; i < 4; i++) {
        const float x = (corners[i][0] - 0.5f) * l;
        const float y = (corners[i][1] - 0.5f) * w;

        quad[i].x = at[0] + x * s->right[0] + y * s->front[0];
        quad[i].y = at[1] + x * s->right[1] + y * s->front[1];
        quad[i].u = corners[i][0];
        quad[i].v = corners[i][1];
        quad[i].color = white;
    }
    pc_draw_geometry(g, texture, quad, 4, indices, 6);
}

/* The middle of the station's island; false if there is none in sight. */
static bool find_island(const PC_SERVICE *s, const _PC_SCOPE *scope,
                        PC_VEC2 island)
{
    pc_get_service_place(s, PC_PUMPS_AWAY, 0.0f, island);

    return s->kind == PC_SERVICE_FUEL &&
           _pc_is_in_sight(scope, island, SHADOW_LENGTH * 0.8f);
}

void _pc_draw_pumps(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                    const _PC_SCOPE *scope)
{
    int i;

    for (i = 0; i < scene->world.service_count; i++) {
        const PC_SERVICE *s = &scene->world.services[i];
        PC_VEC2 island, shade;

        if (find_island(s, scope, island)) {
            shade[0] = island[0] + SHADOW_AWAY;
            shade[1] = island[1] + SHADOW_AWAY;
            draw_picture(g, scene->canopy.shadow, s, shade, SHADOW_LENGTH,
                         SHADOW_WIDTH, 1.0f);
            draw_picture(g, scene->canopy.base, s, island, BASE_LENGTH,
                         BASE_WIDTH, 1.0f);
        }
    }
}

/* White strips from their feet to where their tops are seen. */
static void draw_posts(PC_GRAPHICS *g, const PC_SERVICE *s, const PC_VEC2 car,
                       float opacity)
{
    const PC_COLOR color = {236, 233, 224, (uint8_t)(opacity * 255.0f + 0.5f)};
    int side;

    for (side = -1; side <= 1; side += 2) {
        PC_VEC2 foot, top;
        float x[4], y[4], across_x, across_y, length;

        pc_get_service_place(s, PC_PUMPS_AWAY, POST_AWAY * (float)side, foot);
        pc_project_point(top, foot, car, pc_get_height_scale(POST_HEIGHT));
        length = hypotf(top[0] - foot[0], top[1] - foot[1]);
        if (length < 0.5f) {
            continue; /* seen from right above */
        }
        across_x = -(top[1] - foot[1]) / length * POST_HALF;
        across_y = (top[0] - foot[0]) / length * POST_HALF;
        x[0] = foot[0] + across_x;
        y[0] = foot[1] + across_y;
        x[1] = top[0] + across_x;
        y[1] = top[1] + across_y;
        x[2] = top[0] - across_x;
        y[2] = top[1] - across_y;
        x[3] = foot[0] - across_x;
        y[3] = foot[1] - across_y;
        pc_draw_filled_polygon(g, x, y, 4, color);
    }
}

/* How far the car's middle is from under the roof. */
static float get_distance(const PC_SERVICE *s, const PC_VEC2 car)
{
    PC_VEC2 at;

    pc_get_service_offset(s, car, at);

    return hypotf(
        fmaxf(fabsf(at[0] - PC_PUMPS_AWAY) - PC_CANOPY_HALF_WIDTH, 0.0f),
        fmaxf(fabsf(at[1]) - PC_CANOPY_HALF_LENGTH, 0.0f));
}

void _pc_draw_station_roofs(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                            const PC_VEC2 car, const _PC_SCOPE *scope)
{
    const bool software = strcmp(pc_get_graphics_name(g), "software") == 0;
    const float k = pc_get_height_scale(ROOF_HEIGHT);
    int i;

    for (i = 0; scene->canopy.roof != NULL && i < scene->world.service_count;
         i++) {
        const PC_SERVICE *s = &scene->world.services[i];
        PC_VEC2 island, roof;
        float opacity;

        if (!find_island(s, scope, island)) {
            continue;
        }
        opacity = fminf(
            fmaxf((get_distance(s, car) - UNDER) / (CLEAR - UNDER), 0.0f),
            1.0f);
        opacity = _PC_FADED + (1.0f - _PC_FADED) * opacity;
        if (software) { /* it tints slowly: one of two pictures */
            opacity = opacity < 0.7f ? _PC_FADED : 1.0f;
        }
        draw_posts(g, s, car, opacity);
        pc_project_point(roof, island, car, k);
        if (software) {
            draw_picture(g, opacity < 1.0f ? scene->canopy.faded
                                           : scene->canopy.roof,
                         s, roof, ROOF_LENGTH * k, ROOF_WIDTH * k, 1.0f);
        } else {
            draw_picture(g, scene->canopy.roof, s, roof, ROOF_LENGTH * k,
                         ROOF_WIDTH * k, opacity);
        }
    }
}
