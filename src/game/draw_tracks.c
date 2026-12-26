/* The effects' pictures, their layers and how many of them are drawn. */
#include <math.h>
#include <string.h>

#include "pc/building_view.h"
#include "pc/timestep.h"

#include "drive_scene_internal.h"

/* At most on the CPU renderer; half where a px is over 2 screen px. */
#define CPU_PUFFS 96
#define CPU_MARKS 48
#define CPU_WAVES 40
#define BATCH (PC_MAX_DRAW_VERTICES / 4) /* quads a call */

typedef struct BUFFER {
    PC_VERTEX vertices[4 * BATCH];
    int indices[6 * BATCH];
    int quads;
} BUFFER;

bool _pc_load_tracks(PC_DRIVE_SCENE *scene, PC_GRAPHICS *g)
{
    bool broken = false;
    PC_IMAGE *image = _pc_load_optional_image("spray", "", &broken);

    if (image != NULL) {
        scene->spray_texture = pc_create_texture(g, image);
        broken = scene->spray_texture == NULL;
        pc_destroy_image(image);
    }
    image = _pc_load_optional_image("tracks", "", &broken);
    if (image != NULL) {
        scene->tracks_texture = pc_create_texture(g, image);
        broken = broken || scene->tracks_texture == NULL;
        pc_destroy_image(image);
    }
    image = _pc_load_optional_image("water", "", &broken);
    if (image != NULL) {
        scene->water_texture = pc_create_texture(g, image);
        broken = broken || scene->water_texture == NULL;
        pc_destroy_image(image);
    }
    return !broken;
}

void _pc_unload_tracks(PC_DRIVE_SCENE *scene)
{
    pc_destroy_texture(scene->spray_texture);
    pc_destroy_texture(scene->tracks_texture);
    pc_destroy_texture(scene->water_texture);
    scene->water_texture = NULL;
    scene->spray_texture = scene->tracks_texture = NULL;
}

/* As seen from above the eye, what is z from the land; returns the scale. */
static float lower(PC_VEC2 at, float z, const float eye[2])
{
    const float k = pc_get_height_scale(z);

    at[0] = eye[0] + (at[0] - eye[0]) * k;
    at[1] = eye[1] + (at[1] - eye[1]) * k;
    return k;
}

static bool is_low(float z, bool top)
{
    return z < -0.5f && !top;
}

void _pc_step_water_picture(PC_DRIVE_SCENE *scene)
{
    PC_GROUND_PICTURE *ground = &scene->ground;
    const uint32_t step = scene->tracks.step;
    const float side = PC_CHUNK_PIXELS;
    const float origin = pc_get_ground_origin(&ground->cache);
    float radius, zoom;
    int slot, limit;

    ground->frame = (int)(step / 15u % PC_SEA_FRAMES); /* 8 a second */
    pc_age_water(&scene->water, step);
    zoom = ground->graphics == NULL
               ? 0.0f
               : _pc_get_view_zoom(ground->graphics, &scene->world.view,
                                   &radius);
    if (zoom <= 0.0f) {
        return;
    }
    /* Fewer where they are large: over 40 screen px. */
    limit = 16.0f * zoom > 40.0f ? PC_WATER_SPRITES / 2 : PC_WATER_SPRITES;
    for (slot = 0; slot < PC_GROUND_SLOTS; slot++) {
        const int cell = ground->cache.cells[slot];
        const float *eye = scene->world.view.position;
        float x, y;

        if (cell < 0 || ground->water[slot].count == 0) {
            continue;
        }
        x = origin + (cell % ground->cache.side + 0.5f) * side;
        y = origin + (cell / ground->cache.side + 0.5f) * side;
        if (hypotf(x - eye[0], y - eye[1]) < radius + side) {
            pc_start_water(&scene->water, &ground->water[slot], step, eye,
                           radius, limit);
        }
    }
}

/* The glints and laps, under all else of their layer. */
static void draw_water(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                       _PC_LAYER layer, const float eye[2],
                       const _PC_SCOPE *scope)
{
    int i;

    for (i = 0; i < scene->water.count; i++) {
        const PC_WATER_SPRITE *s = &scene->water.sprites[i];
        const float age = (float)(scene->tracks.step - s->born) -
                          (1.0f - scope->alpha);
        PC_VEC2 at;
        float size, z;
        int column, row;

        if (!pc_get_water_sprite(s, age, at, &size, &column, &row) ||
            column == 0) {
            continue;
        }
        z = pc_get_height(&scene->world.heights, at[0], at[1]);
        if (is_low(z, false) != (layer == _PC_LAYER_LOW)) {
            continue;
        }
        size *= lower(at, z, eye);
        if (!_pc_is_in_sight(scope, at, size)) {
            continue;
        }
        pc_draw_upright_part(g, scene->water_texture, at[0], at[1], size,
                             (float)column / PC_WATER_COLUMNS,
                             (float)row / PC_WATER_ROWS,
                             (float)(column + 1) / PC_WATER_COLUMNS,
                             (float)(row + 1) / PC_WATER_ROWS);
    }
}

