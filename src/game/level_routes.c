/* The boats' ways, as a level gives them. */
#include <math.h>
#include <string.h>

#include "level_internal.h"

const char *_pc_start_sea_route(_PC_PARSER *p, char *const *words, int count,
                                int line)
{
    PC_LEVEL_ROUTE *route = &p->level->routes[p->level->route_count];
    float n;

    if (count != 3 || !_pc_to_numbers(words + 2, &n, 1) || !(n >= 1.0f) ||
        n > PC_MAX_ROUTE_BOATS || n != floorf(n)) {
        return "expected: route <boat> <1-8>";
    }
    if (p->level->route_count == PC_MAX_SEA_ROUTES) {
        return "too many routes";
    }
    route->boat = pc_find_boat(words[1]);
    if (route->boat >= PC_BOAT_CARGO) {
        return "unknown boat, or a ship, which does not sail";
    }
    route->boats = (int)n;
    p->level->route_count++;
    p->route = route;
    p->open_line = line;

    return NULL;
}

const char *_pc_continue_sea_route(_PC_PARSER *p, char *const *words, int count)
{
    PC_LEVEL_ROUTE *route = p->route;

    if (_pc_is_statement(words[0])) {
        return "unterminated route: expected a point or close";
    }
    if (count == 1 && strcmp(words[0], "close") == 0) {
        p->route = NULL;
        return route->count < 3 ? "a route needs at least three points" : NULL;
    }
    if (count != 2 || route->count == PC_MAX_SEA_ROUTE_POINTS ||
        !_pc_to_numbers(words, route->points[route->count], 2)) {
        return route->count == PC_MAX_SEA_ROUTE_POINTS
                   ? "too many points in a route"
                   : "expected: <x> <y> or close";
    }
    route->count++;

    return NULL;
}
