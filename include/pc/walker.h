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

/*
 * The two middle ones last no step for a kind without a door picture
 * (PC_WALKER.doors): DESIGN.md, "Getting in and out".
 */
typedef enum PC_SEAT {
    PC_SEAT_DRIVING,
    PC_SEAT_GETTING_OUT,
    PC_SEAT_ON_FOOT,
    PC_SEAT_GETTING_IN
} PC_SEAT;

typedef struct PC_WALKER {
    bool man; /* the courier chosen; zeroed, the woman */
    PC_PERSON person; /* a courier; alive while out of the van */
    PC_SEAT seat;
    int start_steps; /* that the van still does not answer */
    /*
     * The way held: its direction on the screen (degrees, 0 up, 90 right) and
     * the view's angle when it was taken, so that he walks straight while the
     * view turns after him.
     */
    bool held;
    float stick, frame;
    float z;         /* px from the land */
    float speed;     /* px/s */

    unsigned doors; /* bit 1 << kind: whose door can be drawn; the scene's */
    /* Of the sequence, while getting out or in (walker_sequence.c). */
    int phase, step; /* phase -1: running round to the door */
    int side;        /* 0 the driver's door, 1 the passenger's */
    int door;        /* 0 closed, 1 to 4 open: 20, 40, 60, 75 degrees */
    int column;      /* of the _van sheet, or -1: walking or standing */
    bool carrying;   /* there were pizzas in hand when it began */
    bool boxes;      /* and he holds them now */
} PC_WALKER;

/*
 * Puts him beside the driver's door, or the other one. False, and nothing
 * changes, if the van moves, is not on dry land, or neither side is free.
 */
bool pc_get_out(struct PC_WORLD *w);
/* The camera jumps to him: a cut, as at the start. */
void pc_snap_view(struct PC_WORLD *w);

#endif
