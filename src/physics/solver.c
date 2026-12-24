#include "pc/contact.h"

#include <math.h>

#include <cglm/util.h>

#include "pc/body.h"

#define ITERATIONS 8
#define BOUNCE_SPEED 0.5f     /* m/s; slower hits do not bounce */
#define CORRECTION 0.8f       /* part of the overlap removed per call */
#define ALLOWED_OVERLAP 0.2f  /* pixels, keeps resting bodies in contact */

/* What a contact point needs across iterations. */
typedef struct POINT_STATE {
    PC_VEC2 ra, rb;       /* from each center to the point */
    float normal_mass, tangent_mass;
    float target;         /* separation speed to reach */
    float normal_impulse; /* accumulated */
    float tangent_impulse;
} POINT_STATE;

static float cross(const PC_VEC2 u, const PC_VEC2 v)
{
    return u[0] * v[1] - u[1] * v[0];
}

/* Speed of b relative to a, at the point, along a direction. */
static float relative_speed(const PC_BODY *a, const PC_BODY *b,
                            const POINT_STATE *s, const PC_VEC2 direction)
{
    return (b->velocity[0] - a->velocity[0]) * direction[0] +
           (b->velocity[1] - a->velocity[1]) * direction[1] +
           b->angular_velocity * cross(s->rb, direction) -
           a->angular_velocity * cross(s->ra, direction);
}

/* Impulse that changes that speed by 1. */
static float effective_mass(const PC_BODY *a, const PC_BODY *b,
                            const POINT_STATE *s, const PC_VEC2 direction)
{
    const float ca = cross(s->ra, direction);
    const float cb = cross(s->rb, direction);

    return 1.0f / (a->inverse_mass + b->inverse_mass +
                   ca * ca * a->inverse_inertia +
                   cb * cb * b->inverse_inertia);
}

/* Pushes b along direction and a the opposite way. */
static void apply_impulse(PC_BODY *a, PC_BODY *b, const POINT_STATE *s,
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

static void prepare_point(const PC_BODY *a, const PC_BODY *b,
                          const PC_CONTACT *c, int i, float bounce_speed,
                          POINT_STATE *s)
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

static void solve_point(PC_BODY *a, PC_BODY *b, const PC_CONTACT *c,
                        float friction, POINT_STATE *s)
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
    POINT_STATE states[PC_MAX_CONTACTS][2];
    int iteration, i, j;

    /* shortcut: contacts past PC_MAX_CONTACTS are ignored, raise it if hit */
    count = count < PC_MAX_CONTACTS ? count : PC_MAX_CONTACTS;

    for (i = 0; i < count; i++) {
        const PC_CONTACT *c = &contacts[i];

        for (j = 0; can_move(bodies, c) && j < c->count; j++) {
            prepare_point(&bodies[c->a], &bodies[c->b], c, j,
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
                solve_point(a, b, c, friction, &states[i][j]);
            }
        }
    }

    for (i = 0; i < count; i++) {
        if (can_move(bodies, &contacts[i])) {
            separate(&bodies[contacts[i].a], &bodies[contacts[i].b],
                     &contacts[i]);
        }
    }
}
