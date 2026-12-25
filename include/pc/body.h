/*
 * Rigid bodies. Units: pixels, pixels per second, kg and radians per second,
 * in screen axes (y down). A body's angle is shape.angle, in degrees, and a
 * positive angle or angular velocity turns +x toward +y. The velocity of a
 * point at offset r from the center is (vx - w * ry, vy + w * rx).
 *
 * Rotate a body's shape only with
 * pc_set_polygon_angle(&shape, shape.angle + degrees(angular_velocity) * dt),
 * never with pc_rotate_polygon, which turns the other way.
 */
#ifndef PC_BODY_H
#define PC_BODY_H

#include "pc/polygon.h"
#include "pc/types.h"

/* pc_find_contacts takes more, but works out their circles again and again. */
#define PC_MAX_BODIES 160
#define PC_MAX_BODY_SPEED 540.0f /* pixels/s, to prevent tunneling */

typedef enum PC_BODY_TYPE {
    PC_BODY_STATIC,    /* never moves */
    PC_BODY_KINEMATIC, /* moves at its velocity, unaffected by hits */
    PC_BODY_DYNAMIC
} PC_BODY_TYPE;

/* PC_BODY is declared in pc/types.h. */
struct PC_BODY {
    PC_BODY_TYPE type;
    PC_POLYGON shape; /* shape.center is the center of mass */
    PC_VEC2 velocity;
    float angular_velocity;
    PC_VEC2 force;    /* constant push, N */
    float mass;
    float inverse_mass;    /* 0 unless dynamic */
    float inverse_inertia; /* 0 unless dynamic; units 1/(kg px^2) */
    float restitution;     /* 0 to 0.7; higher can add energy in the solver */
    float friction;        /* against other bodies */
    float ground_friction; /* scales the terrain's slide; 0 glides */
};

/*
 * Sets the shape and mass; inertia is mass * (w^2 + h^2) / 12, with w and h
 * the axis aligned extent in pixels of the shape as passed (so initialize
 * before rotating). Bodies that are not dynamic, or have mass <= 0, get zero
 * inverses. Velocities and force start at zero, restitution 0.2, friction 0.5
 * and ground_friction 1.
 */
void pc_init_body(PC_BODY *body, PC_BODY_TYPE type, const PC_POLYGON *shape,
                  float mass);

/*
 * Moves a body dt seconds. ground may be NULL (asphalt). For dynamic bodies:
 *   velocity += force * inverse_mass * pixels_per_meter * dt;
 *   speed drops by slide * ground_friction * 9.81 * pixels_per_meter * dt;
 *   |angular_velocity| drops by that same amount divided by the radius of
 *   gyration, sqrt(inverse_mass / inverse_inertia);
 *   both are then scaled by exp(-damping * dt);
 *   speed is clamped to PC_MAX_BODY_SPEED.
 * Resistances never reverse the motion. Kinematic bodies only move at their
 * velocities; static bodies do nothing.
 */
void pc_step_body(PC_BODY *body, const PC_TERRAIN *ground,
                  float pixels_per_meter, float dt);

/* Velocity of the body at a world point. */
void pc_get_body_point_velocity(const PC_BODY *body, const PC_VEC2 point,
                                PC_VEC2 velocity);

#endif
