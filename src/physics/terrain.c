#include "pc/terrain.h"

#include <math.h>
#include <stddef.h>

/* Same order as PC_TERRAIN_TYPE: grip, stiffness, rolling, drag, slide, damping. */
static const PC_TERRAIN terrain_table[PC_TERRAIN_COUNT] = {
    {1.00f, 1.00f, 0.000f, 0.0f, 0.60f, 0.0f}, /* ASPHALT */
    {0.70f, 0.60f, 0.025f, 0.0f, 0.55f, 0.0f}, /* DIRT */
    {0.55f, 0.45f, 0.045f, 0.0f, 0.55f, 0.0f}, /* GRAVEL */
    {0.50f, 0.50f, 0.045f, 0.0f, 0.45f, 0.0f}, /* GRASS */
    {0.45f, 0.35f, 0.090f, 2.0f, 0.70f, 0.0f}, /* SAND */
    {0.40f, 0.30f, 0.070f, 5.0f, 0.50f, 0.5f}, /* MUD */
    {0.55f, 0.60f, 0.005f, 10.0f, 0.20f, 1.5f}, /* WATER */
    {0.12f, 0.15f, 0.000f, 0.0f, 0.08f, 0.0f}, /* ICE */
    {0.30f, 0.30f, 0.100f, 60.0f, 0.20f, 4.0f}, /* SEA */
};

const PC_TERRAIN *pc_get_terrain(PC_TERRAIN_TYPE type)
{
    if ((unsigned)type >= PC_TERRAIN_COUNT)
        type = PC_TERRAIN_ASPHALT;

    return &terrain_table[type];
}

PC_TERRAIN_TYPE pc_get_terrain_at(const PC_TERRAIN_MAP *map, float x, float y)
{
    if (map == NULL || map->tiles == NULL || !(map->tile_size > 0.0f))
        return PC_TERRAIN_ASPHALT;

    float fc = floorf((x - map->origin_x) / map->tile_size);
    float fr = floorf((y - map->origin_y) / map->tile_size);
    if (!(fc >= 0.0f && fc < map->columns && fr >= 0.0f && fr < map->rows))
        return map->outside;

    unsigned value = map->tiles[(int)fr * map->columns + (int)fc];
    if (value >= PC_TERRAIN_COUNT)
        return PC_TERRAIN_ASPHALT;

    return (PC_TERRAIN_TYPE)value;
}
