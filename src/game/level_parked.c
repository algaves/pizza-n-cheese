/* A level's parked vehicles, and the fleet they come from. */
#include <string.h>

#include "level_internal.h"

const PC_FLEET_VEHICLE pc_fleet[PC_FLEET_KINDS] = {
    {"sedan", 40.0f, 15.0f, 1200.0f, 6.75f, 48.0f, 24.0f},
    {"delivery_a", 41.0f, 16.0f, 1200.0f, 6.75f, 51.0f, 25.5f},
    {"delivery_b", 42.0f, 16.0f, 1200.0f, 6.75f, 51.0f, 25.5f},
    {"delivery_c", 38.0f, 16.0f, 1200.0f, 6.75f, 48.0f, 24.0f},
};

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
