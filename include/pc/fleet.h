/* The kinds of vehicle: the player's and those a level can have parked or driving
 * around. A kind without pictures looks like the player's. No SDL. */
#ifndef PC_FLEET_H
#define PC_FLEET_H

typedef enum PC_FLEET_KIND {
    PC_FLEET_DELIVERY_A,
    PC_FLEET_DELIVERY_B,
    PC_FLEET_DELIVERY_C,
    PC_FLEET_HATCHBACK,
    PC_FLEET_FAMILIAR,
    PC_FLEET_WAGON,
    PC_FLEET_SUV,
    PC_FLEET_MINIVAN,
    PC_FLEET_AMBULANCE,
    PC_FLEET_POLICE,      /* these two only on duty: pc/events.h */
    PC_FLEET_FIRE_ENGINE,
    PC_FLEET_DELIVERY_D, /* the pizza sedan; last, so no index moves */
    PC_FLEET_KINDS
} PC_FLEET_KIND;

#define PC_PLAYER_KIND PC_FLEET_DELIVERY_A

/* A kind's colours: its own, which has no name, and up to three others. */
#define PC_PAINTS 4

typedef struct PC_FLEET_VEHICLE {
    const char *name; /* in a level file and in assets/sprites */
    float length, width; /* the collider, world pixels */
    float mass;          /* kg */
    float cut;           /* the front and rear zones start here, +-px along x */
    float cell_width, cell_height; /* what an atlas cell covers, world pixels */
    /* For the traffic: assets/sprites/<name>_<paint>.png. NULL if none. */
    const char *paints[PC_PAINTS - 1];
} PC_FLEET_VEHICLE;

/* The sizes and the cut are art/render_vehicle.py's. */
extern const PC_FLEET_VEHICLE pc_fleet[PC_FLEET_KINDS];

#endif
