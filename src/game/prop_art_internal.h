#ifndef _PC_PROP_ART_INTERNAL_H
#define _PC_PROP_ART_INTERNAL_H

/* Shared by what loads the pictures of the posts and the trees. */

#include "pc/drive_scene.h"
#include "pc/image.h"

/*
 * assets/sprites/<name><suffix>.png at 1 / reduction of its size; at 1 only
 * its edges' hidden colours change.
 */
PC_IMAGE *_pc_load_reduced_image(const char *name, const char *suffix,
                                 int reduction, bool *broken);
/* A texture of the image, which it destroys and which may be NULL. */
PC_TEXTURE *_pc_take_image(PC_GRAPHICS *g, PC_IMAGE *image, bool *broken);

/* The sets of the posts with height that are whole; *broken as elsewhere. */
void _pc_load_post_parts(PC_POST_PARTS *art, PC_GRAPHICS *g, bool *broken);
void _pc_unload_post_parts(PC_POST_PARTS *art);

#endif
