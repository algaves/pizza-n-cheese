/* What a tyre does against its ground. */
#include <math.h>

#include "pc/terrain.h"
#include "pc/tyre_slip.h"

#define GRAVITY 9.81f

const PC_SLIP_RULE pc_slip_rules[PC_TYRE_GROUNDS] = {
    [PC_TYRE_HARD] = {1.5f, 6.0f, 0.35f},
    [PC_TYRE_PLANKS] = {2.0f, 7.0f, 0.15f},
    [PC_TYRE_SAND] = {1.0f, 4.0f, 0.7f},
    [PC_TYRE_GRASS] = {1.2f, 4.0f, 0.6f},
    [PC_TYRE_CROP] = {1.2f, 4.0f, 0.6f},
    [PC_TYRE_EARTH] = {1.2f, 5.0f, 0.7f},
    [PC_TYRE_MUD] = {1.0f, 4.0f, 0.9f},
    [PC_TYRE_GRAVEL] = {1.2f, 4.0f, 0.7f},
    [PC_TYRE_ICE] = {0.6f, 3.0f, 0.6f},
    [PC_TYRE_WATER] = {1.5f, 6.0f, 0.0f},
};

PC_TYRE_GROUND pc_get_tyre_ground(const PC_LEVEL *level,
                                  const PC_ROAD_NETWORK *network, float x,
                                  float y)
{
    static const PC_TYRE_GROUND by_terrain[PC_TERRAIN_COUNT] = {
        PC_TYRE_HARD, PC_TYRE_EARTH, PC_TYRE_GRAVEL,
        PC_TYRE_GRASS, PC_TYRE_SAND, PC_TYRE_MUD,
        PC_TYRE_WATER, PC_TYRE_ICE, PC_TYRE_WATER};
    PC_SPOT spot;

    pc_get_level_spot(&spot, level, network, x, y);
    if (spot.surface == PC_SURFACE_PLANKS && !spot.bridge &&
        spot.terrain == PC_TERRAIN_ASPHALT) {
        return PC_TYRE_PLANKS;
    }
    if (spot.terrain != PC_TERRAIN_ASPHALT &&
        (spot.surface == PC_SURFACE_CROP ||
         spot.surface == PC_SURFACE_WHEAT)) {
        return PC_TYRE_CROP;
    }
    return by_terrain[spot.terrain];
}

void pc_get_tyre_slip(PC_TYRE_SLIP *out, const PC_HANDLING *h,
                      const PC_TYRE_MOTION *m, bool front, int side,
                      PC_TYRE_GROUND ground)
{
    static const PC_TERRAIN_TYPE terrain[PC_TYRE_GROUNDS] = {
        PC_TERRAIN_ASPHALT, PC_TERRAIN_ASPHALT, PC_TERRAIN_SAND,
        PC_TERRAIN_GRASS,   PC_TERRAIN_DIRT,    PC_TERRAIN_DIRT,
        PC_TERRAIN_MUD,     PC_TERRAIN_GRAVEL,  PC_TERRAIN_ICE,
        PC_TERRAIN_WATER};
    const float ax = front ? PC_FRONT_AXLE : -PC_REAR_AXLE;
    const float ay = (float)side * PC_HALF_TRACK;
    const float d = front ? m->wheel : 0.0f;
    /* The contact patch over the ground, then in the wheel's axes. */
    const float px = m->f - m->yaw * ay, py = m->r + m->yaw * ax;
    const float along = px * cosf(d) + py * sinf(d);
    const float across = -px * sinf(d) + py * cosf(d);
    const float grip = pc_get_terrain(terrain[ground])->grip;
    const bool braking = m->throttle * m->f < 0.0f && fabsf(m->f) > 0.5f;
    float slide = 0.0f;

    if (braking) { /* the wheels lock as the brake asks for all the grip */
        const float asked = h->brake_force * fabsf(m->throttle) /
                            (h->mass * GRAVITY * h->friction * grip);
        const float t = fminf(fmaxf((asked - 0.75f) / 0.25f, 0.0f), 1.0f);

        slide = along * t * t * (3.0f - 2.0f * t);
    }
    if (m->handbrake && !front) {
        slide = along;
    }
    if (!braking && !front && fabsf(m->throttle) > 0.3f && !m->handbrake) {
        slide = -copysignf(4.0f, m->throttle) * fabsf(m->throttle) / grip *
                fminf(fmaxf(1.0f - fabsf(m->f) / 5.0f, 0.0f), 1.0f);
    }
    out->slide = slide;
    out->across = hypotf(m->f, m->r) > 1.0f ? across : 0.0f;
    out->slip = hypotf(slide, out->across);
}
