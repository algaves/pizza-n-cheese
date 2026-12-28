#ifndef _PC_PLACE_INTERNAL_H
#define _PC_PLACE_INTERNAL_H

/* Shared by the files that place the trees and the lamps. */

#include "world_internal.h"

typedef struct _PC_SITE {
    const PC_LEVEL *level;
    const PC_ROAD_NETWORK *network;
    bool full; /* one did not fit */
} _PC_SITE;

/*
 * True if it stands on paving, grass or a median, clear of the roads and
 * their junctions and of everything that is in the world by now.
 */
bool _pc_is_place_free(const PC_WORLD *w, const _PC_SITE *site,
                       const PC_PROP *prop);

#endif
