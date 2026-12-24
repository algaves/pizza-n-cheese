/* The kinds of vehicle that can stand parked in a level. No SDL. */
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
} PC_FLEET_VEHICLE;

/* The sizes are art/render_vehicle.py's. */
extern const PC_FLEET_VEHICLE pc_fleet[PC_FLEET_KINDS];

#endif
