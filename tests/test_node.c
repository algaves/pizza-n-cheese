#include "pc/node.h"

#include "check.h"

static PC_NODES nodes, copy;

static int index_of(PC_NODE_ID id)
{
    return (int)(id & 0xffff);
}

/* Creates a node at (x, y), turned by angle. */
static PC_NODE_ID place(PC_NODE_ID parent, float x, float y, float angle)
{
    const PC_NODE_ID id = pc_create_node(&nodes, parent, 0);
    PC_NODE *node = pc_get_node(&nodes, id);

    CHECK(node != NULL);
    if (node != NULL) {
        node->local = (PC_POSE){{x, y}, angle};
    }

    return id;
}

/* A parent whose child has a lower index: the reverse of creation order. */
static void make_inverted_pair(PC_NODE_ID *parent, PC_NODE_ID *child)
{
    const PC_NODE_ID filler = place(PC_NO_NODE, 0.0f, 0.0f, 0.0f);

    *parent = place(PC_NO_NODE, 10.0f, 20.0f, 90.0f);
    pc_destroy_node(&nodes, filler);
    CHECK(pc_flush_nodes(&nodes) == 1);
    *child = place(*parent, 5.0f, 0.0f, 30.0f);
    CHECK(index_of(*child) < index_of(*parent));
}

static void test_handles(void)
{
    pc_init_nodes(&nodes); /* from zeroed storage */
    CHECK(pc_get_node(&nodes, PC_NO_NODE) == NULL);
    CHECK(pc_get_node(&nodes, 0xffffffffu) == NULL);

    const PC_NODE_ID first = pc_create_node(&nodes, PC_NO_NODE, 7);
    const PC_NODE *node = pc_get_node(&nodes, first);

    CHECK(first != PC_NO_NODE);
    CHECK(node != NULL && node->kind == 7 && node->parent == -1);
    CHECK(node != NULL && node->flags == (PC_NODE_LIVE | PC_NODE_NEW));

    /* dying at once, freed by the flush */
    pc_destroy_node(&nodes, first);
    CHECK(pc_get_node(&nodes, first) == NULL);
    CHECK(pc_create_node(&nodes, first, 0) == PC_NO_NODE);
    CHECK(pc_flush_nodes(&nodes) == 1);
    CHECK(pc_flush_nodes(&nodes) == 0);
    CHECK(pc_get_node(&nodes, first) == NULL);

    /* the slot is reused; the old handle stays stale and harmless */
    const PC_NODE_ID second = pc_create_node(&nodes, PC_NO_NODE, 0);
    CHECK(index_of(second) == index_of(first) && second != first);
    CHECK(pc_get_node(&nodes, first) == NULL);
    pc_destroy_node(&nodes, first);
    CHECK(pc_get_node(&nodes, second) != NULL);

    /* also across pc_init_nodes */
    pc_init_nodes(&nodes);
    CHECK(pc_get_node(&nodes, second) == NULL);
    const PC_NODE_ID third = pc_create_node(&nodes, PC_NO_NODE, 0);
    CHECK(index_of(third) == index_of(second) && third != second);
    CHECK(pc_get_node(&nodes, second) == NULL);

    /* generations wrap from 65535 to 1 */
    pc_init_nodes(&nodes);
    nodes.nodes[0].generation = UINT16_MAX;
    const PC_NODE_ID wrapped = pc_create_node(&nodes, PC_NO_NODE, 0);
    CHECK(wrapped == (1u << 16));
    CHECK(pc_get_node(&nodes, wrapped) != NULL);

    /* the top bit of the generation survives the trip through the handle */
    pc_init_nodes(&nodes);
    nodes.nodes[0].generation = 0xfffe;
    CHECK(pc_get_node(&nodes, pc_create_node(&nodes, PC_NO_NODE, 0)) != NULL);
}

static void test_destroy(void)
{
    PC_NODE_ID parent, child;

    pc_init_nodes(&nodes);
    make_inverted_pair(&parent, &child);
    const PC_NODE_ID grandchild = place(child, 0.0f, 0.0f, 0.0f);
    const PC_NODE_ID other = place(PC_NO_NODE, 0.0f, 0.0f, 0.0f);

    pc_destroy_node(&nodes, child);
    CHECK(pc_get_node(&nodes, parent) != NULL);
    CHECK(pc_get_node(&nodes, grandchild) == NULL);
    pc_destroy_node(&nodes, parent);
    CHECK(pc_get_node(&nodes, parent) == NULL);
    CHECK(pc_get_node(&nodes, other) != NULL);
    CHECK(pc_flush_nodes(&nodes) == 3);
    CHECK(pc_get_node(&nodes, other) != NULL);
}