static bool is_in_layer(const PC_SPRAY_PUFF *p, _PC_LAYER layer)
{
    if (p->over) {
        return layer == _PC_LAYER_OVER;
    }
    return layer == (is_low(p->z, p->top) ? _PC_LAYER_LOW : _PC_LAYER_AIR);
}

static void flush(PC_GRAPHICS *g, const PC_TEXTURE *texture, BUFFER *b)
{
    if (b->quads > 0) {
        pc_draw_geometry(g, texture, b->vertices, 4 * b->quads, b->indices,
                         6 * b->quads);
        b->quads = 0;
    }
}

static void add_piece(PC_GRAPHICS *g, const PC_TEXTURE *texture, BUFFER *b,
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

        lower(at, p->z[end], eye);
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
    if (++b->quads == BATCH) {
        flush(g, texture, b);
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

    lower(at, p->z[1], eye);
    return _pc_is_in_sight(scope, at, 24.0f);
}

/* As the puffs, but the last quarter of a full limit fades. */
static void draw_marks(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                       _PC_LAYER layer, const float eye[2],
                       const _PC_SCOPE *scope, int limit)
{
    const PC_TRACKS *t = &scene->tracks;
    uint16_t chosen[PC_MAX_MARKS];
    BUFFER buffer;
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
        if (is_low(fminf(piece.z[0], piece.z[1]), piece.top) !=
            (layer == _PC_LAYER_LOW)) {
            continue;
        }
        if ((limit - count) * 4 < limit) {
            const float keep = (float)(limit - count) * 4.0f / (float)limit;

            piece.strength[0] *= keep;
            piece.strength[1] *= keep;
        }
        add_piece(g, scene->tracks_texture, &buffer, &piece, eye);
    }
    flush(g, scene->tracks_texture, &buffer);
}

static void draw_puff(PC_GRAPHICS *g, const PC_TEXTURE *texture,
                      const PC_SPRAY_PUFF *p, const PC_VEC2 at, float size,
                      int column)
{
    const float u = (float)column / PC_SPRAY_COLUMNS;
    const float v = (float)p->row / PC_SPRAY_ROWS;
    const float right = u + 1.0f / PC_SPRAY_COLUMNS;
    const float bottom = v + 1.0f / PC_SPRAY_ROWS;

    if (p->angle != 0.0f) {
        const PC_SPRITE sprite = {texture, size, size};

        pc_draw_sprite_part(g, &sprite, at[0], at[1], p->angle, u, v, right,
                            bottom);
    } else {
        pc_draw_upright_part(g, texture, at[0], at[1], size, u, v, right,
                             bottom);
    }
}

/*
 * From the newest back only what is alive and in sight counts, up to the
 * limit, and the last quarter of a full one shows older. Then oldest first.
 */
static void draw_puffs(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                       _PC_LAYER layer, const float eye[2],
                       const _PC_SCOPE *scope, int limit)
{
    const PC_TRACKS *t = &scene->tracks;
    uint16_t chosen[PC_MAX_SPRAY];
    int count = 0;
    int i;

    if (scene->spray_texture == NULL) {
        return;
    }
    for (i = 1; i <= PC_MAX_SPRAY && count < limit; i++) {
        const int index = (t->next_puff + PC_MAX_SPRAY - i) % PC_MAX_SPRAY;
        PC_VEC2 at;
        float size;
        int column;

        if (pc_get_spray_puff(t, index, scope->alpha, at, &size, &column)) {
            lower(at, t->puffs[index].z, eye);
            if (_pc_is_in_sight(scope, at, 16.0f + size / 2.0f)) {
                chosen[count++] = (uint16_t)index;
            }
        }
    }
    for (i = count - 1; i >= 0; i--) {
        const PC_SPRAY_PUFF *p = &t->puffs[chosen[i]];
        PC_VEC2 at;
        float size;
        int column, old;

        if (!is_in_layer(p, layer)) {
            continue;
        }
        pc_get_spray_puff(t, chosen[i], scope->alpha, at, &size, &column);
        size *= lower(at, p->z, eye);
        if (count >= limit && (limit - i) * 4 < limit) {
            old = (int)((PC_SPRAY_COLUMNS - 1) *
                        (1.0f - (float)(limit - i) * 4.0f / (float)limit));
            column = column > old ? column : old;
        }
        draw_puff(g, scene->spray_texture, p, at, size, column);
    }
}

