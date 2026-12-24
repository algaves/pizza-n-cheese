#include "pc/body.h"

#include <math.h>

#include <cglm/util.h>

#include "pc/terrain.h"

#define GRAVITY 9.81f /* m/s^2 */

/* Used when pc_step_body gets no ground; only slide and damping matter here. */
static const PC_TERRAIN asphalt = {1.0f, 1.0f, 0.0f, 0.0f, 0.6f, 0.0f};

void pc_init_body(PC_BODY *body, PC_BODY_TYPE type, const PC_POLYGON *shape,
                  float mass)
{
    const PC_BODY zero = {0};
    float min_x = shape->x[0], max_x = shape->x[0];
    float min_y = shape->y[0], max_y = shape->y[0];
    float w, h;
    int i;

    for (i = 1; i < shape->count; i++) {
        min_x = fminf(min_x, shape->x[i]);
        max_x = fmaxf(max_x, shape->x[i]);
        min_y = fminf(min_y, shape->y[i]);
        max_y = fmaxf(max_y, shape->y[i]);
    }
    w = max_x - min_x;
    h = max_y - min_y;

    *body = zero;
    body->type = type;
    body->shape = *shape;
    body->mass = mass;
    body->restitution = 0.2f;
    body->friction = 0.5f;
    body->ground_friction = 1.0f;

    if (type == PC_BODY_DYNAMIC && mass > 0.0f) {
        const float inertia = mass * (w * w + h * h) / 12.0f;

        body->inverse_mass = 1.0f / mass;
        body->inverse_inertia = inertia > 0.0f ? 1.0f / inertia : 0.0f;
    }
}

/* Moves value toward zero by amount, without crossing it. */
static float approach_zero(float value, float amount)
{
    if (fabsf(value) <= amount) {
        return 0.0f;
    }

    return value > 0.0f ? value - amount : value + amount;
}

static void apply_forces(PC_BODY *body, const PC_TERRAIN *ground,
                         float pixels_per_meter, float dt)
{
    const float push = body->inverse_mass * pixels_per_meter * dt;
    const float drop = ground->slide * body->ground_friction * GRAVITY *
                       pixels_per_meter * dt;
    const float decay = expf(-ground->damping * dt);
    float speed, scale;

    body->velocity[0] += body->force[0] * push;
    body->velocity[1] += body->force[1] * push;

    speed = hypotf(body->velocity[0], body->velocity[1]);
    scale = speed > drop ? (speed - drop) / speed * decay : 0.0f;
    if (speed * scale > PC_MAX_BODY_SPEED) {
        scale = PC_MAX_BODY_SPEED / speed;
    }
    body->velocity[0] *= scale;
    body->velocity[1] *= scale;

    /* drop / radius of gyration; massless bodies have no radius. */
    if (body->inverse_mass > 0.0f) {
        body->angular_velocity = approach_zero(
            body->angular_velocity,
            drop * sqrtf(body->inverse_inertia / body->inverse_mass));
    }
    body->angular_velocity *= decay;
}

void pc_step_body(PC_BODY *body, const PC_TERRAIN *ground,
                  float pixels_per_meter, float dt)
{
    PC_VEC2 offset;

    if (body->type == PC_BODY_STATIC) {
        return;
    }
    if (body->type == PC_BODY_DYNAMIC) {
        apply_forces(body, ground ? ground : &asphalt, pixels_per_meter, dt);
    }

    offset[0] = body->velocity[0] * dt;
    offset[1] = body->velocity[1] * dt;
    pc_translate_polygon(&body->shape, offset);
    pc_set_polygon_angle(&body->shape,
                         body->shape.angle +
                             glm_deg(body->angular_velocity) * dt);
}

void pc_get_body_point_velocity(const PC_BODY *body, const PC_VEC2 point,
                                PC_VEC2 velocity)
{
    const float rx = point[0] - body->shape.center[0];
    const float ry = point[1] - body->shape.center[1];

    velocity[0] = body->velocity[0] - body->angular_velocity * ry;
    velocity[1] = body->velocity[1] + body->angular_velocity * rx;
}
