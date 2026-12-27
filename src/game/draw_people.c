/*
 * The people in sight. On an accelerated renderer a quad in world axes each,
 * turned with the ground, in batches of one picture; on the CPU an upright
 * copy each, its row from the heading on the screen.
 */
#include <math.h>
#include <string.h>

#include "pc/people.h"

#include "draw_tracks_internal.h"

#define SIDE 24.0f   /* world pixels of a cell, */
#define TEXELS 64    /* and how large it is in the picture */
#define BEACH_SIDE 42.0f /* the same of the beach's */
#define BEACH_TEXELS 112
#define REACH 30.0f  /* from the feet to a cell's corner */
#define ROWS 16      /* headings */
#define STAND_COLUMN 8
#define TOWEL_WIDTH 39.0f /* world pixels, along who lies on it */
#define TOWEL_HEIGHT 21.0f
#define DEG_TO_RAD (3.14159265358979323846f / 180.0f)
#define MOST_QUADS (PC_MAX_DRAW_VERTICES / 4)

/* On a ramp they are over it, not behind the wall. */
static bool is_low(const PC_HEIGHTS *h, const PC_PERSON *p, const PC_VEC2 at,
                   float *z)
{
    float along;

    *z = pc_is_bather(p) ? pc_get_height(h, at[0], at[1]) : 0.0f;

    return _pc_is_low(*z, false) &&
           pc_find_ramp(h, at[0], at[1], &along) == NULL;
}

bool _pc_get_person_place(const PC_DRIVE_SCENE *scene, const PC_PERSON *p,
                          const _PC_SCOPE *scope, bool low, PC_VEC2 at,
                          float *size)
{
    float z;

    if (!p->alive) {
        return false;
    }
    at[0] = p->before[0] + (p->place[0] - p->before[0]) * scope->alpha;
    at[1] = p->before[1] + (p->place[1] - p->before[1]) * scope->alpha;
    if (is_low(&scene->world.heights, p, at, &z) != low) {
        return false;
    }
    *size = z < 0.0f ? _pc_lower(at, z, _pc_get_eye(scope)->position) : 1.0f;

    return _pc_is_in_sight(scope, at, REACH);
}

void _pc_add_person_quad(_PC_PERSON_QUADS *q, float x, float y, float side,
                         float u0, float v0, float u1, float v1)
{
    const PC_COLOR white = {255, 255, 255, 255};
    const float half = side / 2.0f;
    const PC_VERTEX quad[4] = {{x - half, y - half, u0, v0, white},
                               {x + half, y - half, u1, v0, white},
                               {x + half, y + half, u1, v1, white},
                               {x - half, y + half, u0, v1, white}};
    static const int order[6] = {0, 1, 2, 0, 2, 3};
    int i;

    if (q->count == MOST_QUADS) {
        _pc_flush_person_quads(q);
    }
    memcpy(&q->vertices[4 * q->count], quad, sizeof(quad));
    for (i = 0; i < 6; i++) {
        q->indices[6 * q->count + i] = 4 * q->count + order[i];
    }
    q->count++;
}

void _pc_flush_person_quads(_PC_PERSON_QUADS *q)
{
    if (q->count > 0) {
        pc_draw_geometry(q->g, q->texture, q->vertices, 4 * q->count,
                         q->indices, 6 * q->count);
        q->count = 0;
    }
}

/* The heading, degrees clockwise from east, as the view shows it. */
static float turn_heading(const PC_TRANSFORM *view, float heading)
{
    const float c = cosf(heading * DEG_TO_RAD), s = sinf(heading * DEG_TO_RAD);

    return atan2f(view->b * c + view->d * s, view->a * c + view->c * s) /
           DEG_TO_RAD;
}

static int get_row(float heading)
{
    return (((int)lroundf(heading * ROWS / 360.0f) % ROWS) + ROWS) % ROWS;
}

/*
 * The kind's picture and column for the person's frame. Without the run
 * picture they walk fast; what only the beach's has, they stand.
 */
static const PC_TEXTURE *find_picture(const PC_DRIVE_SCENE *scene,
                                      const PC_PERSON *p, int *column)
{
    const PC_PERSON_FRAME frame = pc_get_person_frame(p);
    int atlas = frame.atlas;

    *column = frame.column;
    if (scene->person_art[p->kind][atlas] == NULL) {
        if (atlas == PC_ATLAS_BEACH) {
            *column = STAND_COLUMN;
        }
        atlas = PC_ATLAS_WALK;
    }
    return scene->person_art[p->kind][atlas];
}

