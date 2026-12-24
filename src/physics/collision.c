#include "pc/collision.h"

#include <float.h>

#include <cglm/vec2.h>

#include "pc/polygon.h"

#if !defined(PC_NO_SIMD) && (defined(__SSE2__) || defined(_M_X64))
#define PC_SSE2
#include <emmintrin.h>
#endif

/* Minimum and maximum of the polygon's vertices projected on (ax, ay). */
static void project(const PC_POLYGON *p, float ax, float ay,
                    float *out_min, float *out_max)
{
    const int lanes = pc_get_polygon_lanes(p);
    int i;

#ifdef PC_SSE2
    const __m128 vax = _mm_set1_ps(ax);
    const __m128 vay = _mm_set1_ps(ay);
    __m128 lo = _mm_set1_ps(FLT_MAX);
    __m128 hi = _mm_set1_ps(-FLT_MAX);

    for (i = 0; i < lanes; i += 4) {
        const __m128 dot =
            _mm_add_ps(_mm_mul_ps(_mm_loadu_ps(p->x + i), vax),
                       _mm_mul_ps(_mm_loadu_ps(p->y + i), vay));

        lo = _mm_min_ps(lo, dot);
        hi = _mm_max_ps(hi, dot);
    }

    /* Reduce the four lanes to one. */
    lo = _mm_min_ps(lo, _mm_movehl_ps(lo, lo));
    lo = _mm_min_ss(lo, _mm_shuffle_ps(lo, lo, 1));
    hi = _mm_max_ps(hi, _mm_movehl_ps(hi, hi));
    hi = _mm_max_ss(hi, _mm_shuffle_ps(hi, hi, 1));
    *out_min = _mm_cvtss_f32(lo);
    *out_max = _mm_cvtss_f32(hi);
#else
    float lo = FLT_MAX;
    float hi = -FLT_MAX;

    for (i = 0; i < lanes; i++) {
        const float dot = p->x[i] * ax + p->y[i] * ay;

        lo = glm_min(lo, dot);
        hi = glm_max(hi, dot);
    }

    *out_min = lo;
    *out_max = hi;
#endif
}

/*
 * Tests the axes perpendicular to the edges of "edges". Returns false as soon
 * as one separates a from b; otherwise keeps the shortest push vector.
 */
static bool overlap_on_edges(const PC_POLYGON *edges, const PC_POLYGON *a,
                             const PC_POLYGON *b, PC_VEC2 mpv,
                             float *best)
{
    int i;

    for (i = 0; i < edges->count; i++) {
        const int j = (i + 1) % edges->count;
        vec2 axis, push;
        float length2, min_a, max_a, min_b, max_b, depth;

        axis[0] = -(edges->y[j] - edges->y[i]);
        axis[1] = edges->x[j] - edges->x[i];
        length2 = glm_vec2_norm2(axis);
        if (length2 == 0.0f) {
            continue; /* repeated vertex */
        }

        project(a, axis[0], axis[1], &min_a, &max_a);
        project(b, axis[0], axis[1], &min_b, &max_b);
        if (max_a < min_b || max_b < min_a) {
            return false;
        }

        depth = glm_min(max_b - min_a, max_a - min_b);
        glm_vec2_scale(axis, depth / length2 + 1e-10f, push);
        if (glm_vec2_norm2(push) < *best) {
            *best = glm_vec2_norm2(push);
            glm_vec2_copy(push, mpv);
        }
    }

    return true;
}

static void vertex_mean(const PC_POLYGON *p, vec2 mean)
{
    int i;

    glm_vec2_zero(mean);
    for (i = 0; i < p->count; i++) {
        mean[0] += p->x[i];
        mean[1] += p->y[i];
    }
    glm_vec2_divs(mean, (float)p->count, mean);
}

bool pc_collide_polygons(const PC_POLYGON *a, const PC_POLYGON *b, PC_VEC2 mpv)
{
    float best = FLT_MAX;
    vec2 center_a, center_b, a_to_b;

    glm_vec2_zero(mpv);
    if (!overlap_on_edges(a, a, b, mpv, &best) ||
        !overlap_on_edges(b, a, b, mpv, &best) || best == FLT_MAX) {
        glm_vec2_zero(mpv);
        return false;
    }

    vertex_mean(a, center_a);
    vertex_mean(b, center_b);
    glm_vec2_sub(center_b, center_a, a_to_b);
    if (glm_vec2_dot(a_to_b, mpv) > 0.0f) {
        glm_vec2_negate(mpv);
    }

    return true;
}
