#include "pc/polygon.h"

#include <cglm/vec2.h>

int pc_get_polygon_lanes(const PC_POLYGON *p)
{
    return (p->count + 3) & ~3;
}

bool pc_init_polygon(PC_POLYGON *p, PC_VEC2 *points, int count,
                      PC_VEC2 center)
{
    int i;

    if (count < 3 || count > PC_MAX_VERTICES) {
        return false;
    }

    p->count = count;
    p->angle = 0.0f;
    p->center[0] = center[0];
    p->center[1] = center[1];

    for (i = 0; i < PC_MAX_VERTICES; i++) {
        const float *point = points[i < count ? i : 0];

        p->x[i] = point[0];
        p->y[i] = point[1];
    }

    return true;
}

void pc_init_rectangle_polygon(PC_POLYGON *p, float width, float height)
{
    vec2 points[4] = {{0.0f, 0.0f}, {0.0f, 0.0f}, {0.0f, 0.0f}, {0.0f, 0.0f}};
    vec2 center;

    points[1][0] = width;
    points[2][0] = width;
    points[2][1] = height;
    points[3][1] = height;
    center[0] = 0.5f * width;
    center[1] = 0.5f * height;

    pc_init_polygon(p, points, 4, center);
}

void pc_translate_polygon(PC_POLYGON *p, PC_VEC2 offset)
{
    int i;

    for (i = 0; i < pc_get_polygon_lanes(p); i++) {
        p->x[i] += offset[0];
        p->y[i] += offset[1];
    }

    glm_vec2_add(p->center, offset, p->center);
}

void pc_set_polygon_position(PC_POLYGON *p, PC_VEC2 position)
{
    vec2 offset;

    glm_vec2_sub(position, p->center, offset);
    pc_translate_polygon(p, offset);
}

static void rotate_point(float *x, float *y, const PC_VEC2 origin,
                         float radians)
{
    vec2 v;

    v[0] = *x - origin[0];
    v[1] = *y - origin[1];
    glm_vec2_rotate(v, radians, v);
    *x = v[0] + origin[0];
    *y = v[1] + origin[1];
}

void pc_rotate_polygon(PC_POLYGON *p, float degrees, const float *origin)
{
    /*
     * pycarphysics multiplies row vectors by the rotation matrix, which turns
     * the opposite way of glm_vec2_rotate.
     */
    const float radians = -glm_rad(degrees);
    vec2 o;
    int i;

    o[0] = origin ? origin[0] : p->center[0];
    o[1] = origin ? origin[1] : p->center[1];

    for (i = 0; i < pc_get_polygon_lanes(p); i++) {
        rotate_point(&p->x[i], &p->y[i], o, radians);
    }

    rotate_point(&p->center[0], &p->center[1], o, radians);
    p->angle -= degrees;
}

void pc_set_polygon_angle(PC_POLYGON *p, float degrees)
{
    pc_rotate_polygon(p, p->angle - degrees, NULL);
}

void pc_scale_polygon(PC_POLYGON *p, float sx, float sy)
{
    int i;

    for (i = 0; i < pc_get_polygon_lanes(p); i++) {
        p->x[i] = (p->x[i] - p->center[0]) * sx + p->center[0];
        p->y[i] = (p->y[i] - p->center[1]) * sy + p->center[1];
    }
}
