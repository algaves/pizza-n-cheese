/*
 * A player of a world: what is his alone. The rest is everyone's, in PC_WORLD
 * (pc/world.h), whose players[] has them. No SDL.
 */
#ifndef PC_PLAYER_H
#define PC_PLAYER_H

#include <stdbool.h>

#include "pc/camera.h"
#include "pc/damage.h"
#include "pc/delivery.h"
#include "pc/events.h"
#include "pc/handling.h"
#include "pc/polygon.h"
#include "pc/vehicle.h"
#include "pc/walker.h"

#define PC_MAX_PLAYERS 4

typedef struct PC_PLAYER {
    PC_VEHICLE car;
    PC_HANDLING handling;
    PC_DAMAGE car_damage;
    /* Prototype: see pc/heights.h. Of all vehicles only a player's falls. */
    float car_z, car_vz;
    float throttle; /* in the last step */
    float fuel; /* 0 empty, and then the car only crawls, to 1 full */
    PC_POLYGON sensor; /* follows the car and detects what is ahead */
    bool sensor_hit;
    /* What the car touches, however lightly. */
    bool touching; /* in the last step */
    PC_HIT touch;  /* the contact along which it moves fastest; as measured */
    /*
     * The car sinks after PC_SINK_STEPS with its middle in the sea, and is put
     * back on a road. The view jumps with it. sunk also tells of the same jump
     * when it is towed to a garage.
     */
    int sea_steps; /* in it, without a break */
    bool sunk;     /* in the last step */
    /*
     * The water power-up: the van floats and does not sink. An item gives it
     * for sail_steps, which count down; with none it does not end.
     */
    bool sails;
    int sail_steps;
    int aboard;      /* the boat that he drives, + 1; 0: none */
    PC_HANDLING van; /* his handling on land, while he is aboard */
    PC_WALKER walker;
    /* In the last step he took a parked van, and his went where it was. */
    bool swapped;
    PC_CAMERA view;
    PC_DELIVERY delivery; /* his round: orders, oven, boxes in the air, money */
    PC_WANTED wanted;
} PC_PLAYER;

#endif
