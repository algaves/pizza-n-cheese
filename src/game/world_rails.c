/* The rails of the bridges, as pieces that are solid. */
#include <math.h>

#include "level_internal.h"
#include "world_internal.h"

#define STEP 4.0f    /* pixels */
#define PIECE 64.0f  /* the longest, but for its laps */
/*
 * A piece goes on over the next ones, up to LAP, but draws back from the road
 * down to CUT more than the curve: who slides along finds no end in the way.
 */
#define LAP 50.0f
#define CUT 2.0f
#define BEND 0.1f    /* radians in one: it strays a pixel from the curve */

float _pc_get_rail_way(const PC_RAIL *rail, PC_VEC2 way)
{
    const float x = rail->to[0] - rail->from[0];
    const float y = rail->to[1] - rail->from[1];
    const float length = hypotf(x, y);

    way[0] = x / length;
    way[1] = y / length;

    return length;
}

void _pc_get_rail_place(const PC_RAIL *rail, const PC_VEC2 point,
                        PC_VEC2 place)
{
    const float x = point[0] - rail->from[0], y = point[1] - rail->from[1];
    PC_VEC2 way;

    _pc_get_rail_way(rail, way);
    place[0] = x * way[0] + y * way[1];
    place[1] = y * way[0] - x * way[1];
}

/* One side of a bridge. */
typedef struct SIDE {
    const PC_ROAD_NETWORK *network;
    const PC_ROAD_PATH *path;
    float right; /* the road's edge, from its centerline */
} SIDE;

static void get_face(PC_VEC2 face, const SIDE *s, float along)
{
    _pc_get_road_place(s->path, along, s->right, face);
}

/* False where another road crosses. */
static bool is_there(const SIDE *s, float along)
{
    const float out = copysignf(PC_RAIL_WIDTH / 2.0f, s->right);
    PC_ROAD_HIT road;
    PC_VEC2 middle;

    _pc_get_road_place(s->path, along, s->right + out, middle);
    pc_find_road(&road, s->network, middle[0], middle[1]);

    return road.roads == 0;
}

static float get_angle(const PC_VEC2 from, const PC_VEC2 to)
{
    return atan2f(to[1] - from[1], to[0] - from[0]);
}

/* As far from there as one straight piece goes, up to the end. */
static float find_piece_end(const SIDE *s, float from, float end)
{
    PC_VEC2 start, last, face;
    float along = fminf(from + STEP, end), first;

    get_face(start, s, from);
    get_face(last, s, along);
    first = get_angle(start, last);
    while (along < end) {
        const float next = fminf(along + STEP, end);

        get_face(face, s, next);
        if (next - from > PIECE ||
            fabsf(remainderf(get_angle(last, face) - first,
                             2.0f * 3.14159265f)) > BEND) {
            break;
        }
        along = next;
        last[0] = face[0];
        last[1] = face[1];
    }
    return along;
}

/* The piece between two places, its water on the right. */
static void set_rail(PC_RAIL *rail, const SIDE *s, float from, float to,
                     float lap)
{
    const bool left = s->right < 0.0f;
    const float start = left ? to : from, end = left ? from : to;
    PC_VEC2 past, place;
    int i;

    get_face(rail->from, s, start);
    get_face(rail->to, s, end);
    rail->lap = lap;
    for (i = 0; i < 2; i++) { /* it stays convex if the curve comes nearer */
        const float along = i == 0 ? start : end;

        get_face(past, s, along == from ? from - lap : to + lap);
        _pc_get_rail_place(rail, past, place);
        rail->cut[i] = fminf(CUT + fmaxf(place[1], 0.0f), _PC_RAIL_BACK / 2.0f);
    }
}

/* The pieces from one place to the other; false if there is no room. */
static bool add_run(PC_WORLD *w, const SIDE *s, float from, float to)
{
    const float lap = fminf(LAP, (to - from) / 2.0f - 1.0f);
    float along, next;

    if (lap <= 0.0f) {
        return true;
    }
    for (along = from + lap; along < to - lap - 0.5f; along = next) {
        next = find_piece_end(s, along, to - lap);
        if (w->rail_count == PC_MAX_RAILS) {
            return false;
        }
        set_rail(&w->rails[w->rail_count++], s, along, next, lap);
    }
    return true;
}

static bool add_side(PC_WORLD *w, const SIDE *s, const float rail[2])
{
    float from = -1.0f, along; /* from < 0: nothing to add yet */

    for (along = rail[0]; along <= rail[1]; along += STEP) {
        if (is_there(s, along)) {
            from = from < 0.0f ? along : from;
        } else if (from >= 0.0f) {
            if (!add_run(w, s, from, along - STEP)) {
                return false;
            }
            from = -1.0f;
        }
    }
    return from < 0.0f || add_run(w, s, from, rail[1]);
}

const char *_pc_add_rails(PC_WORLD *w, const PC_ROAD_NETWORK *network)
{
    int i, k;

    w->rail_count = 0;
    for (i = 0; i < network->count; i++) {
        const PC_ROAD_PATH *path = &network->paths[i];
        const SIDE left = {network, path, -path->width / 2.0f};
        const SIDE right = {network, path, path->width / 2.0f};

        for (k = 0; k < path->bridge_count; k++) {
            if (!add_side(w, &left, path->bridges[k].rails[0]) ||
                !add_side(w, &right, path->bridges[k].rails[1])) {
                return "too many pieces of bridge rails";
            }
        }
    }
    return network->bridges_full ? "a road has too many bridges"
           : network->span_lost  ? "a span is on no bridge"
                                 : NULL;
}
