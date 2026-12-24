#include "pc/contact.h"

#include <math.h>

#include <cglm/util.h>

#include "pc/body.h"
#include "pc/collision.h"

typedef struct EDGE {
    PC_VEC2 start, end;
    float alignment; /* cosine between its outward normal and a direction */
} EDGE;

static void project(const PC_POLYGON *p, const PC_VEC2 axis,
                    float *min, float *max)
{
    int i;

    *min = *max = p->x[0] * axis[0] + p->y[0] * axis[1];
    for (i = 1; i < p->count; i++) {
        const float dot = p->x[i] * axis[0] + p->y[i] * axis[1];

        *min = glm_min(*min, dot);
        *max = glm_max(*max, dot);
    }
}

/* The edge of p whose outward normal is closest to (nx, ny). */
static EDGE find_edge(const PC_POLYGON *p, float nx, float ny)
{
    EDGE best = {{0.0f, 0.0f}, {0.0f, 0.0f}, -2.0f};
    int i;

    for (i = 0; i < p->count; i++) {
        const int j = (i + 1) % p->count;
        const float ex = p->x[j] - p->x[i];
        const float ey = p->y[j] - p->y[i];
        const float length = sqrtf(ex * ex + ey * ey);
        /* Positive if (-ey, ex) points outward: the winding may be either. */
        const float side = (p->y[i] - p->center[1]) * ex -
                           (p->x[i] - p->center[0]) * ey;
        float alignment;

        if (length == 0.0f) {
            continue; /* repeated vertex */
        }

        alignment = (ex * ny - ey * nx) / (side < 0.0f ? -length : length);
        if (alignment > best.alignment) {
            best.start[0] = p->x[i];
            best.start[1] = p->y[i];
            best.end[0] = p->x[j];
            best.end[1] = p->y[j];
            best.alignment = alignment;
        }
    }

    return best;
}

/* Clips edge to the part facing ref. Returns false if nothing is left. */
static bool clip_edge(EDGE *edge, const EDGE *ref)
{
    const float tx = ref->end[0] - ref->start[0];
    const float ty = ref->end[1] - ref->start[1];
    const float dx = edge->end[0] - edge->start[0];
    const float dy = edge->end[1] - edge->start[1];
    /* Position along ref, from 0 to length2, of both ends of edge. */
    const float length2 = tx * tx + ty * ty;
    const float s0 = (edge->start[0] - ref->start[0]) * tx +
                     (edge->start[1] - ref->start[1]) * ty;
    const float s1 = (edge->end[0] - ref->start[0]) * tx +
                     (edge->end[1] - ref->start[1]) * ty;
    float u0, u1;

    if (glm_max(s0, s1) < 0.0f || glm_min(s0, s1) > length2) {
        return false;
    }
    if (s0 == s1) {
        return true;
    }

    u0 = (glm_clamp(s0, 0.0f, length2) - s0) / (s1 - s0);
    u1 = (glm_clamp(s1, 0.0f, length2) - s0) / (s1 - s0);
    edge->end[0] = edge->start[0] + dx * u1;
    edge->end[1] = edge->start[1] + dy * u1;
    edge->start[0] += dx * u0;
    edge->start[1] += dy * u0;

    return true;
}

bool pc_collide_bodies(const PC_BODY *a, const PC_BODY *b,
                       PC_CONTACT *contact)
{
    float *n = contact->normal;
    PC_VEC2 mpv;
    float length, min_a, max_a, min_b, max_b;
    EDGE edge_a, edge_b;
    bool a_is_reference;

    if (!pc_collide_polygons(&a->shape, &b->shape, mpv)) {
        return false;
    }
    length = sqrtf(mpv[0] * mpv[0] + mpv[1] * mpv[1]);
    if (length < 1e-6f) {
        return false; /* only touching */
    }

    contact->a = 0;
    contact->b = 1;
    contact->count = 0;
    n[0] = -mpv[0] / length;
    n[1] = -mpv[1] / length;

    /* The sign from the vertex means can be wrong for deep overlaps. */
    project(&a->shape, n, &min_a, &max_a);
    project(&b->shape, n, &min_b, &max_b);
    if (max_b - min_a < max_a - min_b) {
        n[0] = -n[0];
        n[1] = -n[1];
        project(&a->shape, n, &min_a, &max_a);
        project(&b->shape, n, &min_b, &max_b);
    }

    edge_a = find_edge(&a->shape, n[0], n[1]);
    edge_b = find_edge(&b->shape, -n[0], -n[1]);
    /* The margin keeps rounding from choosing between parallel faces. */
    a_is_reference = edge_a.alignment >= edge_b.alignment - 1e-4f;

    if (clip_edge(a_is_reference ? &edge_b : &edge_a,
                  a_is_reference ? &edge_a : &edge_b)) {
        const EDGE *incident = a_is_reference ? &edge_b : &edge_a;
        int i;

        for (i = 0; i < 2; i++) {
            const float *p = i == 0 ? incident->start : incident->end;
            const float along = p[0] * n[0] + p[1] * n[1];
            const float depth = a_is_reference ? max_a - along : along - min_b;
            /* From a's surface to b's. */
            const float shift = a_is_reference ? 0.0f : depth;

            if (depth >= 0.0f) {
                contact->points[contact->count][0] = p[0] - n[0] * shift;
                contact->points[contact->count][1] = p[1] - n[1] * shift;
                contact->depth[contact->count++] = depth;
            }
        }
    }

    if (contact->count == 0) { /* use b's deepest vertex */
        const PC_POLYGON *p = &b->shape;
        int deepest = 0;
        int i;

        for (i = 1; i < p->count; i++) {
            if (p->x[i] * n[0] + p->y[i] * n[1] <
                p->x[deepest] * n[0] + p->y[deepest] * n[1]) {
                deepest = i;
            }
        }
        contact->points[0][0] = p->x[deepest];
        contact->points[0][1] = p->y[deepest];
        contact->depth[0] = max_a - min_b;
        contact->count = 1;
    }

    return true;
}

/* Radius of the circle around the polygon's center that contains it. */
static float bounding_radius(const PC_POLYGON *p)
{
    float radius2 = 0.0f;
    int i;

    for (i = 0; i < p->count; i++) {
        const float dx = p->x[i] - p->center[0];
        const float dy = p->y[i] - p->center[1];

        radius2 = glm_max(radius2, dx * dx + dy * dy);
    }

    return sqrtf(radius2);
}

int pc_find_contacts(const PC_BODY *bodies, int count, PC_CONTACT *contacts,
                     int max)
{
    int found = 0;
    int i, j;

    for (i = 0; i < count; i++) {
        const PC_BODY *a = &bodies[i];
        const float radius = bounding_radius(&a->shape);

        for (j = i + 1; j < count; j++) {
            const PC_BODY *b = &bodies[j];
            const float dx = b->shape.center[0] - a->shape.center[0];
            const float dy = b->shape.center[1] - a->shape.center[1];
            float reach;

            if (found >= max) {
                return found;
            }
            if (a->type != PC_BODY_DYNAMIC && b->type != PC_BODY_DYNAMIC) {
                continue;
            }
            reach = radius + bounding_radius(&b->shape);
            if (dx * dx + dy * dy > reach * reach) {
                continue;
            }
            if (pc_collide_bodies(a, b, &contacts[found])) {
                contacts[found].a = i;
                contacts[found].b = j;
                found++;
            }
        }
    }

    return found;
}
