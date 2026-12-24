#include "pc/node.h"

#include <stddef.h>

/*
 * Sets flag on a node and its descendants. Only live slots have a parent to
 * walk: in a free slot that field links the free list.
 */
static void flag_subtree(PC_NODES *n, PC_NODE_ID id, uint8_t flag)
{
    if (pc_get_node(n, id) == NULL) {
        return;
    }

    const int root = (int)(id & 0xffff);

    for (int i = 0; i < n->used; i++) {
        int at = i;

        if (!(n->nodes[i].flags & PC_NODE_LIVE)) {
            continue;
        }
        while (at >= 0 && at != root) {
            at = n->nodes[at].parent;
        }
        if (at == root) {
            n->nodes[i].flags |= flag;
        }
    }
}

void pc_init_nodes(PC_NODES *n)
{
    for (int i = 0; i < PC_MAX_NODES; i++) {
        n->nodes[i].flags = 0; /* the generation stays */
    }
    n->used = 0;
    n->free_head = -1;
}

PC_NODE_ID pc_create_node(PC_NODES *n, PC_NODE_ID parent, int kind)
{
    const PC_NODE *above = pc_get_node(n, parent);
    int index;

    if (parent != PC_NO_NODE &&
        (above == NULL || above->depth + 1 >= PC_MAX_NODE_DEPTH)) {
        return PC_NO_NODE;
    }

    if (n->free_head >= 0) {
        index = n->free_head;
        n->free_head = n->nodes[index].parent;
    } else if (n->used < PC_MAX_NODES) {
        index = n->used++;
    } else {
        return PC_NO_NODE;
    }

    PC_NODE *node = &n->nodes[index];
    uint16_t generation = (uint16_t)(node->generation + 1);

    if (generation == 0) {
        generation = 1;
    }
    *node = (PC_NODE){
        .generation = generation,
        .parent = (int16_t)(above != NULL ? (int)(parent & 0xffff) : -1),
        .kind = (uint8_t)kind,
        .flags = PC_NODE_LIVE | PC_NODE_NEW,
        .depth = (uint8_t)(above != NULL ? above->depth + 1 : 0),
    };

    return (PC_NODE_ID)index | (PC_NODE_ID)generation << 16;
}

void pc_destroy_node(PC_NODES *n, PC_NODE_ID id)
{
    flag_subtree(n, id, PC_NODE_DYING);
}

PC_NODE *pc_get_node(PC_NODES *n, PC_NODE_ID id)
{
    const uint32_t index = id & 0xffff;

    if (index >= PC_MAX_NODES) {
        return NULL;
    }

    PC_NODE *node = &n->nodes[index];

    if ((node->flags & (PC_NODE_LIVE | PC_NODE_DYING)) != PC_NODE_LIVE ||
        node->generation != id >> 16) {
        return NULL;
    }

    return node;
}

int pc_flush_nodes(PC_NODES *n)
{
    int freed = 0;

    for (int i = 0; i < n->used; i++) {
        PC_NODE *node = &n->nodes[i];

        if (node->flags & PC_NODE_DYING) {
            node->flags = 0;
            node->parent = n->free_head;
            n->free_head = (int16_t)i;
            freed++;
        }
    }

    return freed;
}

void pc_snap_node(PC_NODES *n, PC_NODE_ID id)
{
    /* The descendants jump along with it. */
    flag_subtree(n, id, PC_NODE_NEW);
}
