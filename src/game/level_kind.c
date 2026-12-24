/* The words that describe a road, after its width. */
#include <stdlib.h>
#include <string.h>

#include "level_internal.h"

#define USAGE                                                                 \
    "expected: road <width> [street|avenue|boulevard] [lanes <n>] "           \
    "[oneway] [parking [left|right]]"

static bool take(char *const *words, int count, int *i, const char *word)
{
    if (*i >= count || strcmp(words[*i], word) != 0) {
        return false;
    }
    (*i)++;

    return true;
}

/* NULL if the lanes are possible and fit in the road. */
static const char *check_lanes(const PC_ROAD *road)
{
    const float median =
        road->type == PC_ROAD_BOULEVARD ? PC_MEDIAN_HALF : 0.0f;
    float room = road->width - 2.0f * median;
    int side;

    if (road->oneway && road->type == PC_ROAD_BOULEVARD) {
        return "a boulevard cannot be oneway";
    }
    if (!road->oneway && road->lanes % 2 != 0) {
        return "a two way road needs an even number of lanes";
    }
    for (side = PC_PARKING_LEFT; side <= PC_PARKING_RIGHT; side++) {
        room -= road->parking & side ? PC_PARKING_DEPTH : PC_EDGE_MARGIN;
    }
    return room >= (float)road->lanes * PC_MIN_LANE
               ? NULL
               : "the road is too narrow for its lanes";
}

const char *_pc_set_road_kind(PC_ROAD *road, char *const *words, int count)
{
    int i = 0;

    road->type = PC_ROAD_STREET;
    if (take(words, count, &i, "avenue")) {
        road->type = PC_ROAD_AVENUE;
    } else if (take(words, count, &i, "boulevard")) {
        road->type = PC_ROAD_BOULEVARD;
    } else {
        take(words, count, &i, "street");
    }
    road->lanes = road->type == PC_ROAD_STREET ? 2 : 4;
    if (take(words, count, &i, "lanes")) {
        char *end = NULL;
        const long n = i < count ? strtol(words[i], &end, 10) : 0;

        if (i >= count || *end != '\0' || n < 1 || n > PC_MAX_LANES) {
            return "lanes must be a number from 1 to 8";
        }
        road->lanes = (int)n;
        i++;
    }
    road->oneway = take(words, count, &i, "oneway");
    if (take(words, count, &i, "parking")) {
        road->parking = PC_PARKING_LEFT | PC_PARKING_RIGHT;
        if (take(words, count, &i, "left")) {
            road->parking = PC_PARKING_LEFT;
        } else if (take(words, count, &i, "right")) {
            road->parking = PC_PARKING_RIGHT;
        }
    }
    if (i != count) {
        return USAGE;
    }
    /* A bare width may be as narrow as it likes. */
    return count > 0 ? check_lanes(road) : NULL;
}
