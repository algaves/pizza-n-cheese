/*
 * The instrument in the corner (DESIGN.md, "Instrument"): the map turning with
 * the camera, the speed, the fuel, the engine and the van's sides. Places are
 * pixels of the 640 x 480 screen from its middle, x right and y down.
 */
#include <math.h>

#include "drive_scene_internal.h"

#define DEG_TO_RAD (3.14159265358979323846f / 180.0f)
#define SIDES 32
#define GLASS 53.5f  /* the map's radius */
#define VAN_Y 14.0f  /* where the van is on it */
#define RIM 43.0f    /* a marker farther out stays here */
#define SEEN 20.0f   /* world pixels in one of the map's */

typedef struct DIAL {
    PC_GRAPHICS *g;
    const PC_INSTRUMENT *in;
    float x, y, scale; /* its middle in the window */
} DIAL;

/* A picture, or a part of it, upright: width x height about (x, y). */
static void put(const DIAL *d, PC_HUD picture, float x, float y, float width,
                float height, float u0, float v0, float u1, float v1)
{
    const float left = d->x + (x - width / 2.0f) * d->scale;
    const float top = d->y + (y - height / 2.0f) * d->scale;

    pc_copy_texture_part(d->g, d->in->pictures[picture], u0, v0, u1, v1, left,
                         top, left + width * d->scale,
                         top + height * d->scale);
}

/* One made to its very size: copied 1 to 1. */
static void put_exact(const DIAL *d, PC_HUD picture, float x, float y)
{
    const PC_TEXTURE *texture = d->in->pictures[picture];
    const float w = (float)pc_get_texture_width(texture);
    const float h = (float)pc_get_texture_height(texture);
    const float left = floorf(d->x + x * d->scale - w / 2.0f + 0.5f);
    const float top = floorf(d->y + y * d->scale - h / 2.0f + 0.5f);

    pc_copy_texture_part(d->g, texture, 0.0f, 0.0f, 1.0f, 1.0f, left, top,
                         left + w, top + h);
}

/* Turned about its own middle, degrees clockwise. */
static void turn(const DIAL *d, PC_HUD picture, float x, float y, float width,
                 float height, float angle)
{
    PC_SPRITE sprite = {d->in->pictures[picture], width * d->scale,
                        height * d->scale};

    pc_draw_sprite(d->g, &sprite, d->x + x * d->scale, d->y + y * d->scale,
                   angle * DEG_TO_RAD);
}

static void draw_map(const DIAL *d, const float at[2], float angle)
{
    const float side = 2.0f * _PC_MINIMAP_REACH;
    const float c = cosf(angle * DEG_TO_RAD), s = sinf(angle * DEG_TO_RAD);
    PC_VERTEX v[SIDES + 1];
    int indices[SIDES * 3];
    int i;

    for (i = 0; i <= SIDES; i++) {
        const float around = i * 360.0f / SIDES * DEG_TO_RAD;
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
    const float c = cosf(angle * DEG_TO_RAD), s = sinf(angle * DEG_TO_RAD);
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

    return atan2f(VAN_Y + t * y, t * x) / DEG_TO_RAD;
}

/*
 * Every place on the map is marked, and past its rim only the nearest of each
 * kind, side by side where they would cover each other.
 */
static void draw_markers(const DIAL *d, const float at[2], float angle)
{
    static const PC_HUD kinds[2] = {PC_HUD_WRENCH, PC_HUD_FUEL};
    float bearing[2], nearest[2] = {INFINITY, INFINITY};
    float p[2];
    int i, k;

    for (i = 0; i < d->in->marker_count; i++) {
        k = d->in->markers[i].picture == kinds[1];
        if (place(d->in->markers[i].at, at, angle, p)) {
            put_exact(d, kinds[k], p[0], p[1]);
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
            put_exact(d, kinds[k], RIM * cosf(bearing[k] * DEG_TO_RAD),
                      RIM * sinf(bearing[k] * DEG_TO_RAD));
        }
    }
}

/* The van's four sides, as sound, dented or wrecked. */
static void draw_zones(const DIAL *d, const PC_DAMAGE *damage)
{
    static const struct {
        PC_DAMAGE_ZONE zone;
        float left, top, width, height, x, y;
    } parts[] = {
        {PC_ZONE_FRONT, 0, 0, 14, 7, 0.0f, 61.0f},
        {PC_ZONE_LEFT, 0, 7, 7, 12, -3.5f, 70.5f},
        {PC_ZONE_RIGHT, 7, 7, 7, 12, 3.5f, 70.5f},
        {PC_ZONE_REAR, 0, 19, 14, 7, 0.0f, 80.0f},
    };
    int i;

    for (i = 0; i < 4; i++) {
        const float left =
            parts[i].left + 14.0f * pc_get_zone_look(damage, parts[i].zone);

        put(d, PC_HUD_ZONES, parts[i].x, parts[i].y, parts[i].width,
            parts[i].height, left / 42.0f, parts[i].top / 26.0f,
            (left + parts[i].width) / 42.0f,
            (parts[i].top + parts[i].height) / 26.0f);
    }
}

/* Three figures, blank in place of leading zeros. */
static void draw_number(const DIAL *d, int number)
{
    const int figures[3] = {number >= 100 ? number / 100 : 10,
                            number >= 10 ? number / 10 % 10 : 10, number % 10};
    int i;

    for (i = 0; i < 3; i++) {
        const float left = 6.0f * figures[i];

        put(d, PC_HUD_DIGITS, -27.5f + 6.0f * i, 64.0f, 6.0f, 10.0f,
            left / 68.0f, 0.0f, (left + 6.0f) / 68.0f, 1.0f);
    }
}

void _pc_draw_instrument(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                         const float at[2], float heading, float angle)
{
    const PC_WORLD *w = &scene->world;
    const float speed = pc_get_player_speed(w);
    const float north = angle * DEG_TO_RAD;
    DIAL d = {g, &scene->instrument, 0.0f, 0.0f, scene->instrument.scale};
    float pointer;
    int width, height;

    if (d.scale <= 0.0f) {
        return;
    }
    pc_get_graphics_size(g, &width, &height);
    d.x = width - 88.0f * d.scale;
    d.y = height - 90.0f * d.scale;

    draw_map(&d, at, angle);
    _pc_draw_gauges(g, w, d.x, d.y, d.scale);
    draw_markers(&d, at, angle);
    turn(&d, PC_HUD_PLAYER, 0.0f, VAN_Y, 14.0f, 18.0f, heading + angle + 90.0f);
    put_exact(&d, PC_HUD_NORTH, 44.5f * sinf(north), -44.5f * cosf(north));
    put_exact(&d, PC_HUD_FRAME, 0.0f, 1.0f);
    draw_zones(&d, &w->car_damage);
    draw_number(&d, (int)fminf(speed + 0.5f, 999.0f));
    put_exact(&d, PC_HUD_SHUTTER, 21.5f, 64.0f);
    turn(&d, PC_HUD_NEEDLE, -53.0f, 53.0f, 8.0f, 30.0f,
         -100.0f + 200.0f * w->fuel);
    turn(&d, PC_HUD_NEEDLE, 53.0f, 53.0f, 8.0f, 30.0f,
         100.0f - 200.0f * w->car_damage.engine);
    pointer = -110.0f + 1.1f * fminf(speed, 200.0f);
    turn(&d, PC_HUD_POINTER, 73.0f * sinf(pointer * DEG_TO_RAD),
         -73.0f * cosf(pointer * DEG_TO_RAD), 10.0f, 18.0f, pointer);
}
