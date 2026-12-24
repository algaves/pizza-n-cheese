#include "pc/handling.h"

#include <math.h>

#include <cglm/vec2.h>

#include "pc/vehicle.h"

#define GRAVITY 9.81f
/* Below this speed (m/s) slip angles are ill defined: see low_speed_blend. */
#define MIN_SLIP_SPEED 3.0f

void pc_init_handling(PC_HANDLING *h)
{
    h->pixels_per_meter = 9.0f; /* the 40 px car is about 4.4 m long */

    h->mass = 1200.0f;
    h->inertia = 1800.0f;
    h->front_axle = 1.2f;
    h->rear_axle = 1.4f;
    h->track = 1.5f;
    h->center_height = 0.5f;

    h->friction = 1.0f;
    h->front_grip = 0.88f;
    h->front_stiffness = 70000.0f;
    h->rear_stiffness = 80000.0f;

    h->engine_force = 5500.0f;
    h->engine_power = 75000.0f;
    h->brake_force = 11000.0f;
    h->max_reverse_speed = 8.0f;
    h->drag = 0.9f;
    h->rolling = 180.0f;
    h->handbrake_grip = 0.55f;

    h->max_wheel_angle = 35.0f;
    h->steer_falloff = 14.0f;
    h->steer_rate = 90.0f;
    h->steer_return = 180.0f;
}

/* Moves value toward target by at most step. */
static float approach(float value, float target, float step)
{
    if (value < target) {
        return glm_min(value + step, target);
    }

    return glm_max(value - step, target);
}

/* Sideways tire force: grows with slip and saturates at the friction limit. */
static float cornering_force(float stiffness, float slip, float limit)
{
    if (limit <= 0.0f) {
        return 0.0f;
    }

    return -limit * tanhf(stiffness * slip / limit);
}

typedef struct PC_CAR_STATE {
    float forward; /* m/s */
    float right;   /* m/s */
    float yaw;     /* rad/s, positive to the right */
} PC_CAR_STATE;

typedef struct PC_PEDALS {
    float drive; /* N on the rear wheels, signed */
    float brake; /* N opposing motion, both axles */
    float rear_lock; /* N opposing motion, locked rear wheels */
    float rear_grip; /* fraction of cornering grip */
} PC_PEDALS;

static PC_PEDALS read_pedals(const PC_HANDLING *h, float forward, int throttle,
                          bool handbrake)
{
    PC_PEDALS p = {0.0f, 0.0f, 0.0f, 1.0f};

    if (handbrake) {
        p.rear_grip = h->handbrake_grip;
        if (throttle <= 0) {
            p.rear_lock = h->friction * h->mass * GRAVITY * 0.4f;
            /* The pedal still works; the locked wheels only add to it. */
            if (throttle < 0 && forward > 0.5f) {
                p.brake = h->brake_force;
            }
            return p;
        }
    }

    if ((throttle > 0 && forward < -0.5f) ||
        (throttle < 0 && forward > 0.5f)) {
        p.brake = h->brake_force;
    } else if (throttle > 0) {
        p.drive = glm_min(h->engine_force,
                          h->engine_power / glm_max(forward, 1.0f));
    } else if (throttle < 0 && forward > -h->max_reverse_speed) {
        p.drive = -h->engine_force * 0.5f;
    }

    return p;
}

