/* The islands, areas and paths of a level: what each is, then its points. */
#include <string.h>

#include "level_internal.h"

const char *_pc_start_shape(_PC_PARSER *p, char *const *words, int count,
                            int line)
{
    PC_LEVEL *level = p->level;
    const bool island = words[0][0] == 'i', path = words[0][0] == 'p';
    PC_SHAPE shape = {0};

    if (path) {
        if (count != 3 || !_pc_to_numbers(words + 1, &shape.width, 1)) {
            return "expected: path <width> <surface>";
        }
        if (!(shape.width > 0.0f)) {
            return "a path's width must be positive";
        }
    } else if (count == 3 && !island && strcmp(words[2], "stone") == 0) {
        shape.stone = true;
    } else if (count != 2) {
        return island ? "expected: island <surface>"
                      : "expected: area <surface> [stone]";
    }
    shape.surface = _pc_find_surface(words[path ? 2 : 1]);
    if (shape.surface == PC_SURFACES) {
        return "unknown surface";
    }
    if (island ? level->island_count == PC_MAX_ISLANDS
               : level->cover_count == PC_MAX_COVERS) {
        return island ? "too many islands" : "too many areas and paths";
    }
    if (island) {
        p->shape = &level->islands[level->island_count++];
    } else {
        p->shape = &level->covers[level->cover_count++];
        shape.order = level->zone_count + level->cover_count;
    }
    *p->shape = shape;
    p->open_line = line;

    return NULL;
}

static const char *close_shape(_PC_PARSER *p, bool closed)
{
    PC_SHAPE *shape = p->shape;

    if (!closed && shape->width == 0.0f) {
        return "an island or an area ends with close";
    }
    if (shape->count < (closed ? 3 : 2)) {
        return closed ? "a closed curve needs at least three points"
                      : "a path needs at least two points";
    }
    shape->closed = closed;
    p->shape = NULL;

    return NULL;
}

const char *_pc_continue_shape(_PC_PARSER *p, char *const *words, int count)
{
    PC_SHAPE *shape = p->shape;
    const bool island = shape < p->level->islands + PC_MAX_ISLANDS &&
                        shape >= p->level->islands;
    float n[3] = {0.0f, 0.0f, 0.0f};

    if (_pc_is_statement(words[0])) {
        return "unterminated island, area or path: expected a point, close or "
               "end";
    }
    if (count == 1 &&
        (strcmp(words[0], "close") == 0 || strcmp(words[0], "end") == 0)) {
        return close_shape(p, words[0][0] == 'c');
    }
    if (count < 2 || count > (island ? 3 : 2) ||
        !_pc_to_numbers(words, n, count) || n[2] < 0.0f) {
        return island ? "expected: <x> <y> [<beach>] or close"
                      : "expected: <x> <y>, close or end";
    }
    if (shape->count == PC_MAX_SHAPE_POINTS) {
        return "too many points in an island, an area or a path";
    }
    shape->points[shape->count][0] = n[0];
    shape->points[shape->count][1] = n[1];
    shape->beach[shape->count] = n[2];
    shape->count++;

    return NULL;
}
