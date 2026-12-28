/* The sea beside a bridge of the shipped level, drawn into an image. */
#include <math.h>
#include <string.h>

#include "check.h"
#include "pc/building_view.h"
#include "pc/drive_scene.h"
#include "pc/image.h"

#include "drive_scene_internal.h"

#define WIDTH 480
#define HEIGHT 360
#define FRAME 3
#define REACH (PC_RAIL_WIDTH + 2.5f) /* past the rail: vertices are rounded */
#define SHADOW 14.0f

static PC_STAGE stage;
static PC_DRIVE_SCENE state;
static PC_PLAYER *const player = &state.world.players[0];
static PC_ROAD_NETWORK roads; /* with the bridge */
static PC_COLOR with[HEIGHT][WIDTH];

/* The longest bridge's road; its middle goes in at. */
static int find_bridge(PC_VEC2 at)
{
    float longest = 0.0f;
    int found = -1, i, b, k;

    for (i = 0; i < roads.count; i++) {
        const PC_ROAD_PATH *path = &roads.paths[i];

        for (b = 0; b < path->bridge_count; b++) {
            const PC_BRIDGE *bridge = &path->bridges[b];

            if (bridge->to - bridge->from <= longest) {
                continue;
            }
            longest = bridge->to - bridge->from;
            found = i;
            for (k = 0; k < path->count - 1 &&
                        path->samples[k].distance <
                            (bridge->from + bridge->to) / 2.0f; k++) {
            }
            at[0] = path->samples[k].x;
            at[1] = path->samples[k].y;
        }
    }
    return found;
}

static void draw(PC_GRAPHICS *g, int frame)
{
    _pc_fill_ground(&state);
    state.ground.frame = frame;
    state.water.count = 0;
    pc_draw_stage(&stage, 1.0f, g);
}

static bool is_over(float x, float y)
{
    PC_ROAD_HIT hit;

    pc_find_road(&hit, &roads, x, y);

    return hit.edge < REACH;
}

/* Only the deck, its rails and its shadow differ from there being none. */
static void test_sea(PC_GRAPHICS *g, const PC_IMAGE *target, float drop)
{
    const PC_NODE *car = pc_get_node(&stage.nodes, state.sprite);
    const float k = pc_get_height_scale(-drop);
    PC_VEC2 at = {0.0f, 0.0f};
    const int road = find_bridge(at);
    float eye[2], radius, zoom;
    int x, y, i, same = 0, wrong = 0, still = 0;

    CHECK(road >= 0 && car != NULL);
    eye[0] = car->world.position[0];
    eye[1] = car->world.position[1];
    state.roads = roads;
    player->view.position[0] = at[0];
    player->view.position[1] = at[1];
    player->view.angle = 0.0f;
    player->view.zoom = 1.0f;
    state.previous_view = player->view;
    zoom = _pc_get_view_zoom(g, &player->view, &radius);
    for (i = 0; i < 2; i++) {
        int slot;

        for (slot = 0; slot < PC_GROUND_SLOTS; slot++) {
            _pc_drop_chunk(&state.ground, slot);
        }
        pc_init_ground_cache(&state.ground.cache, PC_GROUND_CHUNKS);
        pc_fill_heights(&state.world.heights, &state.level, &state.roads);
        state.world.heights.drop = drop;
        draw(g, FRAME);
        for (y = 0; i == 0 && y < HEIGHT; y++) {
            for (x = 0; x < WIDTH; x++) {
                with[y][x] = pc_get_image_pixel(target, x, y);
            }
        }
        state.roads.paths[road] = state.roads.paths[--state.roads.count];
    }
    for (y = 0; y < HEIGHT; y++) {
        for (x = 0; x < WIDTH; x++) {
            const float wx = at[0] + (x + 0.5f - WIDTH / 2.0f) / zoom;
            const float wy = at[1] + (y + 0.5f - HEIGHT / 2.0f) / zoom;
            const float sx = eye[0] + (wx - eye[0]) / k;
            const float sy = eye[1] + (wy - eye[1]) / k;
            const PC_COLOR c = pc_get_image_pixel(target, x, y);

            if (memcmp(&c, &with[y][x], sizeof(c)) == 0) {
                same++;
            } else {
                wrong += !is_over(wx, wy) &&
                         !is_over(sx - SHADOW, sy - SHADOW);
            }
        }
    }
    CHECK(same > WIDTH * HEIGHT / 4);
    CHECK(wrong == 0);
    draw(g, 0);
    for (y = 0; y < HEIGHT; y++) {
        for (x = 0; x < WIDTH; x++) {
            const PC_COLOR c = pc_get_image_pixel(target, x, y);

            still += memcmp(&c, &with[y][x], sizeof(c)) == 0;
        }
    }
    CHECK(still < WIDTH * HEIGHT / 2); /* it was another frame of the loop */
}

int main(void)
{
    PC_IMAGE *target = pc_create_image(WIDTH, HEIGHT);
    PC_GRAPHICS *g = pc_create_image_graphics(target);
    static const PC_CONTROLS none = {0};
    PC_NODE *car;
    PC_VEC2 at = {0.0f, 0.0f};

    CHECK(g != NULL && pc_load_drive_scene(&state, g, NULL));
    CHECK(failures == 0 && pc_start_stage(&stage, &pc_drive_scene, &state));
    if (failures == 0) {
        pc_step_stage(&stage, &none);
        /* In the van: on foot the eye would stay where he starts. */
        player->walker.seat = PC_SEAT_DRIVING;
        player->walker.person.alive = false;
        roads = state.roads;
        find_bridge(at);
        car = pc_get_node(&stage.nodes, state.sprite);
        CHECK(car != NULL);
        car->world.position[0] = car->previous.position[0] = at[0];
        car->world.position[1] = car->previous.position[1] = at[1];
        test_sea(g, target, PC_SEA_DROP);
        test_sea(g, target, 0.0f);
    }
    pc_stop_stage(&stage);
    pc_unload_drive_scene(&state);
    pc_destroy_graphics(g);
    pc_destroy_image(target);

    return report();
}
