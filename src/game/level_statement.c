/* The statements of a level file, already cut into words. */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "level_internal.h"

/* Reads count finite numbers. */
static bool to_numbers(char *const *words, float *numbers, int count)
{
    int i;

    for (i = 0; i < count; i++) {
        char *end;

        numbers[i] = strtof(words[i], &end);
        if (end == words[i] || *end != '\0' || !isfinite(numbers[i])) {
            return false;
        }
    }
    return true;
}

const char *_pc_add_building(PC_LEVEL *level, char *const *words, int count)
{
    float n[4];
    PC_BUILDING *b;

    if (count != 5 || !to_numbers(words + 1, n, 4)) {
        return "expected: building <left> <top> <width> <height>";
    }
    if (!(n[2] > 0.0f && n[3] > 0.0f)) {
        return "a building's width and height must be positive";
    }
    if (level->building_count == PC_MAX_BUILDINGS) {
        return "too many buildings";
    }
    b = &level->buildings[level->building_count++];
    b->left = n[0];
    b->top = n[1];
    b->width = n[2];
    b->height = n[3];

    return NULL;
}

const char *_pc_add_zone(PC_LEVEL *level, char *const *words, int count)
{
    static const char *const names[PC_TERRAIN_COUNT] = {
        "asphalt", "dirt", "gravel", "grass", "sand", "mud", "water", "ice"};
    float n[4];
    PC_ZONE *zone;
    int type = 0;
    bool paved;

    if (count < 6 || count > 7 || !to_numbers(words + 2, n, 4) ||
        (count == 7 && strcmp(words[6], "square") != 0)) {
        return "expected: zone <terrain> <left> <top> <width> <height> "
               "[square]";
    }
    while (type < PC_TERRAIN_COUNT && strcmp(words[1], names[type]) != 0) {
        type++;
    }
    paved = strcmp(words[1], "paving") == 0;
    if (paved) {
        type = PC_TERRAIN_ASPHALT;
    }
    if (type == PC_TERRAIN_COUNT) {
        return "unknown terrain";
    }
    if (!(n[2] > 0.0f && n[3] > 0.0f)) {
        return "a zone's width and height must be positive";
    }
    if (level->zone_count == PC_MAX_ZONES) {
        return "too many zones";
    }
    zone = &level->zones[level->zone_count++];
    zone->terrain = (PC_TERRAIN_TYPE)type;
    zone->left = n[0];
    zone->top = n[1];
    zone->width = n[2];
    zone->height = n[3];
    zone->square = count == 7;
    zone->paved = paved;

    return NULL;
}

const char *_pc_start_road(_PC_PARSER *p, char *const *words, int count,
                           int line)
{
    float width;
    const char *problem;

    if (count < 2 || !to_numbers(words + 1, &width, 1)) {
        return "expected: road <width>";
    }
    if (!(width > 0.0f)) {
        return "a road's width must be positive";
    }
    if (p->level->road_count == PC_MAX_ROADS) {
        return "too many roads";
    }
    p->road = &p->level->roads[p->level->road_count++];
    p->road->width = width;
    p->road_line = line;
    problem = _pc_set_road_kind(p->road, words + 2, count - 2);

    return problem;
}

/* A line inside a road: a point, "close" or "end". */
const char *_pc_continue_road(_PC_PARSER *p, char *const *words, int count)
{
    PC_ROAD *road = p->road;
    float n[2];

    if (strcmp(words[0], "zone") == 0 || strcmp(words[0], "road") == 0 ||
        strcmp(words[0], "building") == 0) {
        return "unterminated road: expected a point, close or end";
    }
    if (count == 1 && (strcmp(words[0], "close") == 0 ||
                       strcmp(words[0], "end") == 0)) {
        if (road->count < 2) {
            return "a road needs at least two points";
        }
        road->closed = words[0][0] == 'c';
        p->road = NULL;
        return NULL;
    }
    if (count != 2 || !to_numbers(words, n, 2)) {
        return "expected: <x> <y>, close or end";
    }
    if (road->count == PC_MAX_ROAD_POINTS) {
        return "too many points in a road";
    }
    road->points[road->count][0] = n[0];
    road->points[road->count][1] = n[1];
    road->count++;

    return NULL;
}
