/*
 * The player on foot (docs/plans/gameplay.md, section 5): a courier who gets
 * out of the van and back in. A person, but not one of the crowd: not a body,
 * never in the solver. World pixels, y down. No SDL.
 */
#ifndef PC_WALKER_H
#define PC_WALKER_H

#include <stdbool.h>

#include "pc/people.h"

struct PC_WORLD; /* pc/world.h, which includes this */

#define PC_START_STEPS 120 /* from getting in until the van answers, 1 s */

/* The two middle ones last no step until the doors are animated. */
typedef enum PC_SEAT {
    PC_SEAT_DRIVING,
    PC_SEAT_GETTING_OUT,
    PC_SEAT_ON_FOOT,
    PC_SEAT_GETTING_IN
} PC_SEAT;

typedef struct PC_WALKER {
    PC_PERSON person; /* a courier; alive while out of the van */
    PC_SEAT seat;
    int start_steps; /* that the van still does not answer */
    int held_steps;  /* that the throttle has been full: then he runs */
    float z;         /* px from the land */
    float speed;     /* px/s forward, negative backwards */
} PC_WALKER;

/*
 * Puts him beside the driver's door, or the other one. False, and nothing
 * changes, if the van moves, is not on dry land, or neither side is free.
 */
bool pc_get_out(struct PC_WORLD *w);
/* The camera jumps to him: a cut, as at the start. */
void pc_snap_view(struct PC_WORLD *w);

#endif
