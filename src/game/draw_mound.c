/*
 * A mound of sand against the land, where there is no wall: a gentle heap that
 * widens to its foot and fades into the beach, lit from the north west.
 */
#include <math.h>

#include "pc/building_view.h"

#include "relief_internal.h"

#define ALONG 12
#define ACROSS 8
#define SPILL 14.0f /* pixels onto the land above it */
#define TILE 256.0f /* pixels of the world that the picture covers */

/* One corner: t down the mound, s across it from -1 to 1. */
static PC_VERTEX corner(const PC_RAMP *r, int i, int j, const float eye[2],
                        const uint8_t *light)
{
    const float t = -SPILL / r->length +
                    (1.0f + 1.4f * SPILL / r->length) * (float)i / ALONG;
    const float s = 2.0f * (float)j / ACROSS - 1.0f;
    const float down = fminf(fmaxf(t, 0.0f), 1.0f);
    const float across = s * r->half_width * (0.9f + 0.35f * down);
    const float x = r->top[0] + r->axis[0] * r->length * t - r->axis[1] * across;
    const float y = r->top[1] + r->axis[1] * r->length * t + r->axis[0] * across;
    const float k = pc_get_height_scale(-r->fall * down);
    /* The side that looks at the sun is lit, the other in shade. */
    const float sun = -(-r->axis[1] + r->axis[0]) * 0.7071f * s;
    /* 0 at its rim, so that it has no edge */
    /* Full from the land on, so that no wall shows through its top. */
    const float rim = fminf((1.0f - fabsf(s)) * 3.0f, 1.0f) *
                      fminf(fminf((float)i, (float)(ALONG - i) / 2.0f),
                            1.0f);
    /* Its crest is bright and its flanks fall away, so that it stands out. */
    const float lit = _pc_get_wall_light(light, x, y) *
                      fminf(0.76f + 0.28f * (1.0f - s * s) + 0.22f * sun, 1.0f) *
                      (1.0f - 0.08f * down);
    PC_VERTEX v;

    v.x = eye[0] + (x - eye[0]) * k;
    v.y = eye[1] + (y - eye[1]) * k;
    /* The picture, once along and once across, from its own corner. */
    v.u = fminf(fmaxf((t * r->length + SPILL) / TILE, 0.0f), 1.0f);
    v.v = fminf(fmaxf((across + r->half_width * 1.25f) / TILE, 0.0f), 1.0f);
    v.color = (PC_COLOR){(uint8_t)(255 * lit), (uint8_t)(255 * lit),
                         (uint8_t)(255 * lit), (uint8_t)(255 * rim)};
    return v;
}

void _pc_draw_mound(PC_GRAPHICS *g, const PC_RAMP *r, const PC_TEXTURE *sand,
                    const float eye[2], const uint8_t *light)
{
    static const int indices[6] = {0, 1, 2, 0, 2, 3};
    int i, j;

    if (sand == NULL) {
        return;
    }
    for (i = 0; i < ALONG; i++) {
        for (j = 0; j < ACROSS; j++) {
            const PC_VERTEX v[4] = {corner(r, i, j, eye, light),
                                    corner(r, i + 1, j, eye, light),
                                    corner(r, i + 1, j + 1, eye, light),
                                    corner(r, i, j + 1, eye, light)};

            pc_draw_geometry(g, sand, v, 4, indices, 6);
        }
    }
}
