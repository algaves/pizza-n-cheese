/*
 * What stands on the curbs: the traffic lights with their lit lamps, the
 * street lamps, and the shadows they cast.
 */
#include <math.h>
#include <string.h>

#include "drive_scene_internal.h"

#define FRAMES 4 /* headings along each side of the pictures */
#define LENSES 3
#define SHADOW_SIDE 120.0f
#define CPU_LAMPS 12 /* where a level puts its own, there may be many */

/*
 * World pixels, along the traffic's way and to its left (see DESIGN.md): a
 * cell's size, and its middle from the foot, which is its shadow's too.
 */
typedef struct POST {
    float width, height, along, left;
} POST;

static const POST signal_post = {39.0f, 39.0f, 14.5f, 14.5f};
static const POST lamp_posts[2] = {{27.0f, 30.0f, 8.25f, 9.0f},
                                   {27.0f, 48.0f, 8.25f, 0.0f}};
static const POST lens = {39.0f, 39.0f, 14.5f, 14.5f};

/* One cell of a grid, turned to the way. Nothing without its picture. */
static void draw_cell(PC_GRAPHICS *g, const PC_TEXTURE *atlas,
                      const POST *place, const PC_VEC2 foot, float degrees,
                      int column, int columns, int row, int rows)
{
    const float angle = degrees * 3.14159265358979323846f / 180.0f;
    const float c = cosf(angle), s = sinf(angle);
    const PC_SPRITE cell = {atlas, place->width, place->height};
    float u, v;

    if (atlas == NULL) {
        return;
    }
    /* Half a texel, not to show the next cells. */
    u = 0.5f / (float)pc_get_texture_width(atlas);
    v = 0.5f / (float)pc_get_texture_height(atlas);
    pc_draw_sprite_part(g, &cell,
                        foot[0] + c * place->along + s * place->left,
                        foot[1] + s * place->along - c * place->left, angle,
                        (float)column / (float)columns + u,
                        (float)row / (float)rows + v,
                        (float)(column + 1) / (float)columns - u,
                        (float)(row + 1) / (float)rows - v);
}

/* The post, or its shadow, lit as for the way it faces; if it is in sight. */
static void draw_post(PC_GRAPHICS *g, const PC_POST_ART *art, bool shadow,
                      POST place, const PC_VEC2 foot, float degrees,
                      const _PC_SCOPE *scope)
{
    const int frame = (int)floorf(degrees / 22.5f + 0.5f) &
                      (FRAMES * FRAMES - 1);

    if (shadow) {
        place.width = place.height = SHADOW_SIDE;
    }
    if (_pc_is_in_sight(scope, foot,
                        hypotf(place.along, place.left) +
                            hypotf(place.width, place.height) / 2.0f)) {
        draw_cell(g, shadow ? art->shadow : art->post, &place, foot, degrees,
                  frame % FRAMES, FRAMES, frame / FRAMES, FRAMES);
    }
}

static bool is_software(const PC_GRAPHICS *g)
{
    return strcmp(pc_get_graphics_name(g), "software") == 0;
}

static float get_distance(const PC_PROP *lamp, const _PC_SCOPE *scope)
{
    return hypotf(lamp->foot[0] - scope->center[0],
                  lamp->foot[1] - scope->center[1]);
}

/* How near the middle of the view a lamp is if CPU_LAMPS at most are nearer. */
static float find_limit(const PC_PROPS *props, const uint16_t *which,
                        int which_count, const _PC_SCOPE *scope)
{
    float nearest[CPU_LAMPS + 1];
    int i, k, count = 0;

    for (i = 0; i < which_count; i++) {
        const PC_PROP *prop = &props->items[which[i]];
        const float distance = get_distance(prop, scope);

        if (pc_is_tree(prop->kind)) {
            continue;
        }
        for (k = count; k > 0 && nearest[k - 1] > distance; k--) {
            nearest[k] = nearest[k - 1];
        }
        nearest[k] = distance;
        count += count < CPU_LAMPS;
    }
    return count < CPU_LAMPS ? INFINITY : nearest[CPU_LAMPS - 1];
}

static void draw_posts(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                       bool shadow, const _PC_SCOPE *scope)
{
    const PC_TRAFFIC *t = &scene->world.traffic;
    const PC_PROPS *props = &scene->world.props;
    uint16_t found[PC_MAX_CELL_ITEMS];
    float limit = INFINITY;
    int i, count;

    count = _pc_find_in_sight(&scene->world.prop_cells, scope, found);
    if (scene->level.prop_count > 0 && is_software(g)) {
        limit = find_limit(props, found, count, scope);
    }
    for (i = 0; i < count; i++) {
        const PC_PROP *prop = &props->items[found[i]];

        if (!pc_is_tree(prop->kind) && get_distance(prop, scope) <= limit) {
            const int kind = prop->kind - PC_PROP_LAMP;

            draw_post(g, &scene->lamps[kind], shadow, lamp_posts[kind],
                      prop->foot, prop->angle, scope);
        }
    }
    count = _pc_find_in_sight(&scene->world.light_cells, scope, found);
    for (i = 0; i < count; i++) {
        const PC_LIGHT *light = &t->map.lights[found[i]];

        draw_post(g, &scene->signal, shadow, signal_post, light->foot,
                  light->angle, scope);
        if (!shadow && scene->signal.post != NULL &&
            _pc_is_in_sight(scope, light->foot, 46.0f)) {
            /* It makes its own light; the lit lamp is where the post has it. */
            draw_cell(g, scene->lens_texture, &lens, light->foot, light->angle,
                      pc_get_lamp(light->controller, light->phase, t->step),
                      LENSES, 0, 1);
        }
    }
}

void _pc_draw_light_shadows(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                            const _PC_SCOPE *scope)
{
    /* Its cells are large and mostly empty, which the CPU pays for too. */
    if (!is_software(g)) {
        draw_posts(g, scene, true, scope);
    }
}

void _pc_draw_lights(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                     const _PC_SCOPE *scope)
{
    draw_posts(g, scene, false, scope);
}
