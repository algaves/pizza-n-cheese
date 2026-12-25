/* The props that a level places itself. */
#include <math.h>
#include <string.h>

#include "level_internal.h"

bool _pc_is_heading(float degrees)
{
    return degrees >= 0.0f && degrees < 360.0f && degrees == floorf(degrees);
}

const char *_pc_add_prop(PC_LEVEL *level, char *const *words, int count)
{
    static const char *const names[PC_LEVEL_PROP_KINDS] = {
        [PC_PROP_BASIL] = "basil",
        [PC_PROP_FIR] = "fir",
        [PC_PROP_PALM] = "palm",
        [PC_PROP_LAMP] = "lamp",
        [PC_PROP_LAMP_DOUBLE] = "lamp_double",
        [PC_PROP_PARASOL] = "parasol",
        [PC_PROP_BOAT] = "boat",
        [PC_PROP_SHIP] = "ship",
        [PC_PROP_CRANE] = "crane",
    };
    float n[3] = {0.0f, 0.0f, 0.0f};
    int kind = 0;

    if (count < 4 || count > 5 || !_pc_to_numbers(words + 2, n, count - 2) ||
        !_pc_is_heading(n[2])) {
        return "expected: prop <kind> <x> <y> [<0-359>]";
    }
    while (kind < PC_LEVEL_PROP_KINDS && strcmp(words[1], names[kind]) != 0) {
        kind++;
    }
    if (kind == PC_LEVEL_PROP_KINDS) {
        return "unknown prop";
    }
    if (pc_is_tree(kind) && count == 5) {
        return "a tree has no degrees";
    }
    if (level->prop_count == PC_MAX_PROPS) {
        return "too many props";
    }
    level->props[level->prop_count++] =
        (PC_PROP){{n[0], n[1]}, n[2], (uint8_t)kind, 0};

    return NULL;
}
