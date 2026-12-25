#include "pc/contact.h"

#include <math.h>
#include <stddef.h>

#include <cglm/util.h>

#include "pc/body.h"

#include "solver_internal.h"

#define ITERATIONS 8
#define BOUNCE_SPEED 0.5f     /* m/s; slower hits do not bounce */
#define CORRECTION 0.8f       /* part of the overlap removed per call */
#define ALLOWED_OVERLAP 0.2f  /* pixels, keeps resting bodies in contact */

static void separate(PC_BODY *a, PC_BODY *b, const PC_CONTACT *c)
{
    const float depth =
        c->count > 1 ? glm_max(c->depth[0], c->depth[1]) : c->depth[0];
    const float move = CORRECTION * glm_max(depth - ALLOWED_OVERLAP, 0.0f) /
                       (a->inverse_mass + b->inverse_mass);
    PC_VEC2 offset;

    offset[0] = -c->normal[0] * move * a->inverse_mass;
    offset[1] = -c->normal[1] * move * a->inverse_mass;
    pc_translate_polygon(&a->shape, offset);
    offset[0] = c->normal[0] * move * b->inverse_mass;
    offset[1] = c->normal[1] * move * b->inverse_mass;
    pc_translate_polygon(&b->shape, offset);
}

static bool can_move(const PC_BODY *bodies, const PC_CONTACT *c)
{
    return bodies[c->a].inverse_mass + bodies[c->b].inverse_mass > 0.0f;
}

void pc_solve_contacts(PC_BODY *bodies, const PC_CONTACT *contacts, int count,
                       float pixels_per_meter)
{
    pc_solve_contacts_measured(bodies, contacts, count, pixels_per_meter,
                               NULL);
}

void pc_solve_contacts_measured(PC_BODY *bodies, const PC_CONTACT *contacts,
                                int count, float pixels_per_meter,
                                float (*impulses)[2])
{
    _PC_POINT_STATE states[PC_MAX_CONTACTS][2];
    int iteration, i, j;

    for (i = 0; impulses != NULL && i < count; i++) {
        impulses[i][0] = impulses[i][1] = 0.0f;
    }
    /* shortcut: contacts past PC_MAX_CONTACTS are ignored, raise it if hit */
    count = count < PC_MAX_CONTACTS ? count : PC_MAX_CONTACTS;

    for (i = 0; i < count; i++) {
        const PC_CONTACT *c = &contacts[i];

        for (j = 0; can_move(bodies, c) && j < c->count; j++) {
            _pc_prepare_point(&bodies[c->a], &bodies[c->b], c, j,
                              BOUNCE_SPEED * pixels_per_meter, &states[i][j]);
        }
    }

    for (iteration = 0; iteration < ITERATIONS; iteration++) {
        for (i = 0; i < count; i++) {
            const PC_CONTACT *c = &contacts[i];
            PC_BODY *a = &bodies[c->a];
            PC_BODY *b = &bodies[c->b];
            const float friction = sqrtf(a->friction * b->friction);

            for (j = 0; can_move(bodies, c) && j < c->count; j++) {
                _pc_solve_point(a, b, c, friction, &states[i][j]);
            }
        }
    }

    for (i = 0; impulses != NULL && i < count; i++) {
        const PC_CONTACT *c = &contacts[i];

        for (j = 0; can_move(bodies, c) && j < c->count; j++) {
            impulses[i][j] = states[i][j].normal_impulse;
        }
    }

    for (i = 0; i < count; i++) {
        if (can_move(bodies, &contacts[i])) {
            separate(&bodies[contacts[i].a], &bodies[contacts[i].b],
                     &contacts[i]);
        }
    }
}
