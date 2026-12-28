#ifndef _PC_TALL_ART_INTERNAL_H
#define _PC_TALL_ART_INTERNAL_H

#include "pc/drive_scene.h"

/* The sets of the posts with height that are whole; *broken as elsewhere. */
void _pc_load_post_parts(PC_POST_PARTS *art, PC_GRAPHICS *g, bool *broken);
void _pc_unload_post_parts(PC_POST_PARTS *art);

#endif
