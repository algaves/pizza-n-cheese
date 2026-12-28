/*
 * The layer of the crates and standing cones, over the vehicles and people,
 * and the shadows of crates and cones.
 */
#include <math.h>

#include "pc/shape.h"

#include "draw_solid_internal.h"

void _pc_draw_solids(PC_GRAPHICS *g, const PC_STAGE *s, const _PC_SCOPE *scope)
{
    const PC_DRIVE_SCENE *scene = s->state;
    const float *eye = _pc_get_eye(scope)->position;
    PC_FOOTPRINT feet[PC_MAX_FOOTPRINTS];
    PC_POSE poses[PC_MAX_FOOTPRINTS];
    int bodies[PC_MAX_FOOTPRINTS], order[PC_MAX_FOOTPRINTS];
    int count = 0, i;

    for (i = PC_WORLD_CONE; i < PC_WORLD_BODY_COUNT; i++) {
        const _PC_CRATE *crate = _pc_get_crate(i);

        if (!_pc_has_solid_art(scene, i) ||
            (_pc_is_cone(i) && scene->cones[i - PC_WORLD_CONE].fallen) ||
            !_pc_get_visible_pose(
                pc_get_node((PC_NODES *)&s->nodes, scene->bodies[i]), scope,
                &poses[count])) {
            continue;
        }
        feet[count] = (PC_FOOTPRINT){
            {poses[count].position[0], poses[count].position[1]},
            crate != NULL ? crate->half : 5.0f, poses[count].angle};
        bodies[count++] = i;
    }
    pc_sort_footprints(feet, count, eye, order);
    for (i = 0; i < count; i++) {
        const int body = bodies[order[i]];
        const PC_POSE *pose = &poses[order[i]];

        if (_pc_is_cone(body)) {
            _pc_draw_standing_cone(g, scene, pose, eye);
        } else {
            _pc_draw_crate(g, scene, body, pose, eye, scope->zoom);
        }
    }
}

/* Twice the area of the turn from a to b to c: negative to the left. */
static float get_turn(const PC_VEC2 a, const PC_VEC2 b, const PC_VEC2 c)
{
    return (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]);
}

/* The convex hull of at most 8 points, filled. */
static void draw_hull(PC_GRAPHICS *g, PC_VEC2 *p, int count)
{
    const PC_COLOR shade = {0, 0, 0, 80};
    float x[8], y[8];
    int first = 0, at, next, n = 0, i;

    for (i = 1; i < count; i++) {
        if (p[i][0] < p[first][0] ||
            (p[i][0] == p[first][0] && p[i][1] < p[first][1])) {
            first = i;
        }
    }
    at = first;
    do { /* wrap round them */
        x[n] = p[at][0];
        y[n++] = p[at][1];
        next = (at + 1) % count;
        for (i = 0; i < count; i++) {
            const float turn = get_turn(p[at], p[next], p[i]);

            if (turn < 0.0f ||
                (turn == 0.0f && /* in a line: the farther one */
                 hypotf(p[i][0] - p[at][0], p[i][1] - p[at][1]) >
                     hypotf(p[next][0] - p[at][0], p[next][1] - p[at][1]))) {
                next = i;
            }
        }
        at = next;
    } while (n < count && (p[at][0] != p[first][0] ||
                           p[at][1] != p[first][1]));
    if (n >= 3) {
        pc_draw_filled_polygon(g, x, y, n, shade);
    }
}

bool _pc_draw_solid_shadow(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                           int body, const PC_POSE *pose,
                           const _PC_SCOPE *scope)
{
    const _PC_CRATE *crate = _pc_get_crate(body);
    PC_VEC2 points[8];
    int i;

    if (!_pc_has_solid_art(scene, body)) {
        return false;
    }
    if (crate == NULL) {
        _pc_get_cone_shade(scene, body, pose, _pc_get_eye(scope)->position,
                           points);
        draw_hull(g, points, 6);
        return true;
    }
    for (i = 0; i < 4; i++) {
        const _PC_PART corner = {i == 1 || i == 2 ? crate->half : -crate->half,
                                 i < 2 ? crate->half : -crate->half, 0.0f};

        _pc_place_part(points[i], pose->position, pose->angle, corner);
        points[i + 4][0] = points[i][0] + _PC_CAST * crate->height;
        points[i + 4][1] = points[i][1] + _PC_CAST * crate->height;
    }
    draw_hull(g, points, 8);

    return true;
}
