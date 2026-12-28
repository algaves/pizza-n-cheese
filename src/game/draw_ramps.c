/*
 * A slipway (prototype): a concrete slope with grooves, stone curbs, lit sides,
 * its shadow and the foam where it enters the water. All in flat triangles,
 * shaded at their corners: the sun is in the north west, as for the buildings.
 */
#include <math.h>

#include "pc/building_view.h"

#include "relief_internal.h"

/* Short enough for a shadow's edge across the longest of them. */
#define STRIPS 24
#define ACROSS 8 /* bands of the slab */
#define CURB 9.0f
#define GROOVE_EVERY 13.0f

typedef struct SLOPE {
    PC_GRAPHICS *g;
    const PC_RAMP *r;
    float drop; /* to the sea */
    const float *eye;
    const uint8_t *light; /* what the buildings' shadows leave of it */
} SLOPE;

/* A corner: t down the ramp, across from its middle, at a height. */
static PC_VERTEX corner(const SLOPE *s, float t, float across, float height,
                        PC_COLOR color)
{
    const PC_RAMP *r = s->r;
    const float x = r->top[0] + r->axis[0] * r->length * t - r->axis[1] * across;
    const float y = r->top[1] + r->axis[1] * r->length * t + r->axis[0] * across;
    const float k = pc_get_height_scale(height);
    const float lit = _pc_get_wall_light(s->light, x, y);
    PC_VERTEX v;

    color.r = (uint8_t)(color.r * lit);
    color.g = (uint8_t)(color.g * lit);
    color.b = (uint8_t)(color.b * lit);
    v.x = s->eye[0] + (x - s->eye[0]) * k;
    v.y = s->eye[1] + (y - s->eye[1]) * k;
    v.u = v.v = 0.0f;
    v.color = color;

    return v;
}

static void quad(const SLOPE *s, PC_VERTEX a, PC_VERTEX b, PC_VERTEX c,
                 PC_VERTEX d)
{
    static const int indices[6] = {0, 1, 2, 0, 2, 3};
    const PC_VERTEX v[4] = {a, b, c, d};

    pc_draw_geometry(s->g, NULL, v, 4, indices, 6);
}

/* A strip across the ramp, from t0 down to t1, in pieces for its light. */
static void stripe(const SLOPE *s, float t0, float t1, float w, float h0,
                   float h1, PC_COLOR c0, PC_COLOR c1)
{
    const int n = (int)(w / 12.0f) + 1;
    int i;

    for (i = 0; i < n; i++) {
        const float a = -w + 2.0f * w * i / n, b = -w + 2.0f * w * (i + 1) / n;

        quad(s, corner(s, t0, a, h0, c0), corner(s, t1, a, h1, c1),
             corner(s, t1, b, h1, c1), corner(s, t0, b, h0, c0));
    }
}

/* Dry at the top, darker and greener where the water wets it. */
static PC_COLOR shade(float t, int lift)
{
    const float wet = t < 0.6f ? 0.0f : (t - 0.6f) / 0.4f;
    const PC_COLOR c = {(uint8_t)(204 + lift - 34 * t - 56 * wet),
                        (uint8_t)(198 + lift - 34 * t - 40 * wet),
                        (uint8_t)(184 + lift - 34 * t - 36 * wet), 255};

    return c;
}

/* A band along the whole slope, from across a to across b. */
static void band(const SLOPE *s, float a, float b, int lift)
{
    int i;

    for (i = 0; i < STRIPS; i++) {
        const float t0 = (float)i / STRIPS, t1 = (float)(i + 1) / STRIPS;
        const float h0 = -s->r->fall * t0, h1 = -s->r->fall * t1;

        quad(s, corner(s, t0, a, h0, shade(t0, lift)),
             corner(s, t1, a, h1, shade(t1, lift)),
             corner(s, t1, b, h1, shade(t1, lift)),
             corner(s, t0, b, h0, shade(t0, lift)));
    }
}

/* Cast to the south east, longer the higher the ramp is over the sea. */
static void draw_shadow(const SLOPE *s)
{
    const PC_COLOR dark = {6, 20, 34, 100};
    const float w = s->r->half_width;
    const float reach = 0.55f * s->drop;
    PC_VERTEX v[4];
    int side;

    for (side = -1; side <= 1; side += 2) {
        int i;

        v[0] = corner(s, 0.0f, w * side, -s->drop, dark);
        v[1] = corner(s, 1.0f, w * side, -s->drop, dark);
        v[2] = v[1];
        v[3] = v[0];
        for (i = 2; i < 4; i++) {
            const float lift = i == 2 ? s->drop - s->r->fall : s->drop;
            const float far = reach * fmaxf(lift / s->drop, 0.15f);

            v[i].x += far;
            v[i].y += far;
        }
        quad(s, v[0], v[1], v[2], v[3]);
    }
}

