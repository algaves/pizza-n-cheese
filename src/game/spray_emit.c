/* What vehicles throw up. */
#include "tracks_internal.h"

void _pc_splash(PC_TRACKS *t, const PC_WORLD *w, const PC_CRAFT *c, bool deep,
                float share)
{
    const float v = hypotf(c->f, c->r);
    const float vx = (c->f * c->axis[0] - c->r * c->axis[1]) * _PC_PPM;
    const float vy = (c->f * c->axis[1] + c->r * c->axis[0]) * _PC_PPM;
    const float way = c->f < 0.0f ? -1.0f : 1.0f;
    const int n = (int)(share * _pc_clamp(3.0f + (deep ? 1.3f : 0.6f) * v,
                                          3.0f, 18.0f) + 0.5f);
    PC_VEC2 at, ahead;
    float away = 0.0f;
    int i, e;

    for (i = 0; i < n; i++) {
        const float side = i % 2 ? 1.0f : -1.0f;
        const float out = side * (14.0f + (deep ? 5.0f : 3.0f) * v) *
                          (0.7f + 0.3f * _pc_get_tracks_random(t));
        PC_SPRAY_PUFF *p;

        _pc_place(c, way * c->length * (0.5f - 0.42f * (float)i / (float)n),
                  side * c->width * (i < 2 ? 0.25f : 0.5f), at);
        p = _pc_add_spray(t, w, PC_SPRAY_SPLASH, at[0], at[1],
                          0.55f * vx - c->axis[1] * out,
                          0.55f * vy + c->axis[0] * out, 8.0f + 0.4f * v,
                          14.0f + (deep ? 1.1f : 0.8f) * v, 0.5f + 0.025f * v);
        p->over = deep;
    }
    for (e = -1; deep && e <= 1; e += 2) {
        _pc_place(c, c->length * 0.25f, (float)e * c->width * 0.4f, at);
        _pc_add_spray(t, w, PC_SPRAY_FROTH, at[0], at[1],
                      0.3f * vx - c->axis[1] * (float)e * 12.0f,
                      0.3f * vy + c->axis[0] * (float)e * 12.0f, 16.0f,
                      26.0f + 1.5f * v, 1.3f)->shown = 0.15f;
    }
    if (!deep) { /* the ring is over the water: ahead going in */
        _pc_place(c, c->length * 0.5f, 0.0f, ahead);
        away = c->length * 0.6f * (_pc_is_wet(w, ahead[0], ahead[1]) ? 1.0f
                                                                     : -1.0f);
    }
    _pc_place(c, away, 0.0f, at);
    _pc_add_spray(t, w, PC_SPRAY_RING, at[0], at[1], 0.2f * vx, 0.2f * vy,
                  c->width * 1.2f, c->width * 2.4f + (deep ? 3.0f : 1.0f) * v,
                  1.6f);
}
