/*
 * One-shots for the hits: classes, layers and the limits against repeats.
 * docs/plans/audio.md, "Hits".
 */
#include "sound_internal.h"

#define HEARD 600.0f    /* px from the camera, unless the player's */
#define MEDIUM 2.5f     /* m/s */
#define HEAVY 7.0f
#define HEAVIEST 14.0f  /* from here a heavy one is at its loudest */
#define LIGHTEST 0.5f
#define PLAYERS_BOOST 5.0f /* dB at LIGHTEST, none from HEAVY: over the engine */
#define CRASH_STEPS 4   /* between two new ones */

/* 0 light, 1 medium, 2 heavy, and the gain in dB of a severity. */
static int get_class(float s, float *db)
{
    static const float least[4] = {LIGHTEST, MEDIUM, HEAVY, HEAVIEST};
    static const float level[3] = {-12.0f, -6.0f, 0.0f};
    const int c = s >= HEAVY ? 2 : s >= MEDIUM ? 1 : 0;

    *db = level[c] + _pc_mix(-6.0f, 0.0f,
                             _pc_clamp((s - least[c]) /
                                           (least[c + 1] - least[c]),
                                       0.0f, 1.0f));
    return c;
}

static bool is_vehicle(PC_HIT_REF ref)
{
    return ref.type == PC_HIT_CAR || ref.type == PC_HIT_PARKED ||
           ref.type == PC_HIT_TRAFFIC || ref.type == PC_HIT_BOAT;
}

/* The larger severity of the sides that are vehicles. */
static float get_severity(const PC_HIT *h)
{
    return fmaxf(is_vehicle(h->a) ? h->severity[0] : 0.0f,
                 is_vehicle(h->b) ? h->severity[1] : 0.0f);
}

/* Of the one who hears it. */
static bool is_players(const PC_HIT *h)
{
    return pc_is_players_car(h->a, 0) || pc_is_players_car(h->b, 0);
}

static PC_SOUND pick_class(PC_SOUND_MIX *m, int c)
{
    static const PC_SOUND first[3] = {PC_SOUND_CRASH_LIGHT,
                                      PC_SOUND_CRASH_MEDIUM,
                                      PC_SOUND_CRASH_HEAVY};

    return _pc_pick_variant(m, first[c], c == 2 ? 2 : 3);
}

static void play(PC_SOUND_MIX *m, PC_SOUND sample, float gain,
                 const PC_HIT *h, const PC_WORLD *w)
{
    const float pitch =
        _pc_mix(0.92f, 1.08f, _pc_get_sound_random(&m->random));

    const bool player = is_players(h);

    /* The player's own are not placed nor fade with distance: the engine,
     * which does neither, would hide them. */
    _pc_play_shot(m, sample,
                  player ? gain : gain * _pc_get_distance_gain(w, h->point),
                  pitch, player ? NULL : h->point, player);
}

/* The one-shots of one crash: a base, and what the other side adds. */
static void sound_hit(PC_SOUND_MIX *m, const PC_WORLD *w, const PC_HIT *h)
{
    const float s = get_severity(h);
    const PC_HIT_REF other =
        pc_is_players_car(h->a, 0) || !is_vehicle(h->b) ? h->b : h->a;
    const bool loose = other.type == PC_HIT_PROP &&
                       other.index < PC_WORLD_HEAVY_CRATE;
    float db, base;
    const int c = get_class(s, &db);
    PC_SOUND layer = PC_SOUND_THUD_WALL;
    bool glass = false, layered = true;

    if (is_players(h)) {
        db += PLAYERS_BOOST *
              _pc_clamp((HEAVY - s) / (HEAVY - LIGHTEST), 0.0f, 1.0f);
    }
    if (s < LIGHTEST || (loose && s < MEDIUM)) { /* only the thing flew */
        play(m, _pc_pick_variant(m, PC_SOUND_KNOCK_PROP, 2),
             _pc_gain(s < LIGHTEST ? -18.0f : db), h, w);
        return;
    }
    base = db;
    if (loose) {
        play(m, _pc_pick_variant(m, PC_SOUND_CRASH_LIGHT, 3), _pc_gain(db),
             h, w);
        play(m, _pc_pick_variant(m, PC_SOUND_KNOCK_PROP, 2),
             _pc_gain(db - 6.0f), h, w);
        return;
    }
    if (is_vehicle(other)) {
        layered = false;
        glass = c == 2;
    } else if (other.type == PC_HIT_TREE) {
        base -= 6.0f;
        layer = PC_SOUND_THUD_TREE;
    } else { /* masonry, rails, pumps, the boulder and the heavy crate */
        base -= 4.0f;
        glass = c == 2;
    }
    play(m, pick_class(m, c), _pc_gain(base), h, w);
    if (layered) {
        play(m, _pc_pick_variant(m, layer, 2), _pc_gain(db - 6.0f), h, w);
    }
    if (glass) {
        play(m, _pc_pick_variant(m, PC_SOUND_GLASS, 2),
             _pc_gain(-8.0f), h, w);
    }
}

static void check_zones(PC_SOUND_MIX *m, const PC_WORLD *w)
{
    bool broke = false;
    int i;

    for (i = 0; i < PC_DAMAGE_ZONES; i++) {
        const bool wrecked = pc_get_zone_look(&w->players[0].car_damage,
                                              (PC_DAMAGE_ZONE)i) == PC_WRECKED;

        broke = broke || (wrecked && !m->wrecked[i]);
        m->wrecked[i] = wrecked;
    }
    for (i = 0; i < m->shot_count; i++) { /* the hit's own glass will do */
        broke = broke && !(m->shots[i].sample >= PC_SOUND_GLASS &&
                           m->shots[i].sample < PC_SOUND_GLASS + 2);
    }
    if (broke) {
        _pc_play_shot(m, _pc_pick_variant(m, PC_SOUND_GLASS, 2),
                      _pc_gain(-8.0f), 1.0f, NULL, true);
    }
}

void _pc_step_crashes(PC_SOUND_MIX *m, const PC_WORLD *w)
{
    const PC_PLAYER *player = &w->players[0];
    const PC_HIT *best = NULL;
    float best_s = 0.0f;
    int i;

    for (i = 0; i < PC_SOUND_PAIRS; i++) {
        m->pairs[i].age++;
        m->pairs[i].quiet++;
    }
    m->crash_wait -= m->crash_wait > 0;
    /* The one to sound: the player's first, then the hardest. */
    for (i = 0; i < w->hit_count; i++) {
        const PC_HIT *h = &w->hits[i];
        const float s = get_severity(h);
        const float away = hypotf(h->point[0] - player->view.position[0],
                                  h->point[1] - player->view.position[1]);

        if ((is_players(h) || away <= HEARD) && _pc_may_pair_sound(_pc_find_pair(m, h), s) &&
            (best == NULL || (is_players(h) && !is_players(best)) ||
             (is_players(h) == is_players(best) && s > best_s))) {
            best = h;
            best_s = s;
        }
    }
    if (best != NULL && m->crash_wait == 0) {
        _pc_remember_pair(m, _pc_find_pair(m, best), best, best_s);
        sound_hit(m, w, best);
        m->crash_wait = CRASH_STEPS;
        if (is_players(best) && best_s >= HEAVY) {
            m->duck = 1.0f;
        }
    }
    for (i = 0; i < w->hit_count; i++) {
        PC_SOUND_PAIR *p = _pc_find_pair(m, &w->hits[i]);

        if (p != NULL) {
            p->quiet = 0;
        }
    }
    check_zones(m, w);
}
