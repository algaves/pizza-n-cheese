/* When a cone falls, and which way it then lies. */
#include <math.h>

#include "pc/solids.h"
#include "pc/timestep.h"

#define DEG_TO_RAD 0.017453293f
#define FALL_SPEED 18.0f /* px/s: slower, it slides standing */
#define ROLL_SPEED 5.0f
#define JUMP 20.0f     /* px in a step: it was put there */
#define MOST_SLID 0.6f /* px in a step, or the pictures flicker */

void pc_init_cone(PC_CONE *cone, const PC_BODY *body)
{
    *cone = (PC_CONE){
        .at = {body->shape.center[0], body->shape.center[1]}};
}

void pc_step_cone(PC_CONE *cone, const PC_BODY *body)
{
    const float vx = body->velocity[0], vy = body->velocity[1];
    float heading, across;

    if (hypotf(body->shape.center[0] - cone->at[0],
               body->shape.center[1] - cone->at[1]) > JUMP) {
        pc_init_cone(cone, body);
        return;
    }
    cone->at[0] = body->shape.center[0];
    cone->at[1] = body->shape.center[1];
    if (!cone->fallen) {
        if (hypotf(vx, vy) > FALL_SPEED) {
            /* Over the side of its base nearest to the way it goes. */
            const float course = atan2f(vy, vx) / DEG_TO_RAD;

            cone->fallen = true;
            cone->turn =
                90.0f *
                floorf((course - body->shape.angle) / 90.0f + 0.5f);
        }
        return;
    }
    if (cone->steps < PC_CONE_FALL_STEPS) {
        cone->steps++;
    }
    heading = (body->shape.angle + cone->turn) * DEG_TO_RAD;
    across = fabsf(vy * cosf(heading) - vx * sinf(heading)) * (float)PC_STEP_MS /
             1000.0f;
    cone->slid = fmodf(cone->slid + fminf(across, MOST_SLID), 10.0f);
}

PC_CONE_POSE pc_get_cone_pose(const PC_CONE *cone, float speed,
                              float distance)
{
    if (cone->steps <= 10) {
        return PC_CONE_FALLING_28;
    }
    if (cone->steps <= 18) {
        return PC_CONE_FALLING_56;
    }
    if (cone->steps < PC_CONE_FALL_STEPS) {
        return PC_CONE_FALLING_84;
    }
    if (speed > ROLL_SPEED && cone->slid >= 2.5f && cone->slid <= 7.5f) {
        return PC_CONE_ROLLING;
    }
    return distance < 140.0f ? PC_CONE_LYING_NEAR : PC_CONE_LYING_FAR;
}
