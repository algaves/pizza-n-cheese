#include "pc/ground_cache.h"

#include <math.h>

#include "pc/bake.h"

#define DEG_TO_RAD (3.14159265358979323846f / 180.0f)
#define MOMENTS 7 /* looked at from the camera's place to the one ahead */

/* The slots repeat over the grid, so a window's cells have one each. */
static int get_slot(const PC_GROUND_CACHE *c, int cell)
{
    return cell / c->side % PC_GROUND_WINDOW * PC_GROUND_WINDOW +
           cell % c->side % PC_GROUND_WINDOW;
}

void pc_init_ground_cache(PC_GROUND_CACHE *c, int side)
{
    int i;

    c->side = side;
    c->baking = -1;
    c->row = 0;
    for (i = 0; i < PC_GROUND_SLOTS; i++) {
        c->cells[i] = -1;
    }
}

float pc_get_ground_origin(const PC_GROUND_CACHE *c)
{
    return -c->side * PC_CHUNK_PIXELS / 2.0f;
}

int pc_get_ground_slot(const PC_GROUND_CACHE *c, int column, int row)
{
    const int cell = row * c->side + column;
    int slot;

    if (column < 0 || row < 0 || column >= c->side || row >= c->side) {
        return -1;
    }
    slot = get_slot(c, cell);

    return c->cells[slot] == cell ? slot : -1;
}

/* From a point to the nearest one of the square cell centred at (x, y). */
static float get_distance(const PC_VEC2 point, float x, float y)
{
    const float half = PC_CHUNK_PIXELS / 2.0f;

    return hypotf(fmaxf(fabsf(point[0] - x) - half, 0.0f),
                  fmaxf(fabsf(point[1] - y) - half, 0.0f));
}

static int get_cell_index(const PC_GROUND_CACHE *c, float position)
{
    return (int)floorf((position - pc_get_ground_origin(c)) / PC_CHUNK_PIXELS);
}

/* True if the cell centred (dx, dy) from the middle of the view may show. */
static bool is_seen(const PC_GROUND_SIGHT *sight, float dx, float dy)
{
    const float cosine = cosf(sight->angle * DEG_TO_RAD);
    const float sine = sinf(sight->angle * DEG_TO_RAD);
    const float reach =
        (fabsf(cosine) + fabsf(sine)) * PC_CHUNK_PIXELS / 2.0f;

    return fabsf(cosine * dx - sine * dy) < sight->half[0] + reach &&
           fabsf(sine * dx + cosine * dy) < sight->half[1] + reach;
}

/* The first of the MOMENTS on the way ahead that sees it, or MOMENTS. */
static int find_moment(const PC_GROUND_SIGHT *sight, float x, float y)
{
    int i;

    for (i = 0; i < MOMENTS; i++) {
        const float t = (float)i / (MOMENTS - 1);
        const float dx =
            x - sight->center[0] - (sight->ahead[0] - sight->center[0]) * t;
        const float dy =
            y - sight->center[1] - (sight->ahead[1] - sight->center[1]) * t;

        if (is_seen(sight, dx, dy)) {
            break;
        }
    }
    return i;
}

bool pc_plan_ground(PC_GROUND_CACHE *c, const PC_GROUND_SIGHT *sight)
{
    const int left =
        get_cell_index(c, sight->center[0]) - PC_GROUND_WINDOW / 2;
    const int top = get_cell_index(c, sight->center[1]) - PC_GROUND_WINDOW / 2;
    const float origin = pc_get_ground_origin(c);
    const float reach = hypotf(sight->half[0], sight->half[1]) + sight->margin;
    float least = 0.0f;
    int best = -1, soonest = 0, i;

    for (i = 0; i < PC_GROUND_SLOTS; i++) {
        const int column = left + i % PC_GROUND_WINDOW;
        const int row = top + i / PC_GROUND_WINDOW;
        const int cell = row * c->side + column;
        const float x = origin + (column + 0.5f) * PC_CHUNK_PIXELS;
        const float y = origin + (row + 0.5f) * PC_CHUNK_PIXELS;
        float distance;
        int moment;

        if (column < 0 || row < 0 || column >= c->side || row >= c->side) {
            continue;
        }
        if (cell == c->baking) {
            return true;
        }
        if (c->cells[get_slot(c, cell)] == cell) {
            continue;
        }
        distance = get_distance(sight->center, x, y);
        moment = find_moment(sight, x, y);
        if (moment == MOMENTS && distance >= reach) {
            continue;
        }
        if (best < 0 || moment < soonest ||
            (moment == soonest && distance < least)) {
            best = cell;
            soonest = moment;
            least = distance;
        }
    }
    c->baking = best;
    c->row = 0;

    return best >= 0;
}

int pc_finish_ground(PC_GROUND_CACHE *c)
{
    const int slot = get_slot(c, c->baking);

    c->cells[slot] = c->baking;
    c->baking = -1;

    return slot;
}
