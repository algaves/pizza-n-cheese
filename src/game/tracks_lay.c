/* The pieces that the wheels lay, in their ring. */
#include <string.h>

#include "tracks_internal.h"

/* The piece that a wheel is laying, or NULL: the ring may have come round. */
static PC_MARK *get_open(PC_TRACKS *t, const PC_WHEEL *w)
{
    return w->open == 0 || t->mark_count - w->open >= PC_MAX_MARKS
               ? NULL
               : &t->marks[(w->open - 1) % PC_MAX_MARKS];
}

static void set_end(const PC_WORLD *world, PC_MARK *m, int end, float x,
                    float y, bool below)
{
    float along;

    m->at[end][0] = x;
    m->at[end][1] = y;
    m->z[end] = pc_get_world_height(world, x, y, below);
    m->top = m->top || pc_find_ramp(&world->heights, x, y, &along) != NULL;
}

void _pc_lay_mark(PC_TRACKS *t, const PC_WORLD *world, PC_WHEEL *w,
                  const PC_VEC2 at, const _PC_LOOK *look, bool full,
                  bool below)
{
    const float x = at[0], y = at[1];
    PC_MARK *m = get_open(t, w);
    const bool some = look->strength > 0.0f;
    const bool same = m != NULL && some && m->row == look->row;
    PC_MARK before;

    memset(&before, 0, sizeof(before));
    if (m != NULL) {
        const float dx = x - m->at[0][0], dy = y - m->at[0][1];
        const float length = hypotf(dx, dy);

        if (length > 0.5f) {
            set_end(world, m, 1, x, y, below);
            m->side[1][0] = -dy / length;
            m->side[1][1] = dx / length;
            if (!m->joined) {
                m->side[0][0] = m->side[1][0];
                m->side[0][1] = m->side[1][1];
            }
        }
        if (same) {
            m->strength[1] = look->strength;
            m->width[1] = look->width;
        }
        if (!full && some) {
            return; /* another kind waits for the piece to end */
        }
        if (!some) {
            m->strength[1] = 0.0f; /* it thins out where nothing follows */
        }
        before = *m;
        w->open = 0;
    }
    if (!some) {
        return;
    }
    w->column = (uint8_t)((w->column + 1) % PC_TRACK_COLUMNS);
    w->moved = 0.0f;
    m = &t->marks[t->mark_count % PC_MAX_MARKS];
    memset(m, 0, sizeof(*m));
    w->open = ++t->mark_count;
    set_end(world, m, 0, x, y, below);
    set_end(world, m, 1, x, y, below);
    m->joined = same;
    if (same) {
        m->side[0][0] = before.side[1][0];
        m->side[0][1] = before.side[1][1];
    }
    m->strength[0] = same ? before.strength[1]
                     : before.life > 0.0f ? 0.4f * look->strength : 0.0f;
    m->strength[1] = look->strength;
    m->width[0] = same ? before.width[1] : look->width;
    m->width[1] = look->width;
    m->born = t->step;
    m->life = look->life;
    m->row = (uint8_t)look->row;
    m->column = w->column;
}
