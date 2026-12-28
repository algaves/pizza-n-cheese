/*
 * A street lamp or a signal with height, over its foot: the pole, the arms,
 * and the globes or the head. The numbers are DESIGN.md's, world pixels.
 */
#include "draw_prop_internal.h"

#define STRIP 6.0f /* of a pole's or an arm's width */
#define POLE_TOP 39.0f
#define ARM_TOP 45.0f
#define GLOBE_UP 48.0f
#define GLOBE_SIDE 12.0f
#define LAMP_REACH 19.5f
#define DOUBLE_REACH 16.8f
#define BEND_V 0.556f /* where a lamp's arm bends, in its picture */
#define SIGNAL_BEND_V 0.682f

static void draw_pole(PC_GRAPHICS *g, const PC_POST_PARTS *art,
                      const PC_VEC2 foot, float base, const PC_VEC2 eye)
{
    const float v[2] = {0.0f, 1.0f - base / POLE_TOP};
    PC_VEC2 points[2];

    if (base >= POLE_TOP) {
        return;
    }
    _pc_project_prop(points[0], foot, POLE_TOP, eye);
    _pc_project_prop(points[1], foot, base, eye);
    _pc_draw_strip(g, art->pole, (const PC_VEC2 *)points, v, 2, STRIP);
}

/* From the far end to the pole. */
static void draw_arm(PC_GRAPHICS *g, const PC_TEXTURE *texture,
                     const PC_VEC2 foot, float degrees, const _PC_PART *parts,
                     float bend_v, const PC_VEC2 eye)
{
    const float v[3] = {0.0f, bend_v, 1.0f};
    PC_VEC2 points[3];
    int i;

    for (i = 0; i < 3; i++) {
        _pc_project_part(points[i], foot, degrees, parts[i], eye);
    }
    _pc_draw_strip(g, texture, (const PC_VEC2 *)points, v, 3, STRIP);
}

void _pc_draw_tall_lamp(PC_GRAPHICS *g, const PC_POST_PARTS *art,
                        const PC_PROP *lamp, float base, const PC_VEC2 eye)
{
    const bool twin = lamp->kind == PC_PROP_LAMP_DOUBLE;
    const float reach = twin ? DOUBLE_REACH : LAMP_REACH;
    const int arms = twin ? 2 : 1;
    int i;

    draw_pole(g, art, lamp->foot, base, eye);
    for (i = 0; i < arms; i++) {
        const float way = i == 0 ? 1.0f : -1.0f;
        const _PC_PART parts[3] = {{0.0f, way * reach, ARM_TOP},
                                   {0.0f, way * 6.5f, ARM_TOP},
                                   {0.0f, way * -2.0f, POLE_TOP}};

        draw_arm(g, art->lamp_arm, lamp->foot, lamp->angle, parts, BEND_V,
                 eye);
    }
    for (i = 0; i < arms; i++) {
        const _PC_PART globe = {0.0f, i == 0 ? reach : -reach, 0.0f};
        PC_VEC2 ground;

        _pc_place_part(ground, lamp->foot, lamp->angle, globe);
        _pc_draw_at_height(g, art->lamp_head, ground, GLOBE_UP, GLOBE_SIDE,
                           eye);
    }
}

void _pc_draw_tall_signal(PC_GRAPHICS *g, const PC_POST_PARTS *art,
                          const PC_LIGHT *light, int lit, float base,
                          const PC_VEC2 eye)
{
    static const _PC_PART parts[3] = {{16.0f, 24.0f, ARM_TOP},
                                      {3.6f, 5.4f, ARM_TOP},
                                      {-1.1f, -1.7f, POLE_TOP}};

    draw_pole(g, art, light->foot, base, eye);
    draw_arm(g, art->signal_arm, light->foot, light->angle, parts,
             SIGNAL_BEND_V, eye);
    _pc_draw_signal_head(g, art, light->foot, light->angle, lit, eye);
}
