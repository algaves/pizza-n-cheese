/*
 * What stands on the curbs: the traffic lights with their lit lamps, the
 * street lamps, and the shadows they cast. With all the parts of its set a
 * post has height (draw_tall_posts.c); else it is a flat picture
 * (draw_flat_posts.c).
 */
#include <math.h>
#include <string.h>

#include "draw_prop_internal.h"

#define FOOT_SIDE 7.5f
#define CPU_LAMPS 12 /* where a level puts its own, there may be many */

/* The shadows of those with height: a square cell each. */
static const _PC_POST tall_signal_shadow = {140.0f, 140.0f, 17.0f, 23.0f};
static const _PC_POST tall_lamp_shadows[2] = {{112.0f, 112.0f, 0.0f, 15.0f},
                                          {148.0f, 148.0f, 0.0f, 0.0f}};
/* Where the heads are, over the ground. */
static const _PC_PART signal_head = {16.0f, 24.0f, 0.0f};
static const _PC_PART lamp_head = {0.0f, 19.5f, 0.0f};

typedef enum PASS {
    SHADOWS,
    FEET,   /* of those with height */
    BEHIND, /* before the buildings: the flat ones and the hidden */
    NEAR    /* after them */
} PASS;

/*
 * One with height, in the passes that have something of it. True if its pole,
 * from base, and head are to be drawn now.
 */
static bool draw_tall(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene, PASS pass,
                      const PC_VEC2 foot, float degrees, _PC_PART head,
                      const _PC_SCOPE *scope, float *base)
{
    const float *eye = _pc_get_eye(scope)->position;
    const float reach = hypotf(head.along, head.left) + 24.0f +
                        _PC_LEAN * hypotf(foot[0] - eye[0], foot[1] - eye[1]);
    PC_VEC2 at;

    if (!_pc_is_in_sight(scope, foot, reach)) {
        return false;
    }
    if (pass == FEET) {
        _pc_draw_at_height(g, scene->post_parts.foot, foot, 0.0f, FOOT_SIDE,
                           eye);
        return false;
    }
    _pc_place_part(at, foot, degrees, head);

    return _pc_is_post_behind(scene, foot, at, eye, base) == (pass == BEHIND);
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

static void draw_lamp(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene, PASS pass,
                      const PC_PROP *lamp, const _PC_SCOPE *scope)
{
    const PC_POST_PARTS *art = &scene->post_parts;
    const int kind = lamp->kind - PC_PROP_LAMP;
    float base;

    if (pass == SHADOWS && !art->lamps) {
        _pc_draw_flat_lamp(g, scene, true, lamp, scope);
    } else if (pass == SHADOWS) {
        _pc_draw_post(g, art->lamp_shadows[kind], tall_lamp_shadows[kind],
                      lamp->foot, lamp->angle, scope);
    } else if (art->lamps) {
        if (draw_tall(g, scene, pass, lamp->foot, lamp->angle, lamp_head,
                      scope, &base)) {
            _pc_draw_tall_lamp(g, art, lamp, base,
                               _pc_get_eye(scope)->position);
        }
    } else if (pass == BEHIND) {
        _pc_draw_flat_lamp(g, scene, false, lamp, scope);
    }
}

static void draw_signal(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene, PASS pass,
                        const PC_LIGHT *light, const _PC_SCOPE *scope)
{
    const PC_POST_PARTS *art = &scene->post_parts;
    const int lit = pc_get_lamp(light->controller, light->phase,
                                scene->world.traffic.step);
    float base;

    if (pass == SHADOWS && !art->signal) {
        _pc_draw_flat_signal(g, scene, true, light, lit, scope);
    } else if (pass == SHADOWS) {
        _pc_draw_post(g, art->signal_shadow, tall_signal_shadow, light->foot,
                      light->angle, scope);
    } else if (art->signal) {
        if (draw_tall(g, scene, pass, light->foot, light->angle, signal_head,
                      scope, &base)) {
            _pc_draw_tall_signal(g, art, light, lit, base,
                                 _pc_get_eye(scope)->position);
        }
    } else if (pass == BEHIND) {
        _pc_draw_flat_signal(g, scene, false, light, lit, scope);
    }
}

static void draw_posts(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene, PASS pass,
                       const _PC_SCOPE *scope)
{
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
            draw_lamp(g, scene, pass, prop, scope);
        }
    }
    count = _pc_find_in_sight(&scene->world.light_cells, scope, found);
    for (i = 0; i < count; i++) {
        draw_signal(g, scene, pass,
                    &scene->world.traffic.map.lights[found[i]], scope);
    }
}

void _pc_draw_light_shadows(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                            const _PC_SCOPE *scope)
{
    /* Its cells are large and mostly empty, which the CPU pays for too. */
    if (!is_software(g)) {
        draw_posts(g, scene, SHADOWS, scope);
    }
}

void _pc_draw_post_feet(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                        const _PC_SCOPE *scope)
{
    draw_posts(g, scene, FEET, scope);
}

void _pc_draw_lights(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                     const _PC_SCOPE *scope)
{
    draw_posts(g, scene, BEHIND, scope);
}

void _pc_draw_near_posts(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                         const _PC_SCOPE *scope)
{
    draw_posts(g, scene, NEAR, scope);
}
