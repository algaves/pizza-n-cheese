/* The statements of a level file, already cut into words. */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "level_internal.h"
#include "pc/people.h"

/* Reads count finite numbers. */
bool _pc_to_numbers(char *const *words, float *numbers, int count)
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

/* The words after a building's size; false if any is unknown. */
static bool set_building_look(PC_BUILDING *b, char *const *words, int count)
{
    static const char *const kinds[PC_BUILDING_KINDS] = {
        "",       "home",      "shop",  "office",
        "warehouse", "clock", "market"};
    float floors;
    int i = 0, k;

    if (i < count && strcmp(words[i], "floors") == 0) {
        if (i + 1 >= count || !_pc_to_numbers(words + i + 1, &floors, 1) ||
            !(floors >= 1.0f && floors <= PC_MAX_FLOORS) ||
            floors != floorf(floors)) {
            return false;
        }
        b->floors = (int)floors;
        i += 2;
    }
    if (i < count) {
        for (k = 1; k < PC_BUILDING_KINDS; k++) {
            if (strcmp(words[i], kinds[k]) == 0) {
                b->kind = (PC_BUILDING_KIND)k;
                i++;
                break;
            }
        }
    }
    return i == count;
}

/* By its type. */
static const char *add_look(PC_LEVEL *level, char *const *words, int count)
{
    const PC_BUILDING_LOOK *look = pc_find_building_look(words[1]);
    float at[2], angle = 0.0f;

    if ((count != 4 && count != 6) || !_pc_to_numbers(words + 2, at, 2) ||
        (count == 6 && (strcmp(words[4], "angle") != 0 ||
                        !_pc_to_numbers(words + 5, &angle, 1) ||
                        !_pc_is_heading(angle)))) {
        return "expected: building <name> <x> <y> [angle <0-359>]";
    }
    if (look == NULL) {
        return "unknown building";
    }
    if (level->building_count == PC_MAX_BUILDINGS) {
        return "too many buildings";
    }
    level->buildings[level->building_count++] = (PC_BUILDING){
        at[0] - look->width / 2.0f, at[1] - look->height / 2.0f,
        look->width, look->height, look->floors, PC_BUILDING_PLAIN, angle,
        look};

    return NULL;
}

const char *_pc_add_building(PC_LEVEL *level, char *const *words, int count)
{
    static const char *const usage =
        "expected: building <left> <top> <width> <height> [floors <1-4>] "
        "[kind]";
    PC_BUILDING building = {0};
    float n[4];

    if (count > 1 && !_pc_to_numbers(words + 1, n, 1)) {
        return add_look(level, words, count);
    }
    building.floors = 1;
    if (count < 5 || !_pc_to_numbers(words + 1, n, 4) ||
        !set_building_look(&building, words + 5, count - 5)) {
        return usage;
    }
    if (!(n[2] > 0.0f && n[3] > 0.0f)) {
        return "a building's width and height must be positive";
    }
    if (level->building_count == PC_MAX_BUILDINGS) {
        return "too many buildings";
    }
    building.left = n[0];
    building.top = n[1];
    building.width = n[2];
    building.height = n[3];
    level->buildings[level->building_count++] = building;

    return NULL;
}

const char *_pc_add_zone(PC_LEVEL *level, char *const *words, int count)
{
    float n[4];
    PC_ZONE *zone;
    PC_SURFACE surface;

    if (count < 6 || count > 7 || !_pc_to_numbers(words + 2, n, 4) ||
        (count == 7 && strcmp(words[6], "square") != 0)) {
        return "expected: zone <surface> <left> <top> <width> <height> "
               "[square]";
    }
    surface = _pc_find_surface(words[1]);
    if (surface == PC_SURFACES) {
        return "unknown surface";
    }
    if (!(n[2] > 0.0f && n[3] > 0.0f)) {
        return "a zone's width and height must be positive";
    }
    if (level->zone_count == PC_MAX_ZONES) {
        return "too many zones";
    }
    zone = &level->zones[level->zone_count++];
    zone->surface = surface;
    zone->order = level->zone_count + level->cover_count;
    zone->left = n[0];
    zone->top = n[1];
    zone->width = n[2];
    zone->height = n[3];
    zone->square = count == 7;

    return NULL;
}

