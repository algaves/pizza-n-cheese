#include "pc/ground.h"

#include <cglm/util.h>

#include "pc/handling.h"
#include "pc/terrain.h"
#include "pc/vehicle.h"

void pc_init_ground(PC_GROUND *ground)
{
    *ground = (PC_GROUND){{1.0f, 1.0f}, {1.0f, 1.0f}, {0.0f, 0.0f}, 0.0f};
}

void pc_sample_ground(PC_GROUND *ground, const PC_VEHICLE *v,
                      const PC_HANDLING *h, const PC_TERRAIN_MAP *map)
{
    const float angle = glm_rad(v->collider.angle);
    const float fx = cosf(angle) * h->pixels_per_meter;
    const float fy = sinf(angle) * h->pixels_per_meter;
    const float axles[2] = {h->front_axle, -h->rear_axle};
    int i, side;

    *ground = (PC_GROUND){{0.0f, 0.0f}, {0.0f, 0.0f}, {0.0f, 0.0f}, 0.0f};

    for (i = 0; i < 2; i++) {
        for (side = -1; side <= 1; side += 2) {
            const float out = side * h->track * 0.5f;
            const PC_TERRAIN *t = pc_get_terrain(pc_get_terrain_at(
                map, v->collider.center[0] + fx * axles[i] - fy * out,
                v->collider.center[1] + fy * axles[i] + fx * out));

            ground->grip[i] += 0.5f * t->grip;
            ground->stiffness[i] += 0.5f * t->stiffness;
            ground->rolling[i] += 0.5f * t->rolling;
            ground->drag += 0.25f * t->drag;
        }
    }
}