/* One person of a kind, if its picture is texture, or any on the CPU. */
void _pc_draw_person(PC_GRAPHICS *g, const PC_PERSON *p,
                     const PC_TEXTURE *texture, bool beach, int column,
                     const PC_VEC2 at, float size, const _PC_SCOPE *scope,
                     _PC_PERSON_QUADS *quads)
{
    const float side = (beach ? BEACH_SIDE : SIDE) * size;
    const int row =
        get_row(quads == NULL ? turn_heading(&scope->view, p->heading)
                              : p->heading);
    const float u = (float)(beach ? BEACH_TEXELS : TEXELS) /
                    (float)pc_get_texture_width(texture);
    const float u0 = (float)column * u, v0 = (float)row / ROWS;
    const float v1 = (float)(row + 1) / ROWS;

    if (quads == NULL) {
        pc_draw_upright_part(g, texture, at[0], at[1], side, u0, v0, u0 + u,
                             v1);
    } else {
        _pc_add_person_quad(quads, at[0], at[1], side, u0, v0, u0 + u, v1);
    }
}

void _pc_draw_people(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                     const _PC_SCOPE *scope, bool low)
{
    const bool software = strcmp(pc_get_graphics_name(g), "software") == 0;
    const PC_PEOPLE *people = &scene->world.people;
    _PC_PERSON_QUADS quads;
    int kind, atlas, i, column;
    float size;
    PC_VEC2 at;

    quads.g = g;
    quads.count = 0;
    if (software) {
        for (i = 0; i < PC_MAX_PEOPLE; i++) {
            const PC_PERSON *p = &people->all[i];
            const PC_TEXTURE *texture;

            if (_pc_get_person_place(scene, p, scope, low, at, &size) &&
                (texture = find_picture(scene, p, &column)) != NULL) {
                _pc_draw_person(g, p, texture,
                            texture == scene->person_art[p->kind][PC_ATLAS_BEACH],
                            column, at, size, scope, NULL);
            }
        }
        return;
    }
    /* A batch for each picture of the cast. */
    for (kind = 0; kind < PC_PERSON_KINDS; kind++) {
        for (atlas = 0; atlas < PC_PERSON_PICTURES; atlas++) {
            quads.texture = scene->person_art[kind][atlas];
            if (quads.texture == NULL) {
                continue;
            }
            for (i = 0; i < PC_MAX_PEOPLE; i++) {
                const PC_PERSON *p = &people->all[i];

                if (p->kind == kind &&
                    _pc_get_person_place(scene, p, scope, low, at, &size) &&
                    find_picture(scene, p, &column) == quads.texture) {
                    _pc_draw_person(g, p, quads.texture, atlas == PC_ATLAS_BEACH,
                                column, at, size, scope, &quads);
                }
            }
            _pc_flush_person_quads(&quads);
        }
    }
}

void _pc_draw_towels(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                     const _PC_SCOPE *scope)
{
    const bool software = strcmp(pc_get_graphics_name(g), "software") == 0;
    const PC_PEOPLE *people = &scene->world.people;
    int i;

    for (i = 0; i < PC_MAX_PEOPLE; i++) {
        const PC_PERSON *p = &people->all[i];
        const PC_BEACH_SPOT *s = &people->beach.spots[p->spot];
        const PC_TEXTURE *towel = scene->towels[p->spot % PC_TOWELS];
        PC_VEC2 at = {s->at[0], s->at[1]};
        PC_SPRITE sprite = {towel, TOWEL_WIDTH, TOWEL_HEIGHT};
        float size, heading = s->heading;

        if (!p->alive || !pc_is_bather(p) || p->kind == PC_PERSON_SWIMMER ||
            people->beach.count == 0 || towel == NULL) {
            continue;
        }
        size = _pc_lower(at,
                         pc_get_height(&scene->world.heights, at[0], at[1]),
                         _pc_get_eye(scope)->position);
        sprite.width *= size;
        sprite.height *= size;
        if (_pc_is_in_sight(scope, at, REACH)) {
            if (software) { /* as the one on it, who turns by rows */
                const float seen = turn_heading(&scope->view, heading);

                heading += get_row(seen) * 360.0f / ROWS - seen;
            }
            pc_draw_sprite(g, &sprite, at[0], at[1], heading * DEG_TO_RAD);
        }
    }
}
