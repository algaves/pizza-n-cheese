/* What sets the delivery vehicles apart; the mass is in pc_fleet. No SDL. */
#ifndef PC_VAN_H
#define PC_VAN_H

#include "pc/world.h"

typedef struct PC_VAN {
    int pizzas;          /* that it carries */
    float engine_force;  /* N */
    float engine_power;  /* W */
    float drag;          /* N per (m/s)^2 */
    float friction;      /* of the tires */
    float center_height; /* m */
    float tank_seconds;  /* that a tank lasts at full throttle */
    float armour; /* times the change of speed of a hit; less is tougher */
    int price;    /* paid for each pizza in time, before the tip */
} PC_VAN;

/* La Bola's for a kind that is not a delivery vehicle. */
const PC_VAN *pc_get_van(PC_FLEET_KIND kind);

/*
 * Makes the player drive that kind, standing where the van is; aboard a boat,
 * it is the van that waits. Its damage and the fuel stay as they are. False,
 * and nothing changes, if it is not a delivery vehicle.
 */
bool pc_set_player_van(PC_PLAYER *p, PC_FLEET_KIND kind);

#endif