/* The side walls, lit from the north west. */
static void draw_sides(const SLOPE *s)
{
    const float w = s->r->half_width;
    int side, i;

    for (side = -1; side <= 1; side += 2) {
        /* Outward, along across: (-axis y, axis x). */
        const float nx = -s->r->axis[1] * side, ny = s->r->axis[0] * side;
        const int light = (int)(-(nx + ny) * 30.0f);
        const PC_COLOR top = {(uint8_t)(148 + light), (uint8_t)(136 + light),
                              (uint8_t)(118 + light), 255};
        const PC_COLOR foot = {(uint8_t)(70 + light / 2),
                               (uint8_t)(72 + light / 2),
                               (uint8_t)(82 + light / 2), 255};

        for (i = 0; i < STRIPS; i++) {
            const float t0 = (float)i / STRIPS, t1 = (float)(i + 1) / STRIPS;

            quad(s, corner(s, t0, w * side, -s->r->fall * t0, top),
                 corner(s, t1, w * side, -s->r->fall * t1, top),
                 corner(s, t1, w * side, -s->drop, foot),
                 corner(s, t0, w * side, -s->drop, foot));
        }
    }
}

/* Anti-slip grooves: a dark cut with a lit lip under it. */
static void draw_grooves(const SLOPE *s)
{
    const float w = s->r->half_width - CURB - 4.0f;
    const PC_COLOR cut = {40, 36, 32, 90}, lip = {255, 250, 235, 80};
    float at;

    for (at = GROOVE_EVERY; at < s->r->length - 6.0f; at += GROOVE_EVERY) {
        int k;

        for (k = 0; k < 2; k++) {
            const float t0 = (at + 2.5f * k) / s->r->length;
            const float t1 = (at + 2.5f * k + 2.5f) / s->r->length;
            const PC_COLOR c = k == 0 ? cut : lip;

            stripe(s, t0, t1, w, -s->r->fall * t0, -s->r->fall * t1, c, c);
        }
    }
}

void _pc_draw_ramp(PC_GRAPHICS *g, const PC_RAMP *r, float drop,
                   const float eye[2], const uint8_t *light)
{
    const SLOPE s = {g, r, drop, eye, light};
    const float w = r->half_width;
    const PC_COLOR shadow = {20, 18, 16, 110}, none = {20, 18, 16, 0};
    const PC_COLOR foam = {245, 252, 255, 190}, gone = {245, 252, 255, 0};
    const PC_COLOR sill = {232, 224, 204, 255}, joint = {120, 110, 96, 255};
    int side;

    draw_shadow(&s);
    draw_sides(&s);
    for (side = 0; side < ACROSS; side++) {
        band(&s, -w + 2.0f * w * side / ACROSS,
             -w + 2.0f * w * (side + 1) / ACROSS, 0);
    }
    draw_grooves(&s);
    for (side = -1; side <= 1; side += 2) {
        const float outer = w * side, inner = (w - CURB) * side;
        int i;

        band(&s, outer, inner, 30);
        /* The curb's shade on the slope. */
        for (i = 0; i < STRIPS; i++) {
            const float t0 = (float)i / STRIPS, t1 = (float)(i + 1) / STRIPS;

            quad(&s, corner(&s, t0, inner, -r->fall * t0, shadow),
                 corner(&s, t1, inner, -r->fall * t1, shadow),
                 corner(&s, t1, (w - CURB - 7.0f) * side, -r->fall * t1, none),
                 corner(&s, t0, (w - CURB - 7.0f) * side, -r->fall * t0, none));
        }
    }
    /* The sill where it leaves the land. */
    stripe(&s, -6.0f / r->length, 3.0f / r->length, w + 3.0f, 0.0f, 0.0f,
           sill, sill);
    stripe(&s, 3.0f / r->length, 5.0f / r->length, w, 0.0f, 0.0f, joint, joint);
    /* Foam about its lower end. */
    if (r->fall >= drop - 1.0f) {
        const float end = 1.0f + 12.0f / r->length;

        quad(&s, corner(&s, 1.0f - 5.0f / r->length, -w - 4.0f, -drop, gone),
             corner(&s, 1.0f, -w - 4.0f, -drop, foam),
             corner(&s, 1.0f, w + 4.0f, -drop, foam),
             corner(&s, 1.0f - 5.0f / r->length, w + 4.0f, -drop, gone));
        quad(&s, corner(&s, 1.0f, -w - 4.0f, -drop, foam),
             corner(&s, end, -w - 9.0f, -drop, gone),
             corner(&s, end, w + 9.0f, -drop, gone),
             corner(&s, 1.0f, w + 4.0f, -drop, foam));
    }
}
