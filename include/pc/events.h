/*
 * Emergency events (#46): an ambulance or a fire engine that cuts across the
 * player's way, or police that chase a car. They are driven by vehicles of the
 * traffic, borrowed and given back out of sight. No SDL. Design:
 * docs/plans/pedestrians.md, section 7.
 */
#ifndef PC_EVENTS_H
#define PC_EVENTS_H

#include <stdbool.h>
#include <stdint.h>

#define PC_EVENT_CARS 3  /* at most in one event */
#define PC_EVENT_WAY 128 /* tracks of its way at most, lanes and turns */

/* PC_EVENT is the engine's input event (pc/event.h). */
typedef enum PC_EMERGENCY_KIND {
    PC_EMERGENCY_NONE,
    PC_EMERGENCY_AMBULANCE,
    PC_EMERGENCY_FIRE,
    PC_EMERGENCY_CHASE
} PC_EMERGENCY_KIND;

typedef struct PC_EMERGENCY {
    uint8_t kind; /* PC_EMERGENCY_KIND */
    bool caught;  /* a chase's fugitive stands for good */
    int car_count;
    int cars[PC_EVENT_CARS]; /* traffic slots; in a chase the fugitive first */
    /* What each was before, a PC_FLEET_KIND and its paint. */
    int kinds[PC_EVENT_CARS], paints[PC_EVENT_CARS];
    int at[PC_EVENT_CARS]; /* the track of the way that each is on;
                              -1 once it has left it */
    uint32_t began, caught_at; /* steps of the traffic */
    bool borrowed[PC_EVENT_CARS]; /* still wears the look it was lent */
    int pinned;        /* steps that a fugitive has been about pinned_at, */
    PC_VEC2 pinned_at; /* back and forth or standing */
    uint16_t meet; /* the junction it cuts across the player at */
    float due;     /* seconds from its start until the player is there; or -1 */
    int way_count;
    uint16_t way[PC_EVENT_WAY]; /* a lane, a turn, a lane... none twice */
} PC_EMERGENCY;

typedef struct PC_EVENTS {
    bool on;            /* the level has them */
    uint32_t next_step; /* when the next one is tried */
    uint32_t random;
    int tries; /* since the last one */
    PC_EMERGENCY now;
} PC_EVENTS;

#endif
