/*
 * What stands on the curbs: the traffic lights with their lit lamps, the
 * street lamps, and the shadows they cast. With all the parts of its set a
 * post has height (draw_tall_posts.c); else it is a flat picture.
 */
#include <math.h>
#include <string.h>

#include "draw_prop_internal.h"

#define FRAMES 4 /* headings along each side of the pictures */
#define LENSES 3
#define SHADOW_SIDE 120.0f
#define FOOT_SIDE 7.5f
/* A building that hides a post's head up to here takes the whole post. */
#define HEAD_UP 45.0f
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
/* The shadows of those with height: a square cell each. */
static const POST tall_signal_shadow = {140.0f, 140.0f, 17.0f, 23.0f};
static const POST tall_lamp_shadows[2] = {{112.0f, 112.0f, 0.0f, 15.0f},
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

/* The frame of the heading, if the cell of the post is in sight. */
static void draw_post(PC_GRAPHICS *g, const PC_TEXTURE *atlas, POST place,
                      const PC_VEC2 foot, float degrees,
                      const _PC_SCOPE *scope)
{
    const int frame = (int)floorf(degrees / 22.5f + 0.5f) &
                      (FRAMES * FRAMES - 1);

    if (_pc_is_in_sight(scope, foot,
                        hypotf(place.along, place.left) +
                            hypotf(place.width, place.height) / 2.0f)) {
        draw_cell(g, atlas, &place, foot, degrees, frame % FRAMES, FRAMES,
                  frame / FRAMES, FRAMES);
    }
}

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
    bool hidden;

    if (!_pc_is_in_sight(scope, foot, reach)) {
        return false;
    }
    if (pass == FEET) {
        _pc_draw_at_height(g, scene->post_parts.foot, foot, 0.0f, FOOT_SIDE,
                           eye);
        return false;
    }
    _pc_place_part(at, foot, degrees, head);
    hidden = _pc_get_hidden_height(scene, at, eye) > HEAD_UP;
    if (hidden != (pass == BEHIND)) {
        return false;
    }
    /* Under the buildings it is drawn whole: they cover it. */
    *base = hidden ? 0.0f : _pc_get_hidden_height(scene, foot, eye);

    return true;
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

    if (pass == SHADOWS) {
        POST place = art->lamps ? tall_lamp_shadows[kind] : lamp_posts[kind];

        if (!art->lamps) {
            place.width = place.height = SHADOW_SIDE;
        }
        draw_post(g,
                  art->lamps ? art->lamp_shadows[kind]
                             : scene->lamps[kind].shadow,
                  place, lamp->foot, lamp->angle, scope);
    } else if (art->lamps) {
        if (draw_tall(g, scene, pass, lamp->foot, lamp->angle, lamp_head,
                      scope, &base)) {
            _pc_draw_tall_lamp(g, art, lamp, base,
                               _pc_get_eye(scope)->position);
        }
    } else if (pass == BEHIND) {
        draw_post(g, scene->lamps[kind].post, lamp_posts[kind], lamp->foot,
                  lamp->angle, scope);
    }
}

static void draw_signal(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene, PASS pass,
                        const PC_LIGHT *light, const _PC_SCOPE *scope)
{
    const PC_POST_PARTS *art = &scene->post_parts;
    const int lit = pc_get_lamp(light->controller, light->phase,
                                scene->world.traffic.step);
    float base;

    if (pass == SHADOWS) {
        POST place = art->signal ? tall_signal_shadow : signal_post;

        if (!art->signal) {
            place.width = place.height = SHADOW_SIDE;
        }
        draw_post(g, art->signal ? art->signal_shadow : scene->signal.shadow,
                  place, light->foot, light->angle, scope);
    } else if (art->signal) {
        if (draw_tall(g, scene, pass, light->foot, light->angle, signal_head,
                      scope, &base)) {
            _pc_draw_tall_signal(g, art, light, lit, base,
                                 _pc_get_eye(scope)->position);
        }
    } else if (pass == BEHIND) {
        draw_post(g, scene->signal.post, signal_post, light->foot,
                  light->angle, scope);
        if (scene->signal.post != NULL &&
            _pc_is_in_sight(scope, light->foot, 46.0f)) {
            /* It makes its own light; the lit lamp is where the post has it. */
            draw_cell(g, scene->lens_texture, &lens, light->foot, light->angle,
                      lit, LENSES, 0, 1);
        }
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
