#ifndef _PC_SOLVER_INTERNAL_H
#define _PC_SOLVER_INTERNAL_H

/* Shared by the impulse solver and its per point math. */

#include "pc/contact.h"
#include "pc/types.h"

/* What a contact point needs across iterations. */
typedef struct _PC_POINT_STATE {
    PC_VEC2 ra, rb;       /* from each center to the point */
    float normal_mass, tangent_mass;
    float target;         /* separation speed to reach */
    float normal_impulse; /* accumulated */
    float tangent_impulse;
} _PC_POINT_STATE;

void _pc_prepare_point(const PC_BODY *a, const PC_BODY *b,
                       const PC_CONTACT *c, int i, float bounce_speed,
                       _PC_POINT_STATE *s);
void _pc_solve_point(PC_BODY *a, PC_BODY *b, const PC_CONTACT *c,
                     float friction, _PC_POINT_STATE *s);

#endif
