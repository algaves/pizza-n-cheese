/* The kinds of vehicle: the player's and those a level can have parked or driving
 * around. No SDL. */
#ifndef PC_FLEET_H
#define PC_FLEET_H

typedef enum PC_FLEET_KIND {
    PC_FLEET_SEDAN, /* the player's, and any kind's picture if it has none */
    PC_FLEET_DELIVERY_A,
    PC_FLEET_DELIVERY_B,
    PC_FLEET_DELIVERY_C,
    PC_FLEET_KINDS
} PC_FLEET_KIND;

typedef struct PC_FLEET_VEHICLE {
    const char *name; /* in a level file and in assets/sprites */
    float length, width; /* the collider, world pixels */
    float mass;          /* kg */
    float cut;           /* the front and rear zones start here, +-px along x */
    float cell_width, cell_height; /* what an atlas cell covers, world pixels */
} PC_FLEET_VEHICLE;

/* The sizes and the cut are art/render_vehicle.py's. */
extern const PC_FLEET_VEHICLE pc_fleet[PC_FLEET_KINDS];

/*
 * Other colours of the sedan, for the traffic: assets/sprites/sedan_<name>.png.
 * The first is its own, red, and has no name.
 */
#define PC_PAINTS 4
extern const char *const pc_paints[PC_PAINTS];

#endif
