/* A level's vehicles, parked or driving, and the fleet they come from. */
#include <math.h>
#include <string.h>

#include "level_internal.h"

const PC_FLEET_VEHICLE pc_fleet[PC_FLEET_KINDS] = {
    {"delivery_a", 41.0f, 16.0f, 1200.0f, 6.75f, 51.0f, 25.5f, {NULL}},
    {"delivery_b", 42.0f, 16.0f, 1500.0f, 6.75f, 51.0f, 25.5f, {NULL}},
    {"delivery_c", 38.0f, 16.0f, 1800.0f, 6.75f, 48.0f, 24.0f, {NULL}},
    {"hatchback", 35.0f, 15.0f, 1200.0f, 6.0f, 48.0f, 24.0f,
     {"ivory", "blue", "red"}},
    {"familiar", 41.0f, 16.0f, 1200.0f, 6.75f, 51.0f, 25.5f,
     {"silver", "burgundy", "champagne"}},
    {"wagon", 42.0f, 16.0f, 1200.0f, 6.75f, 51.0f, 25.5f,
     {"green", "blue", "terracotta"}},
    {"suv", 43.0f, 17.0f, 1200.0f, 7.5f, 51.0f, 25.5f,
     {"silver", "black", "olive"}},
    {"minivan", 44.0f, 17.0f, 1200.0f, 7.5f, 51.0f, 25.5f,
     {"silver", "teal", "bronze"}},
    {"ambulance", 50.0f, 19.0f, 1200.0f, 8.25f, 60.0f, 30.0f, {NULL}},
    {"police", 42.0f, 16.0f, 1700.0f, 6.75f, 51.0f, 25.5f, {NULL}},
    {"fire_engine", 62.0f, 22.0f, 3000.0f, 10.5f, 72.0f, 36.0f, {NULL}},
    {"delivery_d", 40.0f, 15.0f, 1000.0f, 6.75f, 48.0f, 24.0f, {NULL}},
};

const char *_pc_set_traffic(PC_LEVEL *level, char *const *words, int count)
{
    float n;

    if (count != 2 || !_pc_to_numbers(words + 1, &n, 1) || n != floorf(n) ||
        !(n >= 0.0f && n <= PC_MAX_TRAFFIC)) {
        return "expected: traffic <0-48>";
    }
    level->traffic_count = (int)n;

    return NULL;
}

const char *_pc_add_parked(PC_LEVEL *level, char *const *words, int count)
{
    static const char *const usage =
        "expected: parked <vehicle> <x> <y> <degrees>";
    float n[3];
    int kind = 0;

    if (count != 5) {
        return usage;
    }
    while (kind < PC_FLEET_KINDS && strcmp(words[1], pc_fleet[kind].name)) {
        kind++;
    }
    if (kind == PC_FLEET_KINDS) {
        return "unknown vehicle";
    }
    if (!_pc_to_numbers(words + 2, n, 3)) {
        return usage;
    }
    if (level->parked_count == PC_MAX_PARKED) {
        return "too many parked vehicles";
    }
    level->parked[level->parked_count].x = n[0];
    level->parked[level->parked_count].y = n[1];
    level->parked[level->parked_count].angle = n[2];
    level->parked[level->parked_count].kind = (PC_FLEET_KIND)kind;
    level->parked_count++;

    return NULL;
}
