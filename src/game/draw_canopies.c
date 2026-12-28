/*
 * What is over the vehicles of the trees: the canopies, see-through over the
 * car, and under each, with height, its trunk.
 */
#include <math.h>
#include <string.h>

#include "draw_prop_internal.h"

/* World pixels, from the foot to the middle of a cell: see DESIGN.md. */
#define CANOPY_SIDE 72.0f
/* With height: the cell's side on the ground, and the trunk. */
#define TALL_SIDE 60.0f
#define TRUNK_WIDTH 9.0f
#define TRUNK_FOOT 5.0f

static const PC_VEC2 canopy_middles[PC_TREE_KINDS] = {
    {11.0f, -8.0f}, {6.0f, -5.0f}, {16.0f, -12.0f}};
static const float canopy_heights[PC_TREE_KINDS] = {48.0f, 40.0f, 60.0f};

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

void _pc_place_canopy(const PC_TREE_ART *art, const PC_PROP *tree,
                      const PC_VEC2 eye, PC_VEC2 middle, float *side)
{
    if (art->trunk != NULL) {
        *side = TALL_SIDE * _pc_project_prop(middle, tree->foot,
                                             canopy_heights[tree->kind], eye);
    } else {
        middle[0] = tree->foot[0] + canopy_middles[tree->kind][0];
        middle[1] = tree->foot[1] + canopy_middles[tree->kind][1];
        *side = CANOPY_SIDE;
    }
}

/*
 * The distance from the car to the canopy where it is drawn; negative if the
 * prop is no tree or its canopy is out of sight.
 */
static float get_distance(const PC_DRIVE_SCENE *scene, const PC_PROP *tree,
                          const PC_VEC2 car, const _PC_SCOPE *scope)
{
    PC_VEC2 middle;
    float side;

    if (!pc_is_tree(tree->kind)) {
        return -1.0f;
    }
    _pc_place_canopy(&scene->trees[tree->kind], tree,
                     _pc_get_eye(scope)->position, middle, &side);
    if (!_pc_is_in_sight(scope, middle, side * 0.7072f)) {
        return -1.0f;
    }
    return hypotf(middle[0] - car[0], middle[1] - car[1]);
}

/*
 * How near the car a canopy must be to be among the nearest allowed. which
 * holds the props that may be in sight.
 */
static float find_limit(const PC_DRIVE_SCENE *scene, const uint16_t *which,
                        int which_count, const PC_VEC2 car,
                        const _PC_SCOPE *scope)
{
    /* A little over TALL_SIDE, for its height. */
    const float side =
        (scene->trees[0].trunk != NULL ? TALL_SIDE * 1.1f : CANOPY_SIDE) *
        scope->zoom;
    const float share = CPU_SHARE * scope->width * scope->height;
    const int most =
        (int)fminf(fmaxf(share / (side * side), CPU_LEAST), CPU_CANOPIES);
    float nearest[CPU_CANOPIES + 1];
    int i, k, count = 0;

    for (i = 0; i < which_count; i++) {
        const float distance = get_distance(
            scene, &scene->world.props.items[which[i]], car, scope);

        if (distance < 0.0f) {
            continue;
        }
        for (k = count; k > 0 && nearest[k - 1] > distance; k--) {
            nearest[k] = nearest[k - 1];
        }
        nearest[k] = distance;
        count += count < most;
    }
    return count < most ? INFINITY : nearest[most - 1];
}

static void draw_trunk(PC_GRAPHICS *g, const PC_TREE_ART *art,
                       const PC_PROP *tree, const PC_VEC2 eye)
{
    static const float v[2] = {0.0f, 1.0f};
    PC_VEC2 points[2];

    _pc_project_prop(points[0], tree->foot, canopy_heights[tree->kind], eye);
    _pc_project_prop(points[1], tree->foot, TRUNK_FOOT, eye);
    _pc_draw_strip(g, art->trunk, (const PC_VEC2 *)points, v, 2, TRUNK_WIDTH);
}

static void draw_canopy(PC_GRAPHICS *g, const PC_TREE_ART *art,
                        const PC_PROP *tree, float distance, bool software,
                        const PC_VEC2 eye)
{
    float opacity =
        fminf(fmaxf((distance - UNDER) / (CLEAR - UNDER), 0.0f), 1.0f);
    PC_VEC2 middle;
    float side;

    opacity = _PC_FADED + (1.0f - _PC_FADED) * opacity;
    _pc_place_canopy(art, tree, eye, middle, &side);
    if (software) {
        _pc_draw_above(g, opacity < 0.7f ? &art->faded : &art->canopy, middle,
                       side, tree->shape, PC_TREE_SHAPES, 1.0f);
    } else {
        _pc_draw_above(g, &art->canopy, middle, side, tree->shape,
                       PC_TREE_SHAPES, opacity);
    }
}

void _pc_draw_canopies(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                       const PC_VEC2 car, const _PC_SCOPE *scope)
{
    const PC_PROPS *props = &scene->world.props;
    const float *eye = _pc_get_eye(scope)->position;
    const bool software = strcmp(pc_get_graphics_name(g), "software") == 0;
    uint16_t found[PC_MAX_CELL_ITEMS];
    const int count =
        _pc_find_in_sight(&scene->world.prop_cells, scope, found);
    const float limit =
        software ? find_limit(scene, found, count, car, scope) : INFINITY;
    int i, canopies;

    /* All the trunks first: none may cover a neighbour's canopy. */
    for (canopies = 0; canopies < 2; canopies++) {
        for (i = 0; i < count; i++) {
            const PC_PROP *tree = &props->items[found[i]];
            const float distance = get_distance(scene, tree, car, scope);

            if (distance < 0.0f || distance > limit) {
                continue;
            }
            if (canopies) {
                draw_canopy(g, &scene->trees[tree->kind], tree, distance,
                            software, eye);
            } else if (scene->trees[tree->kind].trunk != NULL) {
                draw_trunk(g, &scene->trees[tree->kind], tree, eye);
            }
        }
    }
}
