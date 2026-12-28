/* The index of what stands still, by place. */
#include "pc/cells.h"

#include <math.h>
#include <string.h>

#include "world_internal.h"

#if PC_MAX_BUILDINGS > PC_MAX_CELL_ITEMS || PC_MAX_PROPS > PC_MAX_CELL_ITEMS || \
    PC_MAX_LIGHTS > PC_MAX_CELL_ITEMS || PC_MAX_RAILS > PC_MAX_CELL_ITEMS
#error "PC_MAX_CELL_ITEMS is too small"
#endif

#define SLACK 1.0f /* pixels, for what rounding leaves out */

/* The column or row; the outer ones take what is off the map. */
static int get_line(float position)
{
    const float line = floorf(position / PC_CELL_SIZE) + PC_CELL_SIDE / 2;

    return (int)fminf(fmaxf(line, 0.0f), PC_CELL_SIDE - 1.0f);
}

static int get_cell(const PC_VEC2 at)
{
    return get_line(at[1]) * PC_CELL_SIDE + get_line(at[0]);
}

void pc_fill_cells(PC_CELLS *c, PC_VEC2 *middles, int count, float reach)
{
    const int cells = PC_CELL_SIDE * PC_CELL_SIDE;
    int i;

    c->reach = reach;
    memset(c->first, 0, sizeof(c->first));
    for (i = 0; i < count; i++) {
        c->first[get_cell(middles[i])]++;
    }
    for (i = 1; i <= cells; i++) { /* where each cell ends */
        c->first[i] = (uint16_t)(c->first[i] + c->first[i - 1]);
    }
    for (i = count - 1; i >= 0; i--) { /* back to where it starts */
        c->items[--c->first[get_cell(middles[i])]] = (uint16_t)i;
    }
}

int pc_find_in_cells(const PC_CELLS *c, const PC_VEC2 low, const PC_VEC2 high,
                     uint16_t *found)
{
    const float reach = c->reach + SLACK;
    const int left = get_line(low[0] - reach);
    const int right = get_line(high[0] + reach);
    const int bottom = get_line(high[1] + reach);
    /* A bit for each item: read back, they are in order. */
    uint32_t seen[PC_MAX_CELL_ITEMS / 32] = {0};
    int row, i, k, count = 0;

    for (row = get_line(low[1] - reach); row <= bottom; row++) {
        const int end = c->first[row * PC_CELL_SIDE + right + 1];

        for (i = c->first[row * PC_CELL_SIDE + left]; i < end; i++) {
            seen[c->items[i] / 32] |= (uint32_t)1 << c->items[i] % 32;
        }
    }
    for (i = 0; i < PC_MAX_CELL_ITEMS / 32; i++) {
        for (k = 0; seen[i] != 0; k++, seen[i] >>= 1) {
            if (seen[i] & 1) {
                found[count++] = (uint16_t)(i * 32 + k);
            }
        }
    }
    return count;
}

void pc_index_world(PC_WORLD *w)
{
    PC_VEC2 middles[PC_MAX_CELL_ITEMS];
    float reach = 0.0f, lap = 0.0f;
    int i, k;

    for (i = 0; i < w->building_count; i++) {
        const PC_POLYGON *shape = &w->buildings[i].shape;

        middles[i][0] = shape->center[0];
        middles[i][1] = shape->center[1];
        for (k = 0; k < shape->count; k++) {
            reach = fmaxf(reach,
                          fmaxf(fabsf(shape->x[k] - shape->center[0]),
                                fabsf(shape->y[k] - shape->center[1])));
        }
    }
    pc_fill_cells(&w->building_cells, middles, w->building_count, reach);

    for (i = 0; i < w->props.count; i++) {
        middles[i][0] = w->props.items[i].foot[0];
        middles[i][1] = w->props.items[i].foot[1];
    }
    pc_fill_cells(&w->prop_cells, middles, w->props.count, 0.0f);

    reach = 0.0f;
    for (i = 0; i < w->rail_count; i++) {
        const PC_RAIL *rail = &w->rails[i];

        middles[i][0] = (rail->from[0] + rail->to[0]) / 2.0f;
        middles[i][1] = (rail->from[1] + rail->to[1]) / 2.0f;
        reach = fmaxf(reach, fmaxf(fabsf(rail->to[0] - middles[i][0]),
                                   fabsf(rail->to[1] - middles[i][1])));
        lap = fmaxf(lap, rail->lap);
    }
    pc_fill_cells(&w->rail_cells, middles, w->rail_count,
                  reach + lap + _PC_RAIL_BACK);

    for (i = 0; i < w->traffic.map.light_count; i++) {
        middles[i][0] = w->traffic.map.lights[i].foot[0];
        middles[i][1] = w->traffic.map.lights[i].foot[1];
    }
    pc_fill_cells(&w->light_cells, middles, w->traffic.map.light_count, 0.0f);
}
