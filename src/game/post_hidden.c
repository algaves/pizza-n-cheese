/*
 * The posts against the buildings, which are drawn after them: the eye is
 * high, so a building hides of a post only what is below the ray over its
 * edge. What is over that goes over the buildings.
 */
#include <math.h>

#include "pc/building_view.h"

#include "draw_prop_internal.h"

#define DEG_TO_RAD 0.017453293f
#define MARGIN 3.0f /* for the eaves and the widths */
#define STEP 2.0f   /* between the points that are tried */
/* A building that hides a post's head up to here takes the whole post. */
#define HEAD_UP 45.0f
#define POLE_TOP 39.0f

static bool is_inside(const PC_BUILDING *b, const PC_VEC2 point)
{
    const float c = cosf(b->angle * DEG_TO_RAD);
    const float s = sinf(b->angle * DEG_TO_RAD);
    const float x = point[0] - (b->left + b->width / 2.0f);
    const float y = point[1] - (b->top + b->height / 2.0f);

    return fabsf(x * c + y * s) <= b->width / 2.0f + MARGIN &&
           fabsf(y * c - x * s) <= b->height / 2.0f + MARGIN;
}

/* What the building hides at the point: from the ground up to this height. */
static float hide(const PC_BUILDING *b, const PC_VEC2 point,
                  const PC_VEC2 eye)
{
    const float top = (float)b->floors * PC_FLOOR_HEIGHT;
    const float x = eye[0] - point[0], y = eye[1] - point[1];
    const float length = hypotf(x, y);
    /* Farther from the point than this, the ray to it is over the building. */
    const float reach = length * fminf(top / PC_EYE_HEIGHT, 1.0f);
    const int steps = (int)(reach / STEP) + 1;
    int i;

    for (i = 0; i <= steps; i++) {
        const float share =
            length > 0.0f ? reach / length * (float)i / (float)steps : 0.0f;
        const PC_VEC2 at = {point[0] + x * share, point[1] + y * share};

        if (is_inside(b, at)) {
            return share < 1.0f ? (top - PC_EYE_HEIGHT * share) / (1.0f - share)
                                : 0.0f;
        }
    }
    return 0.0f;
}

float _pc_get_hidden_height(const PC_DRIVE_SCENE *scene, const PC_VEC2 point,
                            const PC_VEC2 eye)
{
    const PC_VEC2 low = {fminf(point[0], eye[0]) - MARGIN,
                         fminf(point[1], eye[1]) - MARGIN};
    const PC_VEC2 high = {fmaxf(point[0], eye[0]) + MARGIN,
                          fmaxf(point[1], eye[1]) + MARGIN};
    uint16_t found[PC_MAX_CELL_ITEMS];
    const int count =
        pc_find_in_cells(&scene->world.building_cells, low, high, found);
    float height = 0.0f;
    int i;

    for (i = 0; i < count; i++) {
        height = fmaxf(height,
                       hide(&scene->level.buildings[found[i]], point, eye));
    }
    return height;
}

bool _pc_is_post_behind(const PC_DRIVE_SCENE *scene, const PC_VEC2 foot,
                        const PC_VEC2 head, const PC_VEC2 eye, float *base)
{
    bool behind;

    *base = _pc_get_hidden_height(scene, foot, eye);
    /* With no pole left the arm would hang in the air over the roof. */
    behind = *base >= POLE_TOP ||
             _pc_get_hidden_height(scene, head, eye) > HEAD_UP;
    if (behind) {
        *base = 0.0f; /* it is drawn whole: the buildings cover it */
    }
    return behind;
}