const char *_pc_start_road(_PC_PARSER *p, char *const *words, int count,
                           int line)
{
    float width;
    const char *problem;

    if (count < 2 || !_pc_to_numbers(words + 1, &width, 1)) {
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
    p->open_line = line;
    problem = _pc_set_road_kind(p->road, words + 2, count - 2);

    return problem;
}

/* A line inside a road: a point, "close" or "end". */
const char *_pc_continue_road(_PC_PARSER *p, char *const *words, int count)
{
    PC_ROAD *road = p->road;
    float n[2];

    if (_pc_is_statement(words[0])) {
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
    if (count != 2 || !_pc_to_numbers(words, n, 2)) {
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

const char *_pc_add_ramp(PC_LEVEL *level, char *const *words, int count)
{
    float n[5];
    PC_RAMP_LINE *r;

    if ((count != 6 && !(count == 7 && strcmp(words[6], "sand") == 0)) ||
        !_pc_to_numbers(words + 1, n, 5) || n[3] <= 0.0f || n[4] <= 0.0f) {
        return "expected: ramp <x> <y> <degrees> <length> <width> [sand]";
    }
    if (level->ramp_count == PC_MAX_RAMPS) {
        return "too many ramps";
    }
    r = &level->ramps[level->ramp_count++];
    r->x = n[0];
    r->y = n[1];
    r->angle = n[2];
    r->length = n[3];
    r->width = n[4];
    r->sand = count == 7;
    return NULL;
}

const char *_pc_add_split(PC_LEVEL *level, char *const *words, int count)
{
    PC_VEC2 at;

    if (count != 3 || !_pc_to_numbers(words + 1, at, 2)) {
        return "expected: split <x> <y>";
    }
    if (level->split_count == PC_MAX_SPLITS) {
        return "too many splits";
    }
    level->splits[level->split_count][0] = at[0];
    level->splits[level->split_count++][1] = at[1];

    return NULL;
}

const char *_pc_add_span(PC_LEVEL *level, char *const *words, int count)
{
    PC_VEC2 at;

    if (count != 3 || !_pc_to_numbers(words + 1, at, 2)) {
        return "expected: span <x> <y>";
    }
    if (level->span_count == PC_MAX_SPANS) {
        return "too many spans";
    }
    level->spans[level->span_count][0] = at[0];
    level->spans[level->span_count++][1] = at[1];

    return NULL;
}

/* False if the word is no kind of person, or one that is in the cast. */
static bool add_to_cast(PC_LEVEL *level, const char *name)
{
    int kind = 0, i;

    while (kind < PC_PERSON_KINDS && strcmp(name, pc_people[kind].name) != 0) {
        kind++;
    }
    for (i = 0; i < level->cast_count; i++) {
        if (level->cast[i] == kind) {
            return false;
        }
    }
    if (kind == PC_PERSON_KINDS) {
        return false;
    }
    level->cast[level->cast_count++] = (uint8_t)kind;

    return true;
}

const char *_pc_set_people(PC_LEVEL *level, char *const *words, int count)
{
    static const PC_PERSON_KIND usual[] = {
        PC_PERSON_STUDENT, PC_PERSON_SUNHAT,  PC_PERSON_GROWER,
        PC_PERSON_PARASOL, PC_PERSON_KID,     PC_PERSON_SHOPPER,
        PC_PERSON_SCARF,   PC_PERSON_POSTAL_WOMAN};
    float n;
    int i;

    if (count < 2 || !_pc_to_numbers(words + 1, &n, 1) || n < 0.0f ||
        n != floorf(n)) {
        return "expected: people <count> [name ...]";
    }
    if (n > (float)PC_MAX_PEOPLE) {
        return "too many people";
    }
    if (count - 2 > PC_MAX_CAST) {
        return "too many kinds of people";
    }
    level->people_count = (int)n;
    level->cast_count = 0;
    for (i = 2; i < count; i++) {
        if (!add_to_cast(level, words[i])) {
            return "unknown or repeated kind of person";
        }
    }
    for (i = 0; count == 2 && i < (int)(sizeof(usual) / sizeof(usual[0]));
         i++) {
        level->cast[level->cast_count++] = (uint8_t)usual[i];
    }
    return NULL;
}

const char *_pc_set_events(PC_LEVEL *level, char *const *words, int count)
{
    if (count != 2 || strcmp(words[1], "on") != 0) {
        return "expected: events on";
    }
    level->events = true;

    return NULL;
}
