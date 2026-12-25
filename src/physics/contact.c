#include "pc/contact.h"

#include <math.h>

#include <cglm/util.h>

#include "pc/body.h"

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
    float radii[PC_MAX_BODIES];
    int found = 0;
    int i, j;

    for (i = 0; i < count && i < PC_MAX_BODIES; i++) {
        radii[i] = bounding_radius(&bodies[i].shape);
    }
    for (i = 0; i < count; i++) {
        const PC_BODY *a = &bodies[i];
        const float radius =
            i < PC_MAX_BODIES ? radii[i] : bounding_radius(&a->shape);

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
            reach = radius + (j < PC_MAX_BODIES ? radii[j]
                                                : bounding_radius(&b->shape));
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
