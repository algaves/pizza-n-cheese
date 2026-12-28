/* The buildings over the ground: which are in sight, and in what order. */
#include <math.h>

#include "pc/building_view.h"

#include "draw_building_internal.h"

#define DEG_TO_RAD 0.017453293f
#define MARGIN 18.0f /* pixels that awnings and edges stand out, at most */

/* How high the look's highest part is. */
static float get_top(const PC_BUILDING_LOOK *look)
{
    float top = look->form->high + look->form->ridge;
    int i;

    for (i = 0; i < look->form->block_count + look->block_count; i++) {
        top = fmaxf(top, pc_get_building_block(look, i)->high);
    }
    return top;
}

/*
 * What it is drawn as, its own look or the stand-in's, and which turns of its
 * pictures there are.
 */
static int find_look(const PC_DRIVE_SCENE *scene, const PC_BUILDING_LOOK *look,
                     bool there[4])
{
    int found = (int)(look - pc_building_looks), i;
    bool any = false;

    if (found < PC_DRAWN_LOOKS) {
        for (i = 0; i < 4; i++) {
            there[i] = scene->buildings[found][i].roof[0] != NULL;
            any = any || there[i];
        }
    }
    if (!any) {
        found = look->stand_in;
        for (i = 0; i < 4; i++) {
            there[i] = scene->buildings[found][i].roof[0] != NULL;
        }
    }
    return found;
}

/* False if it has no pictures. */
static bool set_solid(_PC_SOLID *solid, const PC_DRIVE_SCENE *scene,
                      const PC_BUILDING *b, const PC_VEC2 center, float zoom)
{
    const float turn = b->angle * DEG_TO_RAD;
    const PC_BUILDING_ART *turns;
    bool there[4];
    float x, y;
    int look;

    if (b->look == NULL) {
        return false;
    }
    look = find_look(scene, b->look, there);
    turns = scene->buildings[look];
    solid->quarters = pc_choose_building_turn(b->angle, there);
    if (solid->quarters < 0) {
        return false;
    }
    solid->art = &turns[solid->quarters];
    solid->look = &pc_building_looks[look];
    solid->middle[0] = b->left + b->width / 2.0f;
    solid->middle[1] = b->top + b->height / 2.0f;
    solid->c = cosf(turn);
    solid->s = sinf(turn);
    solid->stretch[0] = b->width / solid->look->width;
    solid->stretch[1] = b->height / solid->look->height;
    solid->stretch[2] = (float)b->floors / (float)solid->look->floors;
    solid->zoom = zoom;
    x = center[0] - solid->middle[0];
    y = center[1] - solid->middle[1];
    solid->eye[0] = (x * solid->c + y * solid->s) / solid->stretch[0];
    solid->eye[1] = (y * solid->c - x * solid->s) / solid->stretch[1];

    return true;
}

/* True if some of it, from the ground to its top, may be on the screen. */
static bool is_in_sight(const PC_DRIVE_SCENE *scene, const PC_BUILDING *b, const PC_VEC2 center, const _PC_SCOPE *scope)
{
    const bool plain = b->look == NULL;
    bool there[4];
    const PC_BUILDING_LOOK *look =
        plain ? NULL : &pc_building_looks[find_look(scene, b->look, there)];
    const float top =
        plain ? b->floors * PC_FLOOR_HEIGHT
              : fmaxf(get_top(look) * b->floors / look->floors,
                      b->floors * PC_FLOOR_HEIGHT);
    const float out =
        plain ? 0.0f
              : MARGIN * fmaxf(fmaxf(b->width / look->width,
                                     b->height / look->height), 1.0f);
    const float c = cosf(b->angle * DEG_TO_RAD);
    const float s = sinf(b->angle * DEG_TO_RAD);
    float low[2] = {INFINITY, INFINITY}, high[2] = {-INFINITY, -INFINITY};
    int i;

    for (i = 0; i < 8; i++) {
        const float x = (i & 1 ? 1.0f : -1.0f) * (b->width / 2.0f + out);
        const float y = (i & 2 ? 1.0f : -1.0f) * (b->height / 2.0f + out);
        const PC_VEC2 ground = {b->left + b->width / 2.0f + x * c - y * s,
                                b->top + b->height / 2.0f + x * s + y * c};
        PC_VEC2 at;

        pc_project_point(at, ground, center,
                         i & 4 ? pc_get_height_scale(top) : 1.0f);
        pc_transform_coordinates(&scope->view, &at[0], &at[1]);
        low[0] = fminf(low[0], at[0]);
        low[1] = fminf(low[1], at[1]);
        high[0] = fmaxf(high[0], at[0]);
        high[1] = fmaxf(high[1], at[1]);
    }
    /* A pixel more for what the CPU renderer rounds. */
    return low[0] < scope->width + 1.0f && high[0] > -1.0f &&
           low[1] < scope->height + 1.0f && high[1] > -1.0f;
}

void _pc_draw_buildings(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                        const PC_VEC2 center, const _PC_SCOPE *scope)
{
    const PC_LEVEL *level = &scene->level;
    const float *middle = scope->center;
    const float reach = scope->radius + 3.0f * MARGIN;
    /* Roofs lean away from center: if one shows, its walls lead back to it. */
    const PC_VEC2 low = {fminf(middle[0] - reach, center[0]),
                         fminf(middle[1] - reach, center[1])};
    const PC_VEC2 high = {fmaxf(middle[0] + reach, center[0]),
                          fmaxf(middle[1] + reach, center[1])};
    uint16_t found[PC_MAX_CELL_ITEMS];
    const int near =
        pc_find_in_cells(&scene->world.building_cells, low, high, found);
    int which[PC_MAX_BUILDINGS], order[PC_MAX_BUILDINGS];
    int count = 0, i;

    for (i = 0; i < near; i++) {
        if (is_in_sight(scene, &level->buildings[found[i]], center, scope)) {
            which[count++] = found[i];
        }
    }
    pc_sort_buildings(level->buildings, which, count, center, order);
    for (i = 0; i < count; i++) {
        const PC_BUILDING *b = &level->buildings[order[i]];
        _PC_SOLID solid;

        if (set_solid(&solid, scene, b, center, scope->zoom)) {
            _pc_draw_walls(g, &solid);
            _pc_draw_roof(g, &solid);
        } else {
            _pc_draw_block(g, scene, b, center, scope->zoom);
        }
    }
}
