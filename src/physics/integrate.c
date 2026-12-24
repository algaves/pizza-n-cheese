#include "drive_internal.h"

#include <math.h>

#include <cglm/util.h>

/* Below this speed (m/s) slip angles are ill defined: see
 * _pc_low_speed_blend. */
#define MIN_SLIP_SPEED 3.0f
/* Share of the rear traction that soft ground may take: the car never gets
 * stuck, even with the front axle on sand and the rear one on ice. */
#define MAX_ROLLING_SHARE 0.6f

float _pc_approach(float value, float target, float step)
{
    if (value < target) {
        return glm_min(value + step, target);
    }

    return glm_max(value - step, target);
}

_PC_SPARE_GRIP _pc_integrate(_PC_CAR_STATE *s, const PC_HANDLING *h,
                             const PC_GROUND *g, const _PC_PEDALS *p,
                             float wheel, float dt)
{
    const float base = h->front_axle + h->rear_axle;
    const float direction = s->forward < 0.0f ? -1.0f : 1.0f;
    const float reference = glm_max(fabsf(s->forward), MIN_SLIP_SPEED);
    /* Accelerating loads the rear axle, braking the front one. */
    const float accel = (p->drive - p->brake * direction) / h->mass;
    /* Tires that slip push less, so they also transfer less. */
    const float transfer = h->mass * accel * h->center_height / base *
                           glm_min(0.5f * (g->grip[0] + g->grip[1]), 1.0f);
    const float front_load =
        glm_max(h->mass * _PC_GRAVITY * h->rear_axle / base - transfer, 0.0f);
    const float rear_load =
        glm_max(h->mass * _PC_GRAVITY * h->front_axle / base + transfer, 0.0f);
    /* Less grip in front than behind: the car understeers, not spins. */
    const float front_limit = h->friction * h->front_grip *
                              front_load * g->grip[0];
    const float rear_limit = h->friction * rear_load * g->grip[1];
    const float drive = glm_clamp(p->drive, -rear_limit, rear_limit);
    /* Friction circle: grip spent on driving is not available to corner. */
    const float rear_side =
        sqrtf(glm_max(rear_limit * rear_limit - drive * drive * 0.8f, 0.0f)) *
        p->rear_grip;
    const float front_slip =
        atan2f(s->right + h->front_axle * s->yaw, reference) -
        /* A wheel that is not rolling cannot push the car sideways. */
        wheel * direction *
            glm_min(fabsf(s->forward) / MIN_SLIP_SPEED, 1.0f);
    const float rear_slip =
        atan2f(s->right - h->rear_axle * s->yaw, reference);
    const float front =
        _pc_cornering_force(h->front_stiffness * g->stiffness[0], front_slip,
                            front_limit);
    const float rear =
        _pc_cornering_force(h->rear_stiffness * g->stiffness[1], rear_slip,
                            rear_side);
    const float forward_rate =
        (drive - front * sinf(wheel)) / h->mass + s->yaw * s->right;
    const float right_rate =
        (front * cosf(wheel) + rear) / h->mass - s->yaw * s->forward;
    const float yaw_rate = (h->front_axle * front * cosf(wheel) -
                            h->rear_axle * rear) / h->inertia;
    const float rolling =
        glm_min(g->rolling[0] * front_load + g->rolling[1] * rear_load,
                MAX_ROLLING_SHARE * rear_limit);
    const _PC_SPARE_GRIP spare = {front_limit - fabsf(front),
                                  rear_side - fabsf(rear)};
    const float resist =
        (glm_min(p->brake + glm_min(p->rear_lock, rear_limit),
                 front_limit + rear_limit) +
         h->rolling + rolling +
         (h->drag + g->drag) * s->forward * s->forward) / h->mass;

    s->forward += forward_rate * dt;
    s->right += right_rate * dt;
    s->yaw += yaw_rate * dt;
    /* Resistances slow the car down but never push it backwards. */
    s->forward = _pc_approach(s->forward, 0.0f, resist * dt);

    return spare;
}

/*
 * At walking pace the tires do not slip: the car follows its wheels. Blends
 * into that as the speed drops, and lets the car come to a complete stop. On
 * loose ground each axle only gets the grip it has to spare.
 */
void _pc_low_speed_blend(_PC_CAR_STATE *s, const PC_HANDLING *h,
                         const PC_GROUND *g, _PC_SPARE_GRIP spare,
                         float wheel, float dt)
{
    const float speed = hypotf(s->forward, s->right);
    const float grip = 1.0f - glm_clamp((speed - 1.0f) / 4.0f, 0.0f, 1.0f);
    /* "grip" is the share taken per 1/120 s, whatever the step length. */
    const float share = 1.0f - powf(1.0f - grip, dt * 120.0f);
    const float base = h->front_axle + h->rear_axle;
    const float yaw = s->forward * tanf(wheel) / base;
    float yaw_change = (yaw - s->yaw) * share;
    float right_change = (yaw * h->rear_axle - s->right) * share;

    if (g->grip[0] < 1.0f || g->grip[1] < 1.0f) {
        /* The same change as a sideways impulse (N s) on each axle. */
        float front = (h->rear_axle * h->mass * right_change +
                       h->inertia * yaw_change) / base;
        float rear = (h->front_axle * h->mass * right_change -
                      h->inertia * yaw_change) / base;

        if (g->grip[0] < 1.0f) {
            front = glm_clamp(front, -spare.front * dt, spare.front * dt);
        }
        if (g->grip[1] < 1.0f) {
            rear = glm_clamp(rear, -spare.rear * dt, spare.rear * dt);
        }
        right_change = (front + rear) / h->mass;
        yaw_change = (h->front_axle * front - h->rear_axle * rear) /
                     h->inertia;
    }

    s->yaw += yaw_change;
    s->right += right_change;
}
