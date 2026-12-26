/* The effects' strips: marks and bow waves. */
#include <math.h>

#include "pc/timestep.h"

#include "draw_tracks_internal.h"

/* At most on the CPU renderer; half where a px is over 2 screen px. */
#define CPU_MARKS 48
#define CPU_WAVES 40

void _pc_flush(PC_GRAPHICS *g, const PC_TEXTURE *texture, _PC_BUFFER *b)
{
    if (b->quads > 0) {
        pc_draw_geometry(g, texture, b->vertices, 4 * b->quads, b->indices,
                         6 * b->quads);
        b->quads = 0;
    }
}

void _pc_add_piece(PC_GRAPHICS *g, const PC_TEXTURE *texture, _PC_BUFFER *b,
                      const PC_QUAD *p, const float eye[2])
{
    static const int corners[6] = {0, 1, 2, 0, 2, 3};
    const float u = (float)p->column / PC_TRACK_COLUMNS;
    PC_VERTEX *v = &b->vertices[4 * b->quads];
    int i;

    for (i = 0; i < 4; i++) {
        const int end = i == 1 || i == 2;
        const float across = i >= 2 ? 0.5f : -0.5f;
        PC_VEC2 at = {p->at[end][0] + p->side[end][0] * p->width[end] * across,
                      p->at[end][1] + p->side[end][1] * p->width[end] * across};

        _pc_lower(at, p->z[end], eye);
        v[i].x = at[0];
        v[i].y = at[1];
        v[i].u = u + (float)end / PC_TRACK_COLUMNS;
        v[i].v = ((float)p->row + (i >= 2 ? 0.97f : 0.03f)) / PC_TRACK_ROWS;
        v[i].color = (PC_COLOR){
            255, 255, 255,
            (uint8_t)(255.0f * fminf(fmaxf(p->strength[end], 0.0f), 1.0f))};
    }
    for (i = 0; i < 6; i++) {
        b->indices[6 * b->quads + i] = 4 * b->quads + corners[i];
    }
    if (++b->quads == _PC_BATCH) {
        _pc_flush(g, texture, b);
    }
}

/* The mark of that number as drawn at this age; false if there is none. */
static bool get_mark(const PC_TRACKS *t, uint32_t index, PC_QUAD *out)
{
    const PC_MARK *m = &t->marks[index];
    const float age = (float)(t->step - m->born) * (float)(PC_STEP_MS / 1000.0);
    float fade;
    int i;

    if (age >= m->life ||
        (m->at[0][0] == m->at[1][0] && m->at[0][1] == m->at[1][1])) {
        return false;
    }
    fade = fminf(fmaxf((age / m->life - 0.45f) / 0.55f, 0.0f), 1.0f);
    fade = 1.0f - fade * fade * (3.0f - 2.0f * fade);
    for (i = 0; i < 2; i++) {
        out->at[i][0] = m->at[i][0];
        out->at[i][1] = m->at[i][1];
        out->side[i][0] = m->side[i][0];
        out->side[i][1] = m->side[i][1];
        out->width[i] = m->width[i] * 8.0f;
        out->strength[i] = m->strength[i] * fade;
        out->z[i] = m->z[i];
    }
    out->row = m->row;
    out->column = m->column;
    out->top = m->top;
    return true;
}

static bool is_piece_in_sight(const PC_QUAD *p, const float eye[2],
                              const _PC_SCOPE *scope)
{
    PC_VEC2 at = {p->at[1][0], p->at[1][1]};

    _pc_lower(at, p->z[1], eye);
    return _pc_is_in_sight(scope, at, 24.0f);
}

/* As the puffs, but the last quarter of a full limit fades. */
static void draw_marks(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                       _PC_LAYER layer, const float eye[2],
                       const _PC_SCOPE *scope, int limit)
{
    const PC_TRACKS *t = &scene->tracks;
    uint16_t chosen[PC_MAX_MARKS];
    _PC_BUFFER buffer;
    PC_QUAD piece;
    int count = 0;
    uint32_t i;

    for (i = 1; i <= PC_MAX_MARKS && i <= t->mark_count && count < limit;
         i++) {
        const uint32_t index = (t->mark_count - i) % PC_MAX_MARKS;

        if (get_mark(t, index, &piece) &&
            is_piece_in_sight(&piece, eye, scope)) {
            chosen[count++] = (uint16_t)index;
        }
    }
    buffer.quads = 0;
    while (count-- > 0) { /* oldest first */
        get_mark(t, chosen[count], &piece);
        if (_pc_is_low(fminf(piece.z[0], piece.z[1]), piece.top) !=
            (layer == _PC_LAYER_LOW)) {
            continue;
        }
        if ((limit - count) * 4 < limit) {
            const float keep = (float)(limit - count) * 4.0f / (float)limit;

            piece.strength[0] *= keep;
            piece.strength[1] *= keep;
        }
        _pc_add_piece(g, scene->tracks_texture, &buffer, &piece, eye);
    }
    _pc_flush(g, scene->tracks_texture, &buffer);
}

/* The bow waves, as the marks. */
static void draw_waves(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                       _PC_LAYER layer, const float eye[2],
                       const _PC_SCOPE *scope, int limit)
{
    const PC_TRACKS *t = &scene->tracks;
    uint16_t chosen[PC_MAX_WAVES];
    _PC_BUFFER buffer;
    PC_QUAD piece;
    int count = 0;
    uint32_t i;

    for (i = 1; i <= PC_MAX_WAVES && i <= t->wave_count && count < limit;
         i++) {
        const uint32_t index = (t->wave_count - i) % PC_MAX_WAVES;

        if (pc_get_wave(t, (int)index, &piece) &&
            is_piece_in_sight(&piece, eye, scope)) {
            chosen[count++] = (uint16_t)index;
        }
    }
    buffer.quads = 0;
    while (count-- > 0) {
        pc_get_wave(t, chosen[count], &piece);
        if (_pc_is_low(piece.z[0], piece.top) != (layer == _PC_LAYER_LOW)) {
            continue;
        }
        if ((limit - count) * 4 < limit) {
            const float keep = (float)(limit - count) * 4.0f / (float)limit;

            piece.strength[0] *= keep;
            piece.strength[1] *= keep;
        }
        _pc_add_piece(g, scene->tracks_texture, &buffer, &piece, eye);
    }
    _pc_flush(g, scene->tracks_texture, &buffer);
}

void _pc_draw_strips(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                     _PC_LAYER layer, const float eye[2],
                     const _PC_SCOPE *scope, bool software, bool near)
{
    if (scene->tracks_texture == NULL) {
        return;
    }
    draw_waves(g, scene, layer, eye, scope,
               !software ? PC_MAX_WAVES : near ? CPU_WAVES / 2 : CPU_WAVES);
    _pc_draw_hull(g, scene, layer, eye, scope, false);
    draw_marks(g, scene, layer, eye, scope,
               !software ? PC_MAX_MARKS : near ? CPU_MARKS / 2 : CPU_MARKS);
    _pc_draw_hull(g, scene, layer, eye, scope, true);
    if (layer == _PC_LAYER_LOW) {
        _pc_draw_boat_foam(g, scene, eye, scope, software);
    }
}
