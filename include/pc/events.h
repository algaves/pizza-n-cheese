/*
 * Emergency events (#46): an ambulance or a fire engine that cuts across the
 * player's way, or police that chase a car. They are driven by vehicles of the
 * traffic, borrowed and given back out of sight. And the police that comes for
 * the player when he hits too much (#153). No SDL. Design:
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
    PC_EMERGENCY_CHASE,
    PC_EMERGENCY_PURSUIT /* of the player: see PC_WANTED */
} PC_EMERGENCY_KIND;

typedef struct PC_EMERGENCY {
    uint8_t kind; /* PC_EMERGENCY_KIND */
    bool caught;  /* a chase's fugitive stands for good */
    int car_count;
    int cars[PC_EVENT_CARS]; /* traffic slots; in a chase the fugitive first,
                                in a pursuit police alone */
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

#define PC_OFFENCES 3 /* so many, in a while, bring the police */
#define PC_VICTIMS 8
#define PC_POLICE 2 /* cars at most after him */
#define PC_POLICE_COMES 5400 /* steps, 45 s, that they may take to come near */

typedef enum PC_WANTED_END {
    PC_WANTED_NOT, /* it has not ended yet */
    PC_WANTED_ESCAPED,
    PC_WANTED_CAUGHT
} PC_WANTED_END;

/* What the player has done, and the police's chase of him. */
typedef struct PC_WANTED {
    bool on; /* they come for him, or are after him */
    int offence_count;
    uint32_t offences[PC_OFFENCES]; /* steps of the traffic */
    /* The vehicles that he hit lately: a scrape counts once. seen 0: none. */
    struct {
        int type, index; /* as PC_HIT_REF */
        uint32_t seen;
    } victims[PC_VICTIMS];
    uint32_t last;  /* the step of the last offence */
    int police;     /* the cars that are after him */
    int away;       /* steps without any near him; negative while they come */
    int beside;     /* steps standing beside one */
    float off_lane; /* pixels from him to the nearest track */
    uint8_t end;    /* PC_WANTED_END, how the last one ended, */
    uint32_t ended; /* when, */
    int fine;       /* and what he paid */
} PC_WANTED;

typedef struct PC_EVENTS {
    bool on;            /* the level has them */
    uint32_t next_step; /* when the next one is tried */
    uint32_t random;
    int tries; /* since the last one */
    PC_EMERGENCY now;
    PC_WANTED wanted;
} PC_EVENTS;

#endif
