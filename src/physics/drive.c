#include "pc/handling.h"

#include <math.h>
#include <stddef.h>

#include <cglm/vec2.h>

#include "pc/ground.h"
#include "pc/vehicle.h"

#include "drive_internal.h"

void pc_drive_vehicle(PC_VEHICLE *v, const PC_HANDLING *h, int throttle,
               bool handbrake, int steering, float dt)
{
    const PC_CONTROLS controls = {
        .throttle = (float)((throttle > 0) - (throttle < 0)),
        .steering = (float)((steering > 0) - (steering < 0)),
        .handbrake = handbrake
    };

    pc_drive_vehicle_on(v, h, NULL, &controls, dt);
}

void pc_drive_vehicle_on(PC_VEHICLE *v, const PC_HANDLING *h,
                         const PC_GROUND *ground, const PC_CONTROLS *controls,
                         float dt)
{
    const float units = h->pixels_per_meter / v->ppu; /* world units per m */
    PC_GROUND asphalt;
    _PC_CAR_STATE s;
    _PC_PEDALS p;
    _PC_SPARE_GRIP spare;
    float limit, wheel, turn;
    PC_VEC2 step, position;

    if (ground == NULL) {
        pc_init_ground(&asphalt);
        ground = &asphalt;
    }

    s.forward = v->velocity[0] / units;
    s.right = v->velocity[1] / units;
    s.yaw = (float)v->angular_velocity;

    limit = h->max_wheel_angle /
            (1.0f + fabsf(s.forward) / h->steer_falloff);
    v->steering.direction =
        _pc_approach((float)v->steering.direction, controls->steering * limit,
                     (controls->steering != 0.0f ? h->steer_rate
                                                 : h->steer_return) * dt);
    wheel = glm_rad((float)v->steering.direction);

    p = _pc_read_pedals(h, s.forward, controls->throttle, controls->handbrake);
    spare = _pc_integrate(&s, h, ground, &p, wheel, dt);
    if (v->knock > 0.0f) {
        v->knock = glm_max(v->knock - dt, 0.0f);
    } else {
        _pc_low_speed_blend(&s, h, ground, spare, wheel, dt);
    }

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
