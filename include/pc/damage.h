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
    /*
     * One crash can be several contacts, at once or some steps apart: taken is
     * the change of speed they gave each zone, in m/s, and window the seconds
     * left to add to it.
     */
    float taken[PC_DAMAGE_ZONES], window;
    /*
     * A push that lasts is one hit: burst is what the current one has given
     * each zone, and quiet the seconds since it last did damage.
     */
    float burst[PC_DAMAGE_ZONES], quiet[PC_DAMAGE_ZONES];
} PC_DAMAGE;

/* How damaged a zone is when it starts to look so. */
#define PC_DENTED_FROM 0.2f
#define PC_WRECKED_FROM 0.6f
/* The engine starts to lose power here. */
#define PC_WEAK_ENGINE_FROM 0.3f
/* And here to smoke: thin and white, thick and dark, then black when dead. */
#define PC_THIN_SMOKE_FROM 0.35f
#define PC_THICK_SMOKE_FROM 0.7f
#define PC_BLACK_SMOKE_FROM 1.0f

/* Undamaged; it also repairs. */
void pc_init_damage(PC_DAMAGE *d, PC_FLEET_KIND kind);
PC_DAMAGE_LOOK pc_get_zone_look(const PC_DAMAGE *d, PC_DAMAGE_ZONE zone);

/* Advances the time since the last hit. Call it once per step. */
void pc_step_damage(PC_DAMAGE *d, float dt);

/*
 * Damages a vehicle with one contact: the vehicle's shape as when it was
 * found, the contact's ends in world pixels (the same twice if it is a point)
 * and the change of speed it gave, in m/s. The zones it crosses share it. It
 * counts together with those just before it.
 * Returns the zone that took the most, even if the hit was too weak to harm.
 */
PC_DAMAGE_ZONE pc_add_damage(PC_DAMAGE *d, const PC_POLYGON *shape,
                             const PC_VEC2 from, const PC_VEC2 to,
                             float severity);

/*
 * out is h with the engine's force and power left to it: all of them up to
 * PC_WEAK_ENGINE_FROM, then down to 40% with the engine dead.
 */
void pc_apply_damage(PC_HANDLING *out, const PC_HANDLING *h,
                     const PC_DAMAGE *d);

typedef enum PC_HIT_CLASS {
    PC_HIT_CAR,     /* PC_WORLD.players: that player's car */
    PC_HIT_PARKED,
    PC_HIT_TRAFFIC, /* PC_WORLD.traffic.cars */
    PC_HIT_PROP,    /* PC_WORLD.bodies */
    PC_HIT_BUILDING,
    PC_HIT_TREE,    /* PC_WORLD.props */
    PC_HIT_RAIL,    /* PC_WORLD.rails */
    PC_HIT_LAMP,    /* PC_WORLD.props */
    PC_HIT_LIGHT,   /* PC_WORLD.traffic.map.lights */
    PC_HIT_BOAT,    /* PC_WORLD.boats.items */
    PC_HIT_PUMPS    /* PC_WORLD.services: a filling station's island */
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
    int8_t zone[2];    /* the PC_DAMAGE_ZONE most hit; -1 if not a vehicle */
} PC_HIT;

/* m/s of the larger severity; weaker contacts are not hits. */
#define PC_LEAST_HIT 0.5f

#endif