/* The bow waves, as the marks. */
static void draw_waves(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                       _PC_LAYER layer, const float eye[2],
                       const _PC_SCOPE *scope, int limit)
{
    const PC_TRACKS *t = &scene->tracks;
    uint16_t chosen[PC_MAX_WAVES];
    BUFFER buffer;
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
        if (is_low(piece.z[0], piece.top) != (layer == _PC_LAYER_LOW)) {
            continue;
        }
        if ((limit - count) * 4 < limit) {
            const float keep = (float)(limit - count) * 4.0f / (float)limit;

            piece.strength[0] *= keep;
            piece.strength[1] *= keep;
        }
        add_piece(g, scene->tracks_texture, &buffer, &piece, eye);
    }
    flush(g, scene->tracks_texture, &buffer);
}

bool _pc_get_player_craft(const PC_DRIVE_SCENE *scene, const PC_POSE *pose,
                          PC_CRAFT *c)
{
    const PC_VEHICLE *car = &scene->world.car;
    const float angle = pose->angle * 3.14159265358979323846f / 180.0f;

    c->at[0] = pose->position[0];
    c->at[1] = pose->position[1];
    c->axis[0] = cosf(angle);
    c->axis[1] = sinf(angle);
    c->f = (float)car->velocity[0] * car->ppu / 9.0f;
    c->r = (float)car->velocity[1] * car->ppu / 9.0f;
    c->yaw = (float)car->angular_velocity;
    c->length = pc_fleet[PC_PLAYER_KIND].length;
    c->width = pc_fleet[PC_PLAYER_KIND].width;
    return scene->world.sails;
}

/* The sailing van's strips without memory: ripples, or its line of foam. */
static void draw_hull(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                      _PC_LAYER layer, const float eye[2],
                      const _PC_SCOPE *scope, bool collar)
{
    const float z = scene->world.car_z;
    PC_QUAD pieces[2 * PC_OUTLINE];
    int count = 2 * PC_OUTLINE;
    PC_CRAFT c;
    BUFFER buffer;
    int i;

    if (!_pc_get_player_craft(scene, &scope->car, &c) ||
        is_low(z, false) != (layer == _PC_LAYER_LOW)) {
        return;
    }
    if (collar) {
        count = PC_OUTLINE;
        if (pc_get_collar(&scene->world, &c, scene->tracks.step, pieces) <=
            0.0f) {
            return;
        }
    } else {
        if (hypotf(c.f, c.r) >= 1.2f ||
            !scene->tracks.wheels[0].wet) {
            return;
        }
        pc_get_ripples(&c, scene->tracks.step, pieces);
    }
    buffer.quads = 0;
    for (i = 0; i < count; i++) {
        pieces[i].z[0] = pieces[i].z[1] = z;
        add_piece(g, scene->tracks_texture, &buffer, &pieces[i], eye);
    }
    flush(g, scene->tracks_texture, &buffer);
}

void _pc_draw_effects(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                      _PC_LAYER layer, const float eye[2],
                      const _PC_SCOPE *scope)
{
    const bool software = strcmp(pc_get_graphics_name(g), "software") == 0;
    const bool near = software && scope->zoom > 2.0f;

    if ((layer == _PC_LAYER_LOW || layer == _PC_LAYER_GROUND) &&
        scene->water_texture != NULL) {
        draw_water(g, scene, layer, eye, scope);
    }
    if ((layer == _PC_LAYER_LOW || layer == _PC_LAYER_GROUND) &&
        scene->tracks_texture != NULL) {
        draw_waves(g, scene, layer, eye, scope,
                   !software ? PC_MAX_WAVES
                             : near ? CPU_WAVES / 2 : CPU_WAVES);
        draw_hull(g, scene, layer, eye, scope, false);
        draw_marks(g, scene, layer, eye, scope,
                   !software ? PC_MAX_MARKS
                             : near ? CPU_MARKS / 2 : CPU_MARKS);
        draw_hull(g, scene, layer, eye, scope, true);
    }
    if (layer == _PC_LAYER_GROUND) {
        return;
    }
    draw_puffs(g, scene, layer, eye, scope,
               !software ? PC_MAX_SPRAY : near ? CPU_PUFFS / 2 : CPU_PUFFS);
}