static void test_limits(void)
{
    PC_NODE_ID id = PC_NO_NODE;

    pc_init_nodes(&nodes);
    for (int depth = 0; depth < PC_MAX_NODE_DEPTH; depth++) {
        id = pc_create_node(&nodes, id, 0);
        CHECK(id != PC_NO_NODE);
        CHECK(pc_get_node(&nodes, id)->depth == depth);
    }
    CHECK(pc_create_node(&nodes, id, 0) == PC_NO_NODE);
    CHECK(nodes.used == PC_MAX_NODE_DEPTH); /* a refusal takes no slot */

    pc_init_nodes(&nodes);
    for (int i = 0; i < PC_MAX_NODES; i++) {
        id = pc_create_node(&nodes, PC_NO_NODE, 0);
        CHECK(id != PC_NO_NODE);
    }
    CHECK(pc_create_node(&nodes, PC_NO_NODE, 0) == PC_NO_NODE);
    pc_destroy_node(&nodes, id);
    CHECK(pc_create_node(&nodes, PC_NO_NODE, 0) == PC_NO_NODE);
    CHECK(pc_flush_nodes(&nodes) == 1);
    CHECK(pc_create_node(&nodes, PC_NO_NODE, 0) != PC_NO_NODE);
    CHECK(pc_create_node(&nodes, PC_NO_NODE, 0) == PC_NO_NODE);
}

static void test_poses(void)
{
    PC_NODE_ID parent, child;

    pc_init_nodes(&nodes);
    make_inverted_pair(&parent, &child);
    const PC_NODE_ID grandchild = place(child, 2.0f, 0.0f, 0.0f);
    pc_update_node_poses(&nodes);

    const PC_NODE *node = pc_get_node(&nodes, child);

    /* 90 degrees turns x into y */
    CLOSE(node->world.position[0], 10.0, 1e-5);
    CLOSE(node->world.position[1], 25.0, 1e-5);
    CLOSE(node->world.angle, 120.0, 1e-5);
    /* 2 units along 120 degrees */
    CLOSE(pc_get_node(&nodes, grandchild)->world.position[0], 9.0, 1e-5);
    CLOSE(pc_get_node(&nodes, grandchild)->world.position[1],
          25.0 + sqrt(3.0), 1e-5);

    /* new nodes have nothing to blend from, only once */
    CHECK(!(node->flags & PC_NODE_NEW));
    CLOSE(node->previous.position[1], 25.0, 1e-5);
    CLOSE(node->previous.angle, 120.0, 1e-5);

    pc_begin_node_step(&nodes);
    pc_get_node(&nodes, parent)->local.position[1] += 1.0f;
    pc_update_node_poses(&nodes);
    CLOSE(node->previous.position[1], 25.0, 1e-5);
    CLOSE(node->world.position[1], 26.0, 1e-5);

    /* a teleport takes the children along, without a blend */
    pc_begin_node_step(&nodes);
    pc_get_node(&nodes, parent)->local.position[1] += 1000.0f;
    pc_snap_node(&nodes, parent);
    CHECK(pc_get_node(&nodes, parent)->flags & PC_NODE_NEW);
    pc_update_node_poses(&nodes);
    CLOSE(pc_get_node(&nodes, parent)->previous.position[1], 1021.0, 1e-3);
    CLOSE(node->world.position[1], 1026.0, 1e-3);
    CLOSE(node->previous.position[1], 1026.0, 1e-3);
    CHECK(!(pc_get_node(&nodes, parent)->flags & PC_NODE_NEW));

    pc_snap_node(&nodes, PC_NO_NODE); /* stale: nothing happens */
}

static void test_mix(void)
{
    const PC_POSE a = {{0.0f, 10.0f}, 359.0f};
    const PC_POSE b = {{4.0f, 20.0f}, 1.0f};
    PC_POSE out;

    pc_mix_pose(&a, &b, 0.25f, &out);
    CLOSE(out.position[0], 1.0, 1e-6);
    CLOSE(out.position[1], 12.5, 1e-6);
    CLOSE(remainder(out.angle - 359.5, 360.0), 0.0, 1e-4);
    pc_mix_pose(&b, &a, 0.25f, &out);
    CLOSE(remainder(out.angle - 0.5, 360.0), 0.0, 1e-4);
    pc_mix_pose(&a, &b, 0.0f, &out);
    CLOSE(remainder(out.angle - 359.0, 360.0), 0.0, 1e-4);
    pc_mix_pose(&a, &b, 1.0f, &out);
    CLOSE(remainder(out.angle - 1.0, 360.0), 0.0, 1e-4);
}

