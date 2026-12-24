#include "pc/node.h"

#include <stdbool.h>

static bool is_visible(const PC_NODES *n, int index)
{
    if ((n->nodes[index].flags & (PC_NODE_LIVE | PC_NODE_DYING)) !=
        PC_NODE_LIVE) {
        return false;
    }
    for (int i = index; i >= 0; i = n->nodes[i].parent) {
        if (n->nodes[i].flags & PC_NODE_HIDDEN) {
            return false;
        }
    }

    return true;
}

/* A counting sort: stable, so equal layers stay in index order. */
int pc_sort_nodes(const PC_NODES *n, uint16_t *order, int max)
{
    uint16_t visible[PC_MAX_NODES];
    int start[UINT8_MAX + 2] = {0}; /* where each layer begins in order */
    int count = 0;

    for (int i = 0; i < n->used; i++) {
        if (is_visible(n, i)) {
            visible[count++] = (uint16_t)i;
            start[n->nodes[i].layer + 1]++;
        }
    }
    for (int layer = 0; layer < UINT8_MAX; layer++) {
        start[layer + 1] += start[layer];
    }
    for (int i = 0; i < count; i++) {
        const int at = start[n->nodes[visible[i]].layer]++;

        if (at < max) {
            order[at] = visible[i];
        }
    }

    return count < max ? count : max;
}
