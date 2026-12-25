/* Hits between bodies and the damage they leave on vehicles. No SDL. */
#ifndef PC_DAMAGE_H
#define PC_DAMAGE_H

#include <stdint.h>

#include "pc/fleet.h"
#include "pc/types.h"

/* In the vehicle's frame, nose to +x and y down: left is y < 0. */
typedef enum PC_DAMAGE_ZONE {
    PC_ZONE_FRONT,
    PC_ZONE_REAR,
    PC_ZONE_LEFT,
    PC_ZONE_RIGHT,
    PC_DAMAGE_ZONES
} PC_DAMAGE_ZONE;

typedef enum PC_DAMAGE_LOOK {
    PC_INTACT,
    PC_DENTED,
    PC_WRECKED,
    PC_LOOKS
} PC_DAMAGE_LOOK;

typedef struct PC_DAMAGE {
    PC_FLEET_KIND kind;
    float zones[PC_DAMAGE_ZONES]; /* 0 intact to 1 */
    float engine;                 /* 0 sound to 1 dead */
} PC_DAMAGE;

/* Undamaged; it also repairs. */
void pc_init_damage(PC_DAMAGE *d, PC_FLEET_KIND kind);

typedef enum PC_HIT_CLASS {
    PC_HIT_CAR, /* the player's; index 0 */
    PC_HIT_PARKED,
    PC_HIT_TRAFFIC, /* not used yet */
    PC_HIT_PROP,    /* PC_WORLD.bodies */
    PC_HIT_BUILDING
} PC_HIT_CLASS;

typedef struct PC_HIT_REF {
    uint8_t type;  /* PC_HIT_CLASS */
    int16_t index; /* in its array of PC_WORLD */
} PC_HIT_REF;

/* One per contact, not per body. */
typedef struct PC_HIT {
    PC_HIT_REF a, b;
    PC_VEC2 point;     /* world pixels, the middle of the contact */
    PC_VEC2 normal;    /* unit, from a toward b */
    float severity[2]; /* change of speed of a and b, m/s; 0 if immovable */
} PC_HIT;

/* m/s of the larger severity; weaker contacts are not hits. */
#define PC_LEAST_HIT 0.5f

#endif
