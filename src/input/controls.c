#include "pc/controls.h"

#include <math.h>

#define PC_STICK_DEAD_ZONE 0.15f
#define PC_TRIGGER_DEAD_ZONE 0.05f
#define PC_STEERING_EXPO 0.35f

float pc_apply_dead_zone(float value, float dead_zone)
{
    float magnitude = fabsf(value);
    float out;

    if (magnitude <= dead_zone)
        return 0.0f;

    out = (magnitude - dead_zone) / (1.0f - dead_zone);
    if (out > 1.0f)
        out = 1.0f;

    return value < 0.0f ? -out : out;
}

float pc_apply_response_curve(float value, float expo)
{
    return value * (1.0f - expo) + expo * value * value * value;
}

void pc_combine_controls(PC_CONTROLS *out, const PC_CONTROLS *a,
                         const PC_CONTROLS *b)
{
    PC_CONTROLS combined;

    combined.throttle = fabsf(a->throttle) >= fabsf(b->throttle) ? a->throttle
                                                                 : b->throttle;
    combined.steering = fabsf(a->steering) >= fabsf(b->steering) ? a->steering
                                                                 : b->steering;
    combined.handbrake = a->handbrake || b->handbrake;
    combined.zoom = fabsf(a->zoom) >= fabsf(b->zoom) ? a->zoom : b->zoom;
    combined.horn = a->horn || b->horn;
    {
        const PC_CONTROLS *walks = hypotf(a->walk_x, a->walk_y) >=
                                           hypotf(b->walk_x, b->walk_y)
                                       ? a
                                       : b;

        combined.walk_x = walks->walk_x;
        combined.walk_y = walks->walk_y;
    }
    combined.sprint = a->sprint || b->sprint;
    *out = combined;
}

void pc_map_gamepad(PC_CONTROLS *out, const PC_GAMEPAD_STATE *pad)
{
    float accelerator =
        pc_apply_dead_zone(pad->accelerator, PC_TRIGGER_DEAD_ZONE);
    float brake = pc_apply_dead_zone(pad->brake, PC_TRIGGER_DEAD_ZONE);
    float throttle = accelerator - brake;
    float steering = pc_apply_response_curve(
        pc_apply_dead_zone(pad->steer, PC_STICK_DEAD_ZONE), PC_STEERING_EXPO);
    bool handbrake = pad->handbrake;
    float zoom = pc_apply_dead_zone(pad->zoom, PC_STICK_DEAD_ZONE);

    /* A negative trigger reading is out of spec; keep throttle in range. */
    if (throttle > 1.0f)
        throttle = 1.0f;
    if (throttle < -1.0f)
        throttle = -1.0f;

    out->throttle = throttle;
    out->steering = steering;
    out->handbrake = handbrake;
    out->zoom = zoom;
    out->horn = pad->horn;
    out->sprint = pad->sprint;
    {
        const float length = hypotf(pad->walk_x, pad->walk_y);
        const float kept = pc_apply_dead_zone(length, PC_STICK_DEAD_ZONE);
        const float scale = kept > 0.0f ? kept / length : 0.0f;

        out->walk_x = pad->walk_x * scale;
        out->walk_y = pad->walk_y * scale;
    }
}
