/* The items that a level places. */
#include <string.h>

#include "level_internal.h"

const char *_pc_add_item(PC_LEVEL *level, char *const *words, int count)
{
    static const char *const names[PC_ITEM_KINDS] = {
        [PC_ITEM_FUEL] = "fuel",
        [PC_ITEM_WRENCH] = "wrench",
        [PC_ITEM_HELM] = "helm",
    };
    PC_ITEM item = {{0.0f, 0.0f}, 0, 0};

    if (count != 4 || !_pc_to_numbers(words + 2, item.at, 2)) {
        return "expected: item <kind> <x> <y>";
    }
    while (item.kind < PC_ITEM_KINDS &&
           strcmp(words[1], names[item.kind]) != 0) {
        item.kind++;
    }
    if (item.kind == PC_ITEM_KINDS) {
        return "unknown item";
    }
    if (level->item_count == PC_MAX_ITEMS) {
        return "too many items";
    }
    level->items[level->item_count++] = item;

    return NULL;
}
