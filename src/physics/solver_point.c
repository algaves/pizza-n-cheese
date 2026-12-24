#include "solver_internal.h"

#include <cglm/util.h>

#include "pc/body.h"

static float cross(const PC_VEC2 u, const PC_VEC2 v)
{
    return u[0] * v[1] - u[1] * v[0];
}

/* Speed of b relative to a, at the point, along a direction. */
static float relative_speed(const PC_BODY *a, const PC_BODY *b,
                            const _PC_POINT_STATE *s, const PC_VEC2 direction)
{
    return (b->velocity[0] - a->velocity[0]) * direction[0] +
           (b->velocity[1] - a->velocity[1]) * direction[1] +
           b->angular_velocity * cross(s->rb, direction) -
           a->angular_velocity * cross(s->ra, direction);
}

/* Impulse that changes that speed by 1. */
static float effective_mass(const PC_BODY *a, const PC_BODY *b,
                            const _PC_POINT_STATE *s, const PC_VEC2 direction)
{
    const float ca = cross(s->ra, direction);
    const float cb = cross(s->rb, direction);

    return 1.0f / (a->inverse_mass + b->inverse_mass +
                   ca * ca * a->inverse_inertia +
                   cb * cb * b->inverse_inertia);
}

/* Pushes b along direction and a the opposite way. */
static void apply_impulse(PC_BODY *a, PC_BODY *b, const _PC_POINT_STATE *s,
                          const PC_VEC2 direction, float impulse)
{
    a->velocity[0] -= direction[0] * impulse * a->inverse_mass;
    a->velocity[1] -= direction[1] * impulse * a->inverse_mass;
    a->angular_velocity -=
        cross(s->ra, direction) * impulse * a->inverse_inertia;
    b->velocity[0] += direction[0] * impulse * b->inverse_mass;
    b->velocity[1] += direction[1] * impulse * b->inverse_mass;
    b->angular_velocity +=
        cross(s->rb, direction) * impulse * b->inverse_inertia;
}

void _pc_prepare_point(const PC_BODY *a, const PC_BODY *b,
                       const PC_CONTACT *c, int i, float bounce_speed,
                       _PC_POINT_STATE *s)
{
    const PC_VEC2 tangent = {-c->normal[1], c->normal[0]};
    float speed;

    s->ra[0] = c->points[i][0] - a->shape.center[0];
    s->ra[1] = c->points[i][1] - a->shape.center[1];
    s->rb[0] = c->points[i][0] - b->shape.center[0];
    s->rb[1] = c->points[i][1] - b->shape.center[1];
    s->normal_mass = effective_mass(a, b, s, c->normal);
    s->tangent_mass = effective_mass(a, b, s, tangent);
    s->normal_impulse = 0.0f;
    s->tangent_impulse = 0.0f;

    /*
     * shortcut: off-center hits can gain energy with restitution near 1 (seen
     * from 0.8), scale the impulses instead of the speed if bodies need it.
     */
    speed = relative_speed(a, b, s, c->normal);
    s->target = speed < -bounce_speed
                    ? -speed * glm_max(a->restitution, b->restitution)
                    : 0.0f;
}

void _pc_solve_point(PC_BODY *a, PC_BODY *b, const PC_CONTACT *c,
                     float friction, _PC_POINT_STATE *s)
{
    const PC_VEC2 tangent = {-c->normal[1], c->normal[0]};
    float old = s->normal_impulse;
    float limit;

    /* Clamping the total, not each step, lets iterations undo an excess. */
    s->normal_impulse = glm_max(
        old + (s->target - relative_speed(a, b, s, c->normal)) *
                  s->normal_mass,
        0.0f);
    apply_impulse(a, b, s, c->normal, s->normal_impulse - old);

    old = s->tangent_impulse;
    limit = friction * s->normal_impulse;
    s->tangent_impulse = glm_clamp(
        old - relative_speed(a, b, s, tangent) * s->tangent_mass,
        -limit, limit);
    apply_impulse(a, b, s, tangent, s->tangent_impulse - old);
}
