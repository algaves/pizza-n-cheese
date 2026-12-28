/*
 * The pictures of the trees: with height from assets/props/ if pot, trunk and
 * canopy are all there, else flat from assets/sprites/.
 */
#include <stdio.h>
#include <string.h>

#include "pc/image.h"

#include "drive_scene_internal.h"
#include "prop_art_internal.h"

/* The box around what shows in any of the cells: the rest costs time too. */
static void find_box(PC_TREE_PICTURE *art, const PC_IMAGE *image)
{
    const int side = pc_get_image_height(image);
    int left = side, top = side, right = 0, bottom = 0, x, y;

    for (y = 0; y < side; y++) {
        for (x = 0; x < pc_get_image_width(image); x++) {
            if (pc_get_image_pixel(image, x, y).a > 0) {
                left = x % side < left ? x % side : left;
                right = x % side >= right ? x % side + 1 : right;
                top = y < top ? y : top;
                bottom = y + 1;
            }
        }
    }
    art->left = (float)left / (float)side;
    art->top = (float)top / (float)side;
    art->right = (float)right / (float)side;
    art->bottom = (float)bottom / (float)side;
}

/* Takes the image, which may be NULL. */
static void take_tree(PC_TREE_PICTURE *art, PC_GRAPHICS *g, PC_IMAGE *image,
                      float opacity, bool *broken)
{
    if (image != NULL) {
        find_box(art, image);
        _pc_fade_image(image, opacity);
    }
    art->texture = _pc_take_image(g, image, broken);
}

static void load_tree(PC_TREE_PICTURE *art, PC_GRAPHICS *g, const char *name,
                      const char *suffix, float opacity, bool *broken)
{
    take_tree(art, g, _pc_load_reduced_image(name, suffix, 1, broken), opacity, broken);
}

/* assets/props/<name><suffix>.png, at its own size. */
static PC_IMAGE *load_part(const char *name, const char *suffix, bool *broken)
{
    char path[64];

    snprintf(path, sizeof(path), "props/%s%s.png", name, suffix);

    return _pc_load_optional_file(path, broken);
}

/*
 * A tree with height, if its pot, trunk and canopy are all there; on false
 * nothing of it is kept.
 */
static bool load_tall_tree(PC_TREE_ART *art, PC_GRAPHICS *g, const char *name,
                           bool software, bool *broken)
{
    PC_IMAGE *pot = load_part(name, "_pot", broken);
    PC_IMAGE *trunk = load_part(name, "_trunk", broken);
    PC_IMAGE *canopy = load_part(name, "_canopy", broken);
    PC_IMAGE *faded = load_part(name, "_canopy", broken);

    if (pot == NULL || trunk == NULL || canopy == NULL || faded == NULL) {
        pc_destroy_image(pot);
        pc_destroy_image(trunk);
        pc_destroy_image(canopy);
        pc_destroy_image(faded);
        return false;
    }
    /* A pot is one cell: as wide as it is high. */
    take_tree(&art->base, g, pot, 1.0f, broken);
    art->trunk = _pc_take_image(g, trunk, broken);
    take_tree(&art->canopy, g, canopy, 1.0f, broken);
    if (software) {
        take_tree(&art->faded, g, faded, _PC_FADED, broken);
    } else {
        pc_destroy_image(faded);
        take_tree(&art->shadow, g, load_part(name, "_shadow", broken), 1.0f,
                  broken);
    }
    /* Even if an upload failed: the flat ones would overwrite these. */
    return true;
}

bool _pc_load_trees(PC_DRIVE_SCENE *scene, PC_GRAPHICS *g)
{
    static const char *const names[PC_TREE_KINDS] = {"tree_basil", "tree_fir",
                                                     "tree_palm"};
    /* The CPU renderer tints slowly, and does not draw the shadows. */
    const bool software = strcmp(pc_get_graphics_name(g), "software") == 0;
    bool broken = false;
    int i;

    for (i = 0; i < PC_TREE_KINDS; i++) {
        PC_TREE_ART *art = &scene->trees[i];

        if (load_tall_tree(art, g, names[i], software, &broken)) {
            continue;
        }
        load_tree(&art->canopy, g, names[i], "", 1.0f, &broken);
        load_tree(&art->base, g, names[i], "_base", 1.0f, &broken);
        if (software) {
            load_tree(&art->faded, g, names[i], "", _PC_FADED, &broken);
        } else {
            load_tree(&art->shadow, g, names[i], "_shadow", 1.0f, &broken);
        }
    }
    return !broken;
}

void _pc_unload_trees(PC_DRIVE_SCENE *scene)
{
    int i;

    for (i = 0; i < PC_TREE_KINDS; i++) {
        pc_destroy_texture(scene->trees[i].canopy.texture);
        pc_destroy_texture(scene->trees[i].base.texture);
        pc_destroy_texture(scene->trees[i].shadow.texture);
        pc_destroy_texture(scene->trees[i].faded.texture);
        pc_destroy_texture(scene->trees[i].trunk);
    }
    memset(scene->trees, 0, sizeof(scene->trees));
}