static void test_sort(void)
{
    PC_NODE_ID parent, child;
    uint16_t order[PC_MAX_NODES];

    pc_init_nodes(&nodes);
    CHECK(pc_sort_nodes(&nodes, order, PC_MAX_NODES) == 0);

    make_inverted_pair(&parent, &child);
    const PC_NODE_ID grandchild = place(child, 0.0f, 0.0f, 0.0f);
    const PC_NODE_ID top = place(PC_NO_NODE, 0.0f, 0.0f, 0.0f);
    const PC_NODE_ID bottom = place(PC_NO_NODE, 0.0f, 0.0f, 0.0f);

    pc_get_node(&nodes, child)->layer = 255;
    pc_get_node(&nodes, parent)->layer = 3;
    pc_get_node(&nodes, grandchild)->layer = 3;
    pc_get_node(&nodes, top)->layer = 255;

    CHECK(pc_sort_nodes(&nodes, order, PC_MAX_NODES) == 5);
    CHECK(order[0] == index_of(bottom));
    CHECK(order[1] == index_of(parent));
    CHECK(order[2] == index_of(grandchild));
    CHECK(order[3] == index_of(child));
    CHECK(order[4] == index_of(top));

    /* max keeps the first ones in order, and writes no further */
    order[2] = 999;
    CHECK(pc_sort_nodes(&nodes, order, 2) == 2);
    CHECK(order[0] == index_of(bottom) && order[1] == index_of(parent));
    CHECK(order[2] == 999);

    /* hiding a node hides everything below it */
    pc_get_node(&nodes, parent)->flags |= PC_NODE_HIDDEN;
    CHECK(pc_sort_nodes(&nodes, order, PC_MAX_NODES) == 2);
    CHECK(order[0] == index_of(bottom) && order[1] == index_of(top));

    pc_destroy_node(&nodes, bottom);
    CHECK(pc_sort_nodes(&nodes, order, PC_MAX_NODES) == 1);
    CHECK(order[0] == index_of(top));
}

/* Destroys, reuses, moves and sorts; returns the last handle created. */
static PC_NODE_ID exercise(PC_NODES *n, PC_NODE_ID victim, PC_NODE_ID parent,
                           uint16_t *order, int *count)
{
    pc_destroy_node(n, victim);
    pc_flush_nodes(n);
    pc_create_node(n, parent, 1);
    const PC_NODE_ID id = pc_create_node(n, parent, 2);
    pc_get_node(n, id)->local.position[0] = 3.0f;
    pc_begin_node_step(n);
    pc_update_node_poses(n);
    *count = pc_sort_nodes(n, order, PC_MAX_NODES);

    return id;
}

static void test_copy(void)
{
    uint16_t order_a[PC_MAX_NODES], order_b[PC_MAX_NODES];
    int count_a, count_b;
    PC_NODE_ID parent, child;

    pc_init_nodes(&nodes);
    make_inverted_pair(&parent, &child);
    copy = nodes;

    const PC_NODE_ID a = exercise(&nodes, child, parent, order_a, &count_a);
    CHECK(pc_get_node(&copy, child) != NULL); /* the snapshot did not move */
    const PC_NODE_ID b = exercise(&copy, child, parent, order_b, &count_b);

    CHECK(a == b);
    CHECK(count_a == 3 && count_b == 3);
    for (int i = 0; i < count_a && i < count_b; i++) {
        const PC_NODE *left = &nodes.nodes[order_a[i]];
        const PC_NODE *right = &copy.nodes[order_b[i]];

        CHECK(order_a[i] == order_b[i]);
        CHECK(left->generation == right->generation);
        CHECK(left->kind == right->kind);
        CHECK(left->world.position[0] == right->world.position[0]);
        CHECK(left->world.position[1] == right->world.position[1]);
        CHECK(left->world.angle == right->world.angle);
    }
}

int main(void)
{
    test_handles();
    test_destroy();
    test_limits();
    test_poses();
    test_mix();
    test_sort();
    test_copy();

    return report();
}