static void integrate(PC_CAR_STATE *s, const PC_HANDLING *h,
                      const PC_PEDALS *p, float wheel, float dt)
{
    const float base = h->front_axle + h->rear_axle;
    const float direction = s->forward < 0.0f ? -1.0f : 1.0f;
    const float reference = glm_max(fabsf(s->forward), MIN_SLIP_SPEED);
    /* Accelerating loads the rear axle, braking the front one. */
    const float accel = (p->drive - p->brake * direction) / h->mass;
    const float transfer = h->mass * accel * h->center_height / base;
    const float front_load =
        glm_max(h->mass * GRAVITY * h->rear_axle / base - transfer, 0.0f);
    const float rear_load =
        glm_max(h->mass * GRAVITY * h->front_axle / base + transfer, 0.0f);
    /* Less grip in front than behind: the car understeers, not spins. */
    const float front_limit = h->friction * h->front_grip * front_load;
    const float rear_limit = h->friction * rear_load;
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
        cornering_force(h->front_stiffness, front_slip, front_limit);
    const float rear =
        cornering_force(h->rear_stiffness, rear_slip, rear_side);
    const float forward_rate =
        (drive - front * sinf(wheel)) / h->mass + s->yaw * s->right;
    const float right_rate =
        (front * cosf(wheel) + rear) / h->mass - s->yaw * s->forward;
    const float yaw_rate = (h->front_axle * front * cosf(wheel) -
                            h->rear_axle * rear) / h->inertia;
    const float resist =
        (glm_min(p->brake + glm_min(p->rear_lock, rear_limit),
                 front_limit + rear_limit) +
         h->rolling +
         h->drag * s->forward * s->forward) / h->mass;

    s->forward += forward_rate * dt;
    s->right += right_rate * dt;
    s->yaw += yaw_rate * dt;
    /* Resistances slow the car down but never push it backwards. */
    s->forward = approach(s->forward, 0.0f, resist * dt);
}

/*
 * At walking pace the tires do not slip: the car follows its wheels. Blends
 * into that as the speed drops, and lets the car come to a complete stop.
 */
static void low_speed_blend(PC_CAR_STATE *s, const PC_HANDLING *h, float wheel,
                            float dt)
{
    const float speed = hypotf(s->forward, s->right);
    const float grip = 1.0f - glm_clamp((speed - 1.0f) / 4.0f, 0.0f, 1.0f);
    /* "grip" is the share taken per 1/120 s, whatever the step length. */
    const float share = 1.0f - powf(1.0f - grip, dt * 120.0f);
    const float yaw =
        s->forward * tanf(wheel) / (h->front_axle + h->rear_axle);

    s->yaw += (yaw - s->yaw) * share;
    s->right += (yaw * h->rear_axle - s->right) * share;
}

void pc_drive_vehicle(PC_VEHICLE *v, const PC_HANDLING *h, int throttle,
               bool handbrake, int steering, float dt)
{
    const float units = h->pixels_per_meter / v->ppu; /* world units per m */
    const int side = (steering > 0) - (steering < 0);
    PC_CAR_STATE s;
    PC_PEDALS p;
    float limit, wheel, turn;
    PC_VEC2 step, position;

    s.forward = v->velocity[0] / units;
    s.right = v->velocity[1] / units;
    s.yaw = (float)v->angular_velocity;

    limit = h->max_wheel_angle /
            (1.0f + fabsf(s.forward) / h->steer_falloff);
    v->steering.direction =
        approach((float)v->steering.direction, side * limit,
                 (side != 0 ? h->steer_rate : h->steer_return) * dt);
    wheel = glm_rad((float)v->steering.direction);

    p = read_pedals(h, s.forward, throttle, handbrake);
    integrate(&s, h, &p, wheel, dt);
    low_speed_blend(&s, h, wheel, dt);

    v->velocity[0] = s.forward * units;
    v->velocity[1] = s.right * units;
    v->angular_velocity = s.yaw;

    /* chassis.angle grows to the left, the yaw rate to the right. */
    turn = glm_deg(s.yaw) * dt;
    v->chassis.angle -= turn;

    glm_vec2_rotate(v->velocity, glm_rad((float)-v->chassis.angle), step);
    glm_vec2_muladds(step, dt, v->chassis.position);

    glm_vec2_scale(v->chassis.position, v->ppu, position);
    pc_set_polygon_angle(&v->collider, (float)-v->chassis.angle);
    pc_set_polygon_position(&v->collider, position);
}
