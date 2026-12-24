#include "pc/response.h"

#include <cglm/vec2.h>

#include "pc/vehicle.h"

static void displace(PC_VEHICLE *v, PC_VEC2 move)
{
    pc_translate_polygon(&v->collider, move);
    glm_vec2_muladds(move, 1.0f / v->ppu, v->chassis.position);
}

void pc_slide_vehicle(PC_VEHICLE *v, PC_VEC2 move)
{
    displace(v, move);
    v->motor.acceleration *= -0.25;
    glm_vec2_scale(v->velocity, -0.35f, v->velocity);
}

void pc_bounce_vehicle(PC_VEHICLE *v, PC_VEC2 move)
{
    displace(v, move);
    glm_vec2_scale(v->velocity, -0.35f, v->velocity);
}

void pc_push_vehicle(PC_VEHICLE *v, PC_POLYGON *other, PC_VEC2 move)
{
    PC_VEC2 opposite;

    displace(v, move);
    v->motor.acceleration *= 0.05;
    glm_vec2_negate_to(move, opposite);
    pc_translate_polygon(other, opposite);
    glm_vec2_scale(v->velocity, 0.95f, v->velocity);
}

/*
 * Scales the velocity component going into the surface whose outward normal is
 * move by "keep", and the component along it by "along".
 */
static void deflect(PC_VEHICLE *v, PC_VEC2 move, float keep, float along)
{
    const float heading = glm_rad((float)-v->chassis.angle);
    PC_VEC2 normal, velocity, normal_part;
    float into;

    if (glm_vec2_norm2(move) == 0.0f) {
        return;
    }
    glm_vec2_normalize_to(move, normal);
    glm_vec2_rotate(v->velocity, heading, velocity); /* to world axes */

    into = glm_vec2_dot(velocity, normal);
    if (into >= 0.0f) {
        return; /* already moving away */
    }

    glm_vec2_scale(normal, into, normal_part);
    glm_vec2_sub(velocity, normal_part, velocity);
    glm_vec2_scale(velocity, along, velocity);
    glm_vec2_muladds(normal_part, keep, velocity);
    glm_vec2_rotate(velocity, -heading, v->velocity);
}

void pc_collide_vehicle_wall(PC_VEHICLE *v, PC_VEC2 move, float restitution)
{
    displace(v, move);
    deflect(v, move, -restitution, 0.99f);
    v->angular_velocity *= 0.9;
}

void pc_shove_vehicle(PC_VEHICLE *v, PC_POLYGON *other, PC_VEC2 move)
{
    PC_VEC2 opposite;

    glm_vec2_negate_to(move, opposite);
    pc_translate_polygon(other, opposite);
    /* Applied on every step of contact, hence close to 1. */
    deflect(v, move, 0.99f, 1.0f);
}
