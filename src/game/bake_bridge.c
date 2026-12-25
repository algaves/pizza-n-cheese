/* What is over a bridge's concrete: its joints and rails. Sizes in pixels. */
#include <math.h>

#include "bake_internal.h"
#include "level_internal.h"

#define SUN 0.7071f /* the light comes from (-SUN, -SUN) */
#define JOINT_PERIOD 160.0f /* more or less: there is one at each end */
#define JOINT_HALF 3.1f
#define RAIL_SHADOW 8.0f /* on the deck, straight away from the sun */
#define RAIL_TEXELS (PC_RAILING_HEIGHT / PC_RAIL_WIDTH) /* a pixel */

static void scale(float color[3], float k)
{
    color[0] *= k;
    color[1] *= k;
    color[2] *= k;
}

/* x within a picture of that width, repeated. */
static float wrap(float x, float width)
{
    return x - width * floorf(x / width);
}

static void paint_joints(float color[3], const PC_GROUND_ART *art,
                         const PC_ROAD_HIT *road)
{
    const float length = road->bridge->to - road->bridge->from;
    const float period =
        length / fmaxf(roundf(length / JOINT_PERIOD), 1.0f);
    const float at = road->along - road->bridge->from;
    const float off = at - period * roundf(at / period);
    const float right = road->right ? road->offset : -road->offset;
    float joint[3];

    if (fabsf(off) < JOINT_HALF + 1.0f) {
        _pc_sample_part(joint, &art->pictures[PC_PICTURE_JOINT], 0, 0,
                        PC_JOINT_WIDTH, PC_JOINT_HEIGHT,
                        wrap(right * PC_TEXELS_PER_PIXEL, PC_JOINT_WIDTH),
                        PC_JOINT_HEIGHT / 2.0f + off * PC_TEXELS_PER_PIXEL);
        _pc_mix_color(color, joint, _pc_fill(fabsf(off) - JOINT_HALF));
    }
}

void _pc_paint_bridge(float color[3], const PC_GROUND_ART *art,
                      const PC_ROAD_HIT *road)
{
    /* 1 if the rail is on the sun's side of the deck, -1 on the other */
    const float facing = -(road->away[0] + road->away[1]) * SUN;

    if (road->roads > 0) {
        paint_joints(color, art, road);
        if (_pc_has_rail(road->bridge, road->right, road->along)) {
            scale(color,
                  1.0f - 0.40f * _pc_fill(-road->edge - RAIL_SHADOW * facing));
        }
        return;
    }
    _pc_sample_part(color, &art->pictures[PC_PICTURE_RAILING], 0, 0,
                    PC_RAILING_WIDTH, PC_RAILING_HEIGHT,
                    wrap(road->along * RAIL_TEXELS, PC_RAILING_WIDTH),
                    (PC_RAIL_WIDTH - road->edge) * RAIL_TEXELS);
    /* Round: the side of it that looks at the sun is lit. */
    scale(color, 1.0f + 0.30f * facing *
                            (2.0f * road->edge / PC_RAIL_WIDTH - 1.0f));
}
