/*
 * Bakes the ground around the camera, a few rows of a chunk in each step of
 * the world. It counts blocks and not time, so that the same drive is baked
 * the same way.
 */
#include <string.h>

#include "drive_scene_internal.h"

/*
 * What a step may bake, in slow blocks (see pc_bake_chunk_rows), about 17
 * microseconds each: some 5 chunks of a city in a second. Fewer make lighter
 * frames, and more of the overview seen at speed.
 */
#define BUDGET 140
#define ROW_COST 30 /* a row's, besides its slow blocks */
#define MARGIN 160.0f     /* world pixels ready past what is in sight */
#define AHEAD_SECONDS 1.0f /* of travel to be ready for */
#define STEPS_PER_SECOND 120.0f

void _pc_drop_chunk(PC_GROUND_PICTURE *ground, int slot)
{
    if (ground->chunks[slot] != ground->outer) {
        pc_destroy_texture(ground->chunks[slot]);
    }
    ground->chunks[slot] = NULL;
    pc_destroy_texture(ground->decks[slot]);
    ground->decks[slot] = NULL;
    ground->deck_squares[slot] = 0;
    ground->deep[slot] = 0;
    ground->water[slot].count = 0;
}

/*
 * The squares of the chunk just baked that came out as the open sea's, to
 * the byte: those move with it. Anything painted on one keeps it still.
 */
static uint64_t find_deep(PC_GROUND_PICTURE *ground)
{
    const int side = PC_CHUNK_TEXELS / PC_SEA_SQUARES;
    int pitch, plain_pitch, column, row, y;
    const uint8_t *baked = pc_get_image_pixels(ground->chunk, &pitch);
    const uint8_t *plain;
    uint64_t deep = 0;

    if (ground->plain == NULL) {
        return 0;
    }
    plain = pc_get_image_pixels(ground->plain, &plain_pitch);
    for (row = 0; row < PC_SEA_SQUARES; row++) {
        for (column = 0; column < PC_SEA_SQUARES; column++) {
            const int left = (PC_CHUNK_BORDER + column * side) * 4;

            for (y = 0; y < side; y++) {
                const int line = PC_CHUNK_BORDER + row * side + y;

                if (memcmp(baked + (size_t)line * pitch + left,
                           plain + (size_t)line * plain_pitch + left,
                           (size_t)side * 4) != 0) {
                    break;
                }
            }
            if (y == side) {
                deep |= (uint64_t)1 << (row * PC_SEA_SQUARES + column);
            }
        }
    }
    return deep;
}

/* Bakes rows of the planned chunk; the last makes its texture. The cost. */
static int bake_rows(PC_DRIVE_SCENE *scene, int rows)
{
    PC_GROUND_PICTURE *ground = &scene->ground;
    PC_GROUND_CACHE *cache = &ground->cache;
    const float origin = pc_get_ground_origin(cache);
    const float left = origin + cache->baking % cache->side * PC_CHUNK_PIXELS;
    const float top = origin + cache->baking / cache->side * PC_CHUNK_PIXELS;
    int pitch, slot, slow;
    bool decks;
    uint8_t *pixels = pc_get_image_pixels(ground->chunk, &pitch);

    if (cache->row == 0) {
        pc_find_nearby(&ground->nearby, &scene->level, &scene->roads, left,
                       top);
        if (ground->nearby.open_sea) {
            slot = pc_finish_ground(cache);
            _pc_drop_chunk(ground, slot);
            ground->chunks[slot] = ground->outer;
            return ROW_COST;
        }
    }
    decks = pc_has_decks(&ground->nearby.roads);
    if (cache->row == 0) {
        ground->baked_deck = 0;
    }
    ground->nearby.roads.bare = true;
    slow = pc_bake_chunk_rows(&ground->nearby.level, &ground->nearby.roads,
                              &ground->art, left, top, pixels, pitch,
                              cache->row, rows);
    ground->nearby.roads.bare = false;
    if (decks) {
        pixels = pc_get_image_pixels(ground->deck, &pitch);
        slow += pc_bake_deck_rows(&ground->nearby.level,
                                  &ground->nearby.roads, &ground->art, left,
                                  top, pixels, pitch, cache->row, rows,
                                  &ground->baked_deck);
    }
    cache->row += rows;
    if (cache->row >= PC_CHUNK_ROWS) {
        slot = pc_finish_ground(cache);
        _pc_drop_chunk(ground, slot);
        ground->chunks[slot] =
            pc_create_opaque_texture(ground->graphics, ground->chunk);
        ground->deep[slot] = find_deep(ground);
        if (decks && ground->baked_deck != 0) {
            ground->decks[slot] =
                pc_create_texture(ground->graphics, ground->deck);
            ground->deck_squares[slot] = ground->baked_deck;
        }
        pc_pick_water(&ground->water[slot], &ground->nearby.level,
                      &ground->nearby.roads, left, top, PC_CHUNK_PIXELS);
    }
    return rows * ROW_COST * (decks ? 2 : 1) + slow;
}

/* False if nothing can be seen. */
static bool get_sight(PC_GROUND_SIGHT *sight, const PC_DRIVE_SCENE *scene)
{
    const PC_CAMERA *view = &scene->world.players[0].view;
    const PC_GRAPHICS *g = scene->ground.graphics;
    float radius, zoom;
    int width, height, i;

    zoom = g == NULL ? 0.0f : _pc_get_view_zoom(g, view, &radius);
    if (zoom <= 0.0f) {
        return false;
    }
    pc_get_graphics_size(g, &width, &height);
    sight->half[0] = width / 2.0f / zoom;
    sight->half[1] = height / 2.0f / zoom;
    sight->angle = view->angle;
    sight->margin = MARGIN;
    for (i = 0; i < 2; i++) {
        sight->center[i] = view->position[i];
        sight->ahead[i] =
            view->position[i] +
            (view->position[i] - scene->previous_view.position[i]) *
                STEPS_PER_SECOND * AHEAD_SECONDS;
    }
    return true;
}

void _pc_step_ground(PC_DRIVE_SCENE *scene)
{
    PC_GROUND_PICTURE *ground = &scene->ground;
    PC_GROUND_SIGHT sight;

    if (!get_sight(&sight, scene)) {
        return;
    }
    ground->budget += BUDGET; /* a row too many is paid in the next step */
    while (ground->budget > 0) {
        if (!pc_plan_ground(&ground->cache, &sight)) {
            ground->budget = 0;
            break;
        }
        ground->budget -= bake_rows(scene, 1);
    }
}

void _pc_fill_ground(PC_DRIVE_SCENE *scene)
{
    PC_GROUND_SIGHT sight;

    if (!get_sight(&sight, scene)) {
        return;
    }
    sight.margin = 0.0f; /* the circle around the screen */
    sight.ahead[0] = sight.center[0];
    sight.ahead[1] = sight.center[1];
    while (pc_plan_ground(&scene->ground.cache, &sight)) {
        bake_rows(scene, PC_CHUNK_ROWS);
    }
}
