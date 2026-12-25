/* The trees: shadow and pot under the vehicles, canopy over them. */
#include <math.h>
#include <string.h>

#include "drive_scene_internal.h"

/* World pixels, from the foot to the middle of a cell: see DESIGN.md. */
#define CANOPY_SIDE 72.0f
#define BASE_SIDE 42.0f
#define SHADOW_SIDE 108.0f

static const PC_VEC2 canopy_middles[PC_TREE_KINDS] = {
    {11.0f, -8.0f}, {6.0f, -5.0f}, {16.0f, -12.0f}};
static const PC_VEC2 shadow_middles[PC_TREE_KINDS] = {
    {30.0f, 18.0f}, {26.0f, 13.0f}, {34.0f, 18.0f}};
static const PC_VEC2 base_middle = {4.0f, -4.0f};

/* From the car's middle to the canopy's: it fades between these. */
#define UNDER 30.0f
#define CLEAR 52.0f

/*
 * On the CPU renderer the nearest to the car, as many as cover this share of
 * the screen between them; from near, few are in sight and most are cut off.
 */
#define CPU_SHARE 0.8f
#define CPU_LEAST 12.0f
#define CPU_CANOPIES 64 /* and never more */

static bool is_software(const PC_GRAPHICS *g)
{
    return strcmp(pc_get_graphics_name(g), "software") == 0;
}

/* Never turned, so that its light stays with the world's. */
static void draw_cell(PC_GRAPHICS *g, const PC_TREE_PICTURE *art,
                      const PC_PROP *tree, const PC_VEC2 middle, float side,
                      float opacity)
{
    static const int indices[6] = {0, 1, 2, 0, 2, 3};
    static const float corners[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
    PC_VERTEX quad[4];
    int i;

    if (art->texture == NULL) {
        return;
    }
    for (i = 0; i < 4; i++) {
        const PC_COLOR white = {255, 255, 255,
                                (uint8_t)(opacity * 255.0f + 0.5f)};
        const float u = corners[i][0] > 0.0f ? art->right : art->left;
        const float v = corners[i][1] > 0.0f ? art->bottom : art->top;

        quad[i].x = tree->foot[0] + middle[0] + (u - 0.5f) * side;
        quad[i].y = tree->foot[1] + middle[1] + (v - 0.5f) * side;
        quad[i].u = ((float)tree->shape + u) / PC_TREE_SHAPES;
        quad[i].v = v;
        quad[i].color = white;
    }
    pc_draw_geometry(g, art->texture, quad, 4, indices, 6);
}

static bool is_cell_in_sight(const _PC_SCOPE *scope, const PC_PROP *tree,
                             const PC_VEC2 middle, float side)
{
    const PC_VEC2 at = {tree->foot[0] + middle[0], tree->foot[1] + middle[1]};

    return _pc_is_in_sight(scope, at, side * 0.7072f);
}

/* The pots and trunks, or the shadows, of those in sight. */
static void draw_under(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                       bool shadow, const _PC_SCOPE *scope)
{
    const PC_PROPS *props = &scene->world.props;
    const float side = shadow ? SHADOW_SIDE : BASE_SIDE;
    uint16_t found[PC_MAX_CELL_ITEMS];
    const int count =
        _pc_find_in_sight(&scene->world.prop_cells, scope, found);
    int i;

    for (i = 0; i < count; i++) {
        const PC_PROP *tree = &props->items[found[i]];
        const PC_TREE_ART *art;
        const float *middle;

        if (!pc_is_tree(tree->kind)) {
            continue;
        }
        art = &scene->trees[tree->kind];
        middle = shadow ? shadow_middles[tree->kind] : base_middle;
        if (is_cell_in_sight(scope, tree, middle, side)) {
            draw_cell(g, shadow ? &art->shadow : &art->base, tree, middle, side,
                      1.0f);
        }
    }
}

void _pc_draw_tree_shadows(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                           const _PC_SCOPE *scope)
{
    draw_under(g, scene, true, scope);
}

void _pc_draw_tree_bases(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                         const _PC_SCOPE *scope)
{
    draw_under(g, scene, false, scope);
}

static float get_distance(const PC_PROP *tree, const PC_VEC2 car)
{
    const float *middle = canopy_middles[tree->kind];

    return hypotf(tree->foot[0] + middle[0] - car[0],
                  tree->foot[1] + middle[1] - car[1]);
}

/*
 * How near the car a canopy must be to be among the nearest allowed. which
 * holds the props that may be in sight.
 */
static float find_limit(const PC_PROPS *props, const uint16_t *which,
                        int which_count, const PC_VEC2 car,
                        const _PC_SCOPE *scope)
{
    const float side = CANOPY_SIDE * scope->zoom;
    const float share = CPU_SHARE * scope->width * scope->height;
    const int most =
        (int)fminf(fmaxf(share / (side * side), CPU_LEAST), CPU_CANOPIES);
    float nearest[CPU_CANOPIES + 1];
    int i, k, count = 0;

    for (i = 0; i < which_count; i++) {
        const PC_PROP *tree = &props->items[which[i]];

        if (pc_is_tree(tree->kind) &&
            is_cell_in_sight(scope, tree, canopy_middles[tree->kind],
                             CANOPY_SIDE)) {
            const float distance = get_distance(tree, car);

            for (k = count; k > 0 && nearest[k - 1] > distance; k--) {
                nearest[k] = nearest[k - 1];
            }
            nearest[k] = distance;
            count += count < most;
        }
    }
    return count < most ? INFINITY : nearest[most - 1];
}

void _pc_draw_canopies(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                       const PC_VEC2 car, const _PC_SCOPE *scope)
{
    const PC_PROPS *props = &scene->world.props;
    const bool software = is_software(g);
    uint16_t found[PC_MAX_CELL_ITEMS];
    const int count =
        _pc_find_in_sight(&scene->world.prop_cells, scope, found);
    const float limit =
        software ? find_limit(props, found, count, car, scope) : INFINITY;
    int i;

    for (i = 0; i < count; i++) {
        const PC_PROP *tree = &props->items[found[i]];
        const PC_TREE_ART *art;
        const float *middle;
        float distance, opacity;

        if (!pc_is_tree(tree->kind)) {
            continue;
        }
        middle = canopy_middles[tree->kind];
        distance = get_distance(tree, car);
        if (distance > limit ||
            !is_cell_in_sight(scope, tree, middle, CANOPY_SIDE)) {
            continue;
        }
        art = &scene->trees[tree->kind];
        opacity = fminf(fmaxf((distance - UNDER) / (CLEAR - UNDER), 0.0f), 1.0f);
        opacity = _PC_FADED + (1.0f - _PC_FADED) * opacity;
        if (software) {
            draw_cell(g, opacity < 0.7f ? &art->faded : &art->canopy, tree,
                      middle, CANOPY_SIDE, 1.0f);
        } else {
            draw_cell(g, &art->canopy, tree, middle, CANOPY_SIDE, opacity);
        }
    }
}
