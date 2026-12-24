#include "pc/vehicle_body.h"

#include <math.h>

#include <cglm/vec2.h>

#include "pc/body.h"
#include "pc/handling.h"
#include "pc/vehicle.h"

#define KNOCK_TIME 0.5f /* s */
#define KNOCK_SPEED 0.25f /* m/s or rad/s: leaning on a box stays below */

void pc_load_vehicle_body(PC_BODY *body, const PC_VEHICLE *v,
                          const PC_HANDLING *h)
{
    const float scale = h->pixels_per_meter;
    PC_VEC2 velocity = {v->velocity[0], v->velocity[1]};

    pc_init_body(body, PC_BODY_DYNAMIC, &v->collider, h->mass);
    body->inverse_inertia = 1.0f / (h->inertia * scale * scale);

    glm_vec2_rotate(velocity, glm_rad((float)-v->chassis.angle), velocity);
    glm_vec2_scale(velocity, v->ppu, body->velocity);
    body->angular_velocity = (float)v->angular_velocity;
}

void pc_store_vehicle_body(const PC_BODY *solved, const PC_BODY *loaded,
                           PC_VEHICLE *v, const PC_HANDLING *h)
{
    const PC_POLYGON *to = &solved->shape;
    const PC_POLYGON *from = &loaded->shape;
    const bool turned = to->angle != from->angle;
    const bool moved = to->center[0] != from->center[0] ||
                       to->center[1] != from->center[1];
    const bool hit = solved->velocity[0] != loaded->velocity[0] ||
                     solved->velocity[1] != loaded->velocity[1] ||
                     solved->angular_velocity != loaded->angular_velocity;

    /* Guarded: even a null rotation or translation can change some bits. */
    if (turned) {
        /* chassis.angle grows to the left, the body's to the right. */
        v->chassis.angle -= (double)to->angle - from->angle;
        pc_set_polygon_angle(&v->collider, (float)-v->chassis.angle);
    }
    if (moved) {
        PC_VEC2 position;

        v->chassis.position[0] += (to->center[0] - from->center[0]) / v->ppu;
        v->chassis.position[1] += (to->center[1] - from->center[1]) / v->ppu;
        glm_vec2_scale(v->chassis.position, v->ppu, position);
        pc_set_polygon_position(&v->collider, position);
    }
    if (hit || turned) { /* a turn changes which part of it is forward */
        PC_VEC2 velocity = {solved->velocity[0], solved->velocity[1]};

        glm_vec2_rotate(velocity, glm_rad((float)v->chassis.angle), velocity);
        glm_vec2_scale(velocity, 1.0f / v->ppu, v->velocity);
    }
    if (hit) {
        v->angular_velocity = solved->angular_velocity;
        /* A hit in progress stays one, or a steady push loses its yaw. */
        if (v->knock > 0.0f ||
            hypotf(solved->velocity[0] - loaded->velocity[0],
                   solved->velocity[1] - loaded->velocity[1]) >
                KNOCK_SPEED * h->pixels_per_meter ||
            fabsf(solved->angular_velocity - loaded->angular_velocity) >
                KNOCK_SPEED) {
            v->knock = KNOCK_TIME;
        }
    }
}
