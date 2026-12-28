/*
 * The trees under the vehicles: shadows and pots, and without the parts of a
 * tree with height, its flat base. draw_canopies.c draws what is over them.
 */
#include "draw_prop_internal.h"

/* World pixels, from the foot to the middle of a cell: see DESIGN.md. */
#define BASE_SIDE 42.0f
#define SHADOW_SIDE 108.0f
/* The same for a tree with height. */
#define POT_SIDE 18.0f
#define POT_UP 6.0f
#define TALL_SHADOW_SIDE 96.0f

static const PC_VEC2 shadow_middles[PC_TREE_KINDS] = {
    {30.0f, 18.0f}, {26.0f, 13.0f}, {34.0f, 18.0f}};
static const PC_VEC2 base_middle = {4.0f, -4.0f};
static const PC_VEC2 tall_shadow_middle = {24.0f, 24.0f};

/* The pots, or the flat bases, or the shadows, of those in sight. */
static void draw_under(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                       bool shadow, const _PC_SCOPE *scope)
{
    const PC_PROPS *props = &scene->world.props;
    const float *eye = _pc_get_eye(scope)->position;
    uint16_t found[PC_MAX_CELL_ITEMS];
    const int count =
        _pc_find_in_sight(&scene->world.prop_cells, scope, found);
    int i;

    for (i = 0; i < count; i++) {
        const PC_PROP *tree = &props->items[found[i]];
        const PC_TREE_ART *art;
        const PC_TREE_PICTURE *picture;
        const float *offset;
        float side = shadow ? SHADOW_SIDE : BASE_SIDE;
        int cell, cells = PC_TREE_SHAPES;
        PC_VEC2 middle;

        if (!pc_is_tree(tree->kind)) {
            continue;
        }
        art = &scene->trees[tree->kind];
        picture = shadow ? &art->shadow : &art->base;
        offset = shadow ? shadow_middles[tree->kind] : base_middle;
        cell = tree->shape;
        if (art->trunk != NULL) {
            static const PC_VEC2 none = {0.0f, 0.0f};

            offset = shadow ? tall_shadow_middle : none;
            side = shadow ? TALL_SHADOW_SIDE : POT_SIDE;
        }
        middle[0] = tree->foot[0] + offset[0];
        middle[1] = tree->foot[1] + offset[1];
        if (art->trunk != NULL && !shadow) { /* one pot, over the ground */
            side *= _pc_project_prop(middle, tree->foot, POT_UP, eye);
            cell = 0;
            cells = 1;
        }
        if (_pc_is_in_sight(scope, middle, side * 0.7072f)) {
            _pc_draw_above(g, picture, middle, side, cell, cells, 1.0f);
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
