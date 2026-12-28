/*
 * A cone as a sprite that changes with the side it is seen from, standing
 * (props/cone_stand.png, its base and the cone over it) or fallen
 * (props/cone_fall.png). DESIGN.md "Crates and cones".
 */
#include <math.h>

#include "pc/building_view.h"

#include "draw_solid_internal.h"

#define DEG_TO_RAD 0.017453293f
#define STAND_SIDE 22.0f /* world pixels of a cell */
#define FALL_SIDE 25.0f
#define BASE_UP 1.2f /* or its shade shows beside a far cone's foot */
#define AHEAD 3.8f   /* px that a falling one is drawn ahead of its body */

/* Which of count directions round, count a power of 2. */
static int get_step(float degrees, int count)
{
    return (int)floorf(degrees * (float)count / 360.0f + 0.5f) & (count - 1);
}

/* A cell of an atlas of columns x rows, side px wide, turned about middle. */
static void draw_cell(PC_GRAPHICS *g, const PC_TEXTURE *atlas, int columns,
                      int rows, int column, int row, const PC_VEC2 middle,
                      float side, float degrees)
{
    static const int indices[6] = {0, 1, 2, 0, 2, 3};
    static const float corners[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
    const PC_COLOR white = {255, 255, 255, 255};
    const float c = cosf(degrees * DEG_TO_RAD) * side;
    const float s = sinf(degrees * DEG_TO_RAD) * side;
    PC_VERTEX quad[4];
    int i;

    for (i = 0; i < 4; i++) {
        const float x = corners[i][0] - 0.5f, y = corners[i][1] - 0.5f;

        quad[i] = (PC_VERTEX){
            middle[0] + c * x - s * y, middle[1] + s * x + c * y,
            ((float)column + corners[i][0]) / (float)columns,
            ((float)row + corners[i][1]) / (float)rows, white};
    }
    pc_draw_geometry(g, atlas, quad, 4, indices, 6);
}

static float get_away(const PC_POSE *pose, const PC_VEC2 eye)
{
    return atan2f(pose->position[1] - eye[1], pose->position[0] - eye[0]) /
           DEG_TO_RAD;
}

void _pc_draw_standing_cone(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                            const PC_POSE *pose, const PC_VEC2 eye)
{
    const float away = get_away(pose, eye);
    const float d = hypotf(pose->position[0] - eye[0],
                           pose->position[1] - eye[1]);
    PC_VEC2 base;

    _pc_project_prop(base, pose->position, BASE_UP, eye);
    draw_cell(g, scene->cone_stand, 16, 8, get_step(pose->angle, 16), 7, base,
              STAND_SIDE, pose->angle);
    draw_cell(g, scene->cone_stand, 16, 8, get_step(away, 16),
              (int)fminf(floorf(d / 45.9f), 6.0f), pose->position, STAND_SIDE,
              away);
}

/* Where it is drawn: its middle, the way its tip lies and its pose. */
static PC_CONE_POSE place(const PC_DRIVE_SCENE *scene, int body,
                          const PC_POSE *pose, const PC_VEC2 eye,
                          PC_VEC2 middle, float *heading)
{
    const PC_CONE *cone = &scene->cones[body - PC_WORLD_CONE];
    const PC_BODY *b = &scene->world.bodies[body];
    const float ahead =
        AHEAD * (1.0f - (float)cone->steps / PC_CONE_FALL_STEPS);

    *heading = pose->angle + cone->turn;
    middle[0] = pose->position[0] + cosf(*heading * DEG_TO_RAD) * ahead;
    middle[1] = pose->position[1] + sinf(*heading * DEG_TO_RAD) * ahead;

    return pc_get_cone_pose(cone, hypotf(b->velocity[0], b->velocity[1]),
                            hypotf(pose->position[0] - eye[0],
                                   pose->position[1] - eye[1]));
}

void _pc_draw_fallen_cone(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                          int body, const PC_POSE *pose, const PC_VEC2 eye)
{
    float heading;
    PC_VEC2 middle;
    const int p = (int)place(scene, body, pose, eye, middle, &heading);
    const float seen = get_away(pose, eye) + 180.0f - heading;

    draw_cell(g, scene->cone_fall, 24, 16,
              p % 3 * 8 + get_step(heading, 8), p / 3 * 8 + get_step(seen, 8),
              middle, FALL_SIDE, heading);
}

void _pc_get_cone_shade(const PC_DRIVE_SCENE *scene, int body,
                        const PC_POSE *pose, const PC_VEC2 eye,
                        PC_VEC2 points[6])
{
    /* x along the heading, y to its left, up; the two lying share one. */
    static const float standing[6][3] = {
        {-4.8f, -4.8f, 0}, {4.8f, -4.8f, 0},  {4.8f, 4.8f, 0},
        {-4.8f, 4.8f, 0},  {0, -0.8f, 16.0f}, {0, 0.8f, 16.0f}};
    static const float fallen[PC_CONE_LYING_NEAR + 1][6][3] = {
        {{-8.0f, -4.8f, 4.6f}, {0.5f, -4.8f, 0.1f}, {0.5f, 4.8f, 0.1f},
         {-8.0f, 4.8f, 4.6f}, {3.8f, -0.8f, 16.5f}, {3.8f, 0.8f, 16.5f}},
        {{-9.3f, -4.8f, 8.1f}, {-3.9f, -4.8f, 0.2f}, {-3.9f, 4.8f, 0.2f},
         {-9.3f, 4.8f, 8.1f}, {6.6f, -0.8f, 13.1f}, {6.6f, 0.8f, 13.1f}},
        {{-8.5f, -4.8f, 9.7f}, {-7.5f, -4.8f, 0.2f}, {-7.5f, 4.8f, 0.2f},
         {-8.5f, 4.8f, 9.7f}, {8.0f, -0.8f, 6.6f}, {8.0f, 0.8f, 6.6f}},
        {{-7.5f, -6.8f, 6.7f}, {-9.9f, 0, 0.3f}, {-7.5f, 6.8f, 6.7f},
         {-5.0f, 0, 13.0f}, {7.3f, -0.6f, 0.4f}, {7.7f, 0.6f, 1.5f}},
        {{-6.5f, -4.8f, 9.8f}, {-9.0f, -4.8f, 0.5f}, {-9.0f, 4.8f, 0.5f},
         {-6.5f, 4.8f, 9.8f}, {7.7f, -0.8f, 0.9f}, {7.7f, 0.8f, 0.9f}}};
    const float (*table)[3] = standing;
    float heading = pose->angle;
    PC_VEC2 middle = {pose->position[0], pose->position[1]};
    int i;

    if (scene->cones[body - PC_WORLD_CONE].fallen) {
        const int p = (int)place(scene, body, pose, eye, middle, &heading);

        table = fallen[p < PC_CONE_LYING_NEAR ? p : PC_CONE_LYING_NEAR];
    }
    for (i = 0; i < 6; i++) {
        const _PC_PART part = {table[i][0], table[i][1], table[i][2]};

        _pc_place_part(points[i], middle, heading, part);
        points[i][0] += _PC_CAST * part.up;
        points[i][1] += _PC_CAST * part.up;
    }
}
