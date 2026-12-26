/* Which picture a person shows, and how far from the camera people live. */
#include "pc/people.h"
#include "pc/timestep.h"

#define SIGHT 620.0f     /* px at zoom 1: covers a 21:9 window */
#define AIR_LIFT 3.5f    /* the shadow of a leap: (6, 6) instead of (2.5, 2.5) */
#define AIR_COLUMN 11
#define CRAWL_ADVANCE 4.2f
#define DRIFT 1.5f       /* times as slow: in a ring they only drift */

PC_PERSON_FRAME pc_get_person_frame(const PC_PERSON *p)
{
    const PC_PERSON_LOOK *look = &pc_people[p->kind];
    const bool drifts = p->kind == PC_PERSON_SWIMMER;
    const PC_MOVE_FRAMES *m =
        &pc_person_moves[drifts && p->move == PC_MOVE_CRAWL ? PC_MOVE_TREAD
                                                            : p->move];
    PC_PERSON_FRAME f = {(PC_PERSON_ATLAS)m->atlas, m->first, 0.0f};
    int i = 0;

    if (!(look->atlases & (1u << m->atlas))) {
        f.atlas = PC_ATLAS_WALK; /* a kind that cannot run walks fast */
        if (p->move != PC_MOVE_RUN) {
            f.column = 8; /* what only the beach atlas has: stand */
            return f;
        }
    }
    if (m->by_distance) {
        const float advance =
            f.atlas == PC_ATLAS_BEACH                      ? CRAWL_ADVANCE
            : p->move == PC_MOVE_RUN && f.atlas == PC_ATLAS_RUN
                ? look->run_advance
                : look->walk_advance;

        i = (int)(p->distance / advance) % m->count;
    } else if (m->count > 1) {
        float t = (float)p->steps * (float)(PC_STEP_MS / 1000.0) /
                  (drifts && f.atlas == PC_ATLAS_BEACH ? DRIFT : 1.0f);

        while (t >= m->seconds[i] && (m->loops || i < m->count - 1)) {
            t -= m->seconds[i];
            i = (i + 1) % m->count;
        }
    }
    f.column += i;
    f.lift = f.atlas == PC_ATLAS_WALK && f.column == AIR_COLUMN ? AIR_LIFT : 0.0f;

    return f;
}

float pc_get_people_sight(const PC_CAMERA *view)
{
    return SIGHT / view->zoom;
}
