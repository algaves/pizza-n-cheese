/*
 * Emergency events (#46): ambulance, fire and chases, driven by traffic slots.
 * No SDL. Design: docs/plans/pedestrians.md, section 7. To do (P4).
 */
#ifndef PC_EVENTS_H
#define PC_EVENTS_H

#include <stdint.h>

/* PC_EVENT is the engine's input event (pc/event.h). */
typedef enum PC_EMERGENCY_KIND {
    PC_EMERGENCY_NONE,
    PC_EMERGENCY_AMBULANCE,
    PC_EMERGENCY_FIRE,
    PC_EMERGENCY_CHASE
} PC_EMERGENCY_KIND;

typedef struct PC_EMERGENCY {
    uint8_t kind; /* PC_EMERGENCY_KIND */
    int cars[3];  /* traffic slots on duty */
    uint32_t began;
    uint16_t meet; /* the junction it cuts across the player at */
} PC_EMERGENCY;

typedef struct PC_EVENTS {
    uint32_t next_step, random;
    PC_EMERGENCY now;
} PC_EVENTS;

#endif
