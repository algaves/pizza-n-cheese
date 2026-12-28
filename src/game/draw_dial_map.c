/*
 * The instrument with the map (DESIGN.md, "Instrument"), which the game keeps
 * but does not show: the map turning with the camera, its markers, the van and
 * north.
 */
#include "instrument_internal.h"

#define SIDES 32
#define GLASS 53.5f /* the map's radius */
#define VAN_Y 14.0f /* where the van is on it */
#define RIM 43.0f   /* a marker farther out stays here */
#define SEEN 20.0f  /* world pixels in one of the map's */

static void draw_map(const _PC_DIAL *d, const float at[2], float angle)
{
    const float side = 2.0f * _PC_MINIMAP_REACH;
    const float c = cosf(angle * _PC_DEG_TO_RAD), s = sinf(angle * _PC_DEG_TO_RAD);
    PC_VERTEX v[SIDES + 1];
    int indices[SIDES * 3];
    int i;

    for (i = 0; i <= SIDES; i++) {
        const float around = i * 360.0f / SIDES * _PC_DEG_TO_RAD;
        const float x = i == SIDES ? 0.0f : GLASS * cosf(around);
        const float y = i == SIDES ? 0.0f : GLASS * sinf(around);
        const float wx = at[0] + SEEN * (c * x + s * (y - VAN_Y));
        const float wy = at[1] + SEEN * (c * (y - VAN_Y) - s * x);

        v[i].x = d->x + x * d->scale;
        v[i].y = d->y + y * d->scale;
        v[i].u = fminf(fmaxf((wx + _PC_MINIMAP_REACH) / side, 0.0f), 1.0f);
        v[i].v = fminf(fmaxf((wy + _PC_MINIMAP_REACH) / side, 0.0f), 1.0f);
        v[i].color = (PC_COLOR){255, 255, 255, 255};
    }
    for (i = 0; i < SIDES; i++) {
        indices[3 * i] = SIDES;
        indices[3 * i + 1] = i;
        indices[3 * i + 2] = (i + 1) % SIDES;
    }
    pc_draw_geometry(d->g, d->in->map, v, SIDES + 1, indices, SIDES * 3);
}

#define APART 20.3f /* degrees of the rim that a marker takes */

/* Where a place falls on the dial; false if past the rim. */
static bool place(const float world[2], const float at[2], float angle,
                  float out[2])
{
    const float c = cosf(angle * _PC_DEG_TO_RAD), s = sinf(angle * _PC_DEG_TO_RAD);
    const float wx = world[0] - at[0], wy = world[1] - at[1];

    out[0] = (c * wx - s * wy) / SEEN;
    out[1] = VAN_Y + (s * wx + c * wy) / SEEN;

    return hypotf(out[0], out[1]) <= RIM;
}

/* The angle of the rim point on the line from the van to a place past it. */
static float find_bearing(const float p[2])
{
    /* |(0, VAN_Y) + t (x, y)| = RIM */
    const float x = p[0], y = p[1] - VAN_Y;
    const float a = x * x + y * y, b = VAN_Y * y;
    const float t = (sqrtf(b * b + a * (RIM * RIM - VAN_Y * VAN_Y)) - b) / a;

    return atan2f(VAN_Y + t * y, t * x) / _PC_DEG_TO_RAD;
}

/*
 * Every place on the map is marked, and past its rim only the nearest of each
 * kind, side by side where they would cover each other.
 */
static void draw_markers(const _PC_DIAL *d, const float at[2], float angle)
{
    static const PC_HUD kinds[2] = {PC_HUD_WRENCH, PC_HUD_FUEL};
    float bearing[2], nearest[2] = {INFINITY, INFINITY};
    float p[2];
    int i, k;

    for (i = 0; i < d->in->marker_count; i++) {
        k = d->in->markers[i].picture == kinds[1];
        if (place(d->in->markers[i].at, at, angle, p)) {
            _pc_put_dial(d, kinds[k], p[0], p[1]);
        } else if (hypotf(p[0], p[1] - VAN_Y) < nearest[k]) {
            nearest[k] = hypotf(p[0], p[1] - VAN_Y);
            bearing[k] = find_bearing(p);
        }
    }
    if (nearest[0] < INFINITY && nearest[1] < INFINITY) {
        const float between = remainderf(bearing[1] - bearing[0], 360.0f);

        if (fabsf(between) < APART) {
            const float push =
                copysignf((APART - fabsf(between)) / 2.0f, between);

            bearing[0] -= push;
            bearing[1] += push;
        }
    }
    for (k = 0; k < 2; k++) {
        if (nearest[k] < INFINITY) {
            _pc_put_dial(d, kinds[k], RIM * cosf(bearing[k] * _PC_DEG_TO_RAD),
                      RIM * sinf(bearing[k] * _PC_DEG_TO_RAD));
        }
    }
}

void _pc_draw_dial_map(const _PC_DIAL *d, const PC_WORLD *w, const float at[2],
                       float heading, float angle)
{
    const float north = angle * _PC_DEG_TO_RAD;

    draw_map(d, at, angle);
    _pc_draw_gauges(d->g, w, d->x, d->y, d->scale);
    draw_markers(d, at, angle);
    _pc_turn_dial(d, PC_HUD_PLAYER, 0.0f, VAN_Y, 14.0f, 18.0f,
                  heading + angle + 90.0f);
    _pc_put_dial(d, PC_HUD_NORTH, 44.5f * sinf(north), -44.5f * cosf(north));
}
