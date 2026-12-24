#include "pc/node.h"

#include <math.h>

#define DEG_TO_RAD (3.14159265358979323846 / 180.0)

static void place_node(PC_NODES *n, PC_NODE *node)
{
    node->world = node->local;
    if (node->parent >= 0) {
        const PC_POSE *parent = &n->nodes[node->parent].world;
        const float angle = (float)(parent->angle * DEG_TO_RAD);
        const float cosine = cosf(angle);
        const float sine = sinf(angle);
        const float x = node->local.position[0];
        const float y = node->local.position[1];

        node->world.position[0] = parent->position[0] + x * cosine - y * sine;
        node->world.position[1] = parent->position[1] + x * sine + y * cosine;
        node->world.angle += parent->angle;
    }

    if (node->flags & PC_NODE_NEW) {
        node->previous = node->world;
        node->flags &= (uint8_t)~PC_NODE_NEW;
    }
}

void pc_begin_node_step(PC_NODES *n)
{
    for (int i = 0; i < n->used; i++) {
        n->nodes[i].previous = n->nodes[i].world;
    }
}

void pc_update_node_poses(PC_NODES *n)
{
    for (int depth = 0; depth < PC_MAX_NODE_DEPTH; depth++) {
        for (int i = 0; i < n->used; i++) {
            PC_NODE *node = &n->nodes[i];

            if ((node->flags & PC_NODE_LIVE) && node->depth == depth) {
                place_node(n, node);
            }
        }
    }
}

void pc_mix_pose(const PC_POSE *from, const PC_POSE *to, float alpha,
                 PC_POSE *out)
{
    const float turn = remainderf(to->angle - from->angle, 360.0f);

    for (int i = 0; i < 2; i++) {
        out->position[i] = from->position[i] +
                           (to->position[i] - from->position[i]) * alpha;
    }
    out->angle = from->angle + turn * alpha;
}
