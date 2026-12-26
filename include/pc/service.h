/*
 * What the garages and the filling stations are for: the ground before the
 * door of each, and the pumps before a station's. World pixels, y down. No SDL.
 */
#ifndef PC_SERVICE_H
#define PC_SERVICE_H

#include <stdbool.h>

#include "pc/level.h"
#include "pc/types.h"

#define PC_MAX_SERVICES 16

typedef enum PC_SERVICE_KIND {
    PC_SERVICE_REPAIR, /* a garage */
    PC_SERVICE_FUEL    /* a filling station: it has pumps under a canopy */
} PC_SERVICE_KIND;

typedef struct PC_SERVICE {
    PC_SERVICE_KIND kind;
    PC_VEC2 middle;       /* the building's */
    PC_VEC2 front, right; /* unit vectors: out of its door, and along its wall */
    /* The forecourt: along front from middle, and to each side of it. */
    float from, to, half_width;
} PC_SERVICE;

/* The pumps' island, solid, and the canopy's roof: see DESIGN.md. */
#define PC_PUMPS_AWAY 100.0f /* its middle, along front from the shop's */
#define PC_PUMPS_HALF_LENGTH 50.0f
#define PC_PUMPS_HALF_WIDTH 9.5f
#define PC_CANOPY_HALF_LENGTH 65.0f
#define PC_CANOPY_HALF_WIDTH 40.0f

/* False if the building is neither. The only place that tells which are. */
bool pc_get_service(PC_SERVICE *out, const PC_BUILDING *b);

/* The point so far along front and right from the middle. */
void pc_get_service_place(const PC_SERVICE *s, float front, float right,
                          PC_VEC2 out);
/* The other way: out[0] along front, out[1] along right. */
void pc_get_service_offset(const PC_SERVICE *s, const PC_VEC2 at, PC_VEC2 out);

#endif
