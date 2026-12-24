/*
 * A fixed pool of nodes with parent links, addressed by handles that go stale
 * when their node is freed. Plain data: a copy is a snapshot. No SDL.
 */
#ifndef PC_NODE_H
#define PC_NODE_H

#include <stdint.h>

#include "pc/types.h"

#define PC_MAX_NODES 512
#define PC_MAX_NODE_DEPTH 4
/* Never a live node: generations start at 1 and skip 0 when they wrap. */
#define PC_NO_NODE 0u

typedef uint32_t PC_NODE_ID; /* index | generation << 16 */

/*
 * Angles are in degrees; positive turns x toward y, as pc_rotate_transform. A
 * child's world position is its parent's plus the local position rotated by
 * the parent's angle, and angles add.
 */
typedef struct PC_POSE {
    PC_VEC2 position;
    float angle;
} PC_POSE;

enum {
    PC_NODE_LIVE = 1,
    PC_NODE_HIDDEN = 2,
    PC_NODE_DYING = 4,
    PC_NODE_NEW = 8 /* no previous pose yet: nothing to blend from */
};

typedef struct PC_NODE {
    PC_POSE local;    /* relative to the parent; write this one */
    PC_POSE world;    /* computed by pc_update_node_poses */
    PC_POSE previous; /* world one step ago */
    uint16_t generation;
    int16_t parent; /* index, -1 for roots */
    int16_t link;   /* index into the kind's own data */
    uint8_t kind, layer, flags, depth;
} PC_NODE;

typedef struct PC_NODES {
    PC_NODE nodes[PC_MAX_NODES];
    int16_t used;      /* slots ever taken */
    int16_t free_head; /* freed slots, linked through parent; -1 if none */
} PC_NODES;

/*
 * Forgets every node; handles from before stay stale, because generations are
 * kept. Zero *n once before its first use (static storage is enough).
 */
void pc_init_nodes(PC_NODES *n);
/*
 * PC_NO_NODE when the pool is full, the parent is stale or the depth limit is
 * reached (a root has depth 0; the deepest is PC_MAX_NODE_DEPTH - 1). parent
 * is PC_NO_NODE for a root. The node starts as PC_NODE_LIVE | PC_NODE_NEW.
 */
PC_NODE_ID pc_create_node(PC_NODES *n, PC_NODE_ID parent, int kind);
/* Marks the node and its descendants; pc_flush_nodes frees them. */
void pc_destroy_node(PC_NODES *n, PC_NODE_ID id);
/* NULL if stale or dying. Do not keep the pointer across a step. */
PC_NODE *pc_get_node(PC_NODES *n, PC_NODE_ID id);
int pc_flush_nodes(PC_NODES *n); /* returns how many were freed */

void pc_begin_node_step(PC_NODES *n);   /* previous = world */
/*
 * local -> world, parents before children (slot order says nothing). A NEW
 * node also gets previous = world, and the flag is cleared.
 */
void pc_update_node_poses(PC_NODES *n);
/* After a teleport: do not blend from the old place. Sets PC_NODE_NEW. */
void pc_snap_node(PC_NODES *n, PC_NODE_ID id);

/*
 * Indices of the visible nodes by layer, then index. Visible: live, not dying,
 * and neither it nor an ancestor hidden. Returns how many were written, at
 * most max.
 */
int pc_sort_nodes(const PC_NODES *n, uint16_t *order, int max);
/* Blends two poses, the angle along its shorter arc. */
void pc_mix_pose(const PC_POSE *from, const PC_POSE *to, float alpha,
                 PC_POSE *out);

#endif
