/* The bodywork along something hard, from PC_PLAYER.touch. */
#include "sound_internal.h"

#define LEAST 1.0f    /* m/s along it */
#define LINGER 0.15f  /* s */

/* The velocity of one side of a contact, m/s; 0 for what stands. */
static void get_velocity(const PC_WORLD *w, PC_HIT_REF ref, PC_VEC2 out)
{
    const float ppm = (float)w->players[0].handling.pixels_per_meter;
    PC_WORLD_VEHICLE v;

    out[0] = out[1] = 0.0f;
    if (ref.type == PC_HIT_PROP) {
        out[0] = w->bodies[ref.index].velocity[0] / ppm;
        out[1] = w->bodies[ref.index].velocity[1] / ppm;
    } else if (ref.type == PC_HIT_BOAT) {
        pc_get_boat_velocity(&w->boats.items[ref.index].vehicle, out);
        out[0] /= ppm;
        out[1] /= ppm;
    } else if (pc_get_world_vehicle(w, ref, &v)) {
        out[0] = v.velocity[0] / ppm;
        out[1] = v.velocity[1] / ppm;
    }
}

/* Trees, posts, cones and crates do not scrape. */
static bool scrapes(PC_HIT_REF ref)
{
    return ref.type != PC_HIT_TREE && ref.type != PC_HIT_LAMP &&
           ref.type != PC_HIT_LIGHT &&
           !(ref.type == PC_HIT_PROP && ref.index < PC_WORLD_HEAVY_CRATE);
}

void _pc_step_scrape(PC_SOUND_MIX *m, const PC_WORLD *w)
{
    const PC_PLAYER *p = &w->players[0];
    float gain = 0.0f;

    if (p->touching && scrapes(p->touch.a) && scrapes(p->touch.b)) {
        PC_VEC2 a, b;
        float t;

        get_velocity(w, p->touch.a, a);
        get_velocity(w, p->touch.b, b);
        t = fabsf((a[0] - b[0]) * p->touch.normal[1] -
                  (a[1] - b[1]) * p->touch.normal[0]);
        if (t > LEAST) {
            m->scrape_left = LINGER;
            m->scrape_gain = _pc_gain(-10.0f) * _pc_smooth(1.0f, 10.0f, t);
            m->scrape_pitch = _pc_clamp(0.7f + t / 16.0f, 0.7f, 1.4f);
        }
    }
    if (m->scrape_left > 0.0f) {
        m->scrape_left -= _PC_STEP_S;
        gain = m->scrape_gain;
    }
    _pc_set_loop(m, PC_LOOP_SCRAPE, PC_SOUND_SCRAPE, gain, m->scrape_pitch,
                 0.0f);
}
