/* The driving scene without a window or audio, drawn into an image. */
#include <string.h>

#include "check.h"
#include "pc/building_view.h"
#include "pc/drive_scene.h"
#include "pc/image.h"

#include "drive_scene_internal.h"

#define WIDTH 320
#define HEIGHT 240

static PC_STAGE stage;
static PC_DRIVE_SCENE state;
static int entered, left;

static void count_events(PC_STAGE *s, const PC_EVENT *event)
{
    if (event->type == PC_EVENT_SENSOR) {
        CHECK(event->node == state.sensor);
        entered += event->code == 1;
        left += event->code == 0;
    }
    pc_drive_scene.handle(s, event);
}

static void check_node(PC_NODE_ID id, const PC_POLYGON *shape)
{
    const PC_NODE *node = pc_get_node(&stage.nodes, id);

    CHECK(node != NULL);
    if (node != NULL) {
        CLOSE(node->world.position[0], shape->center[0], 0.0);
        CLOSE(node->world.position[1], shape->center[1], 0.0);
        CLOSE(node->world.angle, shape->angle, 0.0);
    }
}

/* Puts (x, y) at the center of the picture, unrotated. */
static void look_at(float x, float y)
{
    state.world.view.position[0] = x;
    state.world.view.position[1] = y;
    state.world.view.angle = 0.0f;
    state.world.view.zoom = 1.0f;
    state.previous_view = state.world.view;
}

static void test_mirror(void)
{
    const PC_CONTROLS input = {1.0f, 0.3f, false, 0};
    static PC_WORLD expected;
    int i;

    pc_init_world(&expected);
    pc_apply_level(&expected, &state.level, &state.roads);
    for (i = 0; i < 240; i++) {
        pc_step_stage(&stage, &input);
        pc_step_world(&expected, &input);
    }
    CLOSE(state.world.car.collider.center[0], expected.car.collider.center[0],
          0.0);
    CHECK(fabsf(expected.car.collider.center[0]) > 10.0f);
    for (i = 0; i < PC_WORLD_BODY_COUNT; i++) {
        check_node(state.bodies[i], &expected.bodies[i].shape);
    }
    CHECK(expected.traffic.count > 0);
    for (i = 0; i < expected.traffic.count; i++) {
        check_node(state.traffic[i],
                   &expected.traffic.cars[i].vehicle.collider);
    }
    check_node(state.car, &expected.car.collider);
    check_node(state.sprite, &expected.car.collider);
    check_node(state.sensor, &expected.sensor);
}

/* The mouse wheel's event reaches the camera. */
static void test_zoom_event(void)
{
    const PC_CONTROLS input = {0.0f, 0.0f, false, 0};
    PC_EVENT event = {0};

    event.type = PC_EVENT_ZOOM;
    event.value = -1.0f;
    CHECK(pc_push_event(&stage.events, &event));
    pc_step_stage(&stage, &input);
    CHECK(state.world.view.zoom_factor < 1.0f);
}

static PC_COLOR pixel_at(PC_GRAPHICS *g, const PC_IMAGE *target, float x,
                         float y)
{
    look_at(x, y);
    pc_draw_stage(&stage, 1.0f, g);
    return pc_get_image_pixel(target, WIDTH / 2, HEIGHT / 2);
}

/* The colours are the art's, so only their leaning is checked. */
static void test_picture(PC_GRAPHICS *g, const PC_IMAGE *target)
{
    const float *crate = state.world.bodies[PC_WORLD_CRATE].shape.center;
    PC_COLOR c;

    c = pixel_at(g, target, crate[0], crate[1]); /* wood */
    CHECK(c.r > c.g && c.g > c.b);

    /* The level's pond, in the north west. */
    c = pixel_at(g, target, -920.0f, -820.0f);
    CHECK(c.b > c.r + 25);

    /* Past the baked chunks the paving goes on. */
    c = pixel_at(g, target, -3000.0f, -3000.0f);
    CHECK(c.r > c.b);
}

/* Big windows: the ground is still there on the CPU renderer. */
static void test_large(int width, int height)
{
    PC_IMAGE *target = pc_create_image(width, height);
    PC_GRAPHICS *g = pc_create_image_graphics(target);
    static PC_DRIVE_SCENE large;
    PC_STAGE *s = &stage;
    void *small = s->state;
    int i, j;

    CHECK(g != NULL && pc_load_drive_scene(&large, g, NULL));
    if (failures == 0) {
        /* The same nodes, drawn with textures made for this renderer. */
        large.world = state.world;
        large.world.view.position[0] = -920.0f; /* the pond */
        large.world.view.position[1] = -820.0f;
        large.world.view.angle = 30.0f;
        large.world.view.zoom = 1.6f;
        large.previous_view = large.world.view;
        s->state = &large;
        pc_draw_stage(s, 1.0f, g);
        s->state = small;
        for (i = 1; i < 6; i++) {
            for (j = 1; j < 6; j++) {
                const PC_COLOR c = pc_get_image_pixel(target, width * i / 6,
                                                      height * j / 6);

                /* Nothing drawn would leave the picture black. */
                CHECK(c.r + c.g + c.b > 30);
            }
        }
    }
    pc_unload_drive_scene(&large);
    pc_destroy_graphics(g);
    pc_destroy_image(target);
}

/* Drawing a step at alpha 0 repeats the end of the step before it. */
static void test_blending(PC_GRAPHICS *g, const PC_IMAGE *target)
{
    const PC_CONTROLS input = {0.0f, 0.0f, false, 0};
    PC_BODY *crate = &state.world.bodies[PC_WORLD_CRATE];
    static PC_COLOR before[HEIGHT][WIDTH];
    int x, y, moved = 0, wrong = 0;

    crate->type = PC_BODY_KINEMATIC;
    crate->angular_velocity = 30.0f; /* 14 degrees per step */
    pc_step_stage(&stage, &input);
    look_at(crate->shape.center[0], crate->shape.center[1]);
    pc_draw_stage(&stage, 1.0f, g);
    for (y = 0; y < HEIGHT; y++) {
        for (x = 0; x < WIDTH; x++) {
            before[y][x] = pc_get_image_pixel(target, x, y);
        }
    }

    pc_step_stage(&stage, &input);
    look_at(crate->shape.center[0], crate->shape.center[1]);
    for (int pass = 0; pass < 2; pass++) {
        int *different = pass == 0 ? &wrong : &moved;

        pc_draw_stage(&stage, (float)pass, g);
        for (y = 0; y < HEIGHT; y++) {
            for (x = 0; x < WIDTH; x++) {
                const PC_COLOR c = pc_get_image_pixel(target, x, y);

                *different += memcmp(&c, &before[y][x], sizeof(c)) != 0;
            }
        }
    }
    CHECK(wrong <= 8); /* rounding at the edges */
    CHECK(moved > 50);
}

/* With an atlas, the car shows the cell of its heading. */
static void test_car_atlas(PC_GRAPHICS *g, const PC_IMAGE *target)
{
    PC_IMAGE *atlas = pc_create_image(512, 256);
    PC_NODE *car = pc_get_node(&stage.nodes, state.sprite);
    int x, y;

    CHECK(atlas != NULL && car != NULL);
    for (y = 0; y < 256; y++) {
        for (x = 0; x < 512; x++) {
            const PC_COLOR cell = {(uint8_t)((y / 32 * 8 + x / 64) * 4), 0, 255,
                                   255};

            pc_put_image_pixel(atlas, x, y, cell);
        }
    }
    CHECK(pc_set_drive_car_atlas(&state, g, atlas));
    car->world.angle = car->previous.angle = 90.0f;
    CHECK(pixel_at(g, target, car->world.position[0],
                   car->world.position[1]).r == 16 * 4);
    /* The cell covers what pc_fleet says, whatever the atlas's size. */
    CHECK(pixel_at(g, target, car->world.position[0],
                   car->world.position[1] + 22.0f).r == 16 * 4);
    pc_destroy_image(atlas);
}

/* A vehicle of the traffic shows in its own colour, damaged or not. */
static void test_traffic(PC_GRAPHICS *g, const PC_IMAGE *target)
{
    PC_NODE *node = pc_get_node(&stage.nodes, state.traffic[0]);
    const PC_TRAFFIC_CAR *car = &state.world.traffic.cars[0];
    int look;

    CHECK(node != NULL && car->kind == PC_FLEET_HATCHBACK);
    state.world.traffic.cars[0].paint = 2; /* blue */
    node->world.position[0] = node->previous.position[0] = -40.0f;
    node->world.position[1] = node->previous.position[1] = -40.0f;
    node->world.angle = node->previous.angle = 0.0f;
    for (look = 0; look < 2; look++) {
        /* The hood; the player's, under the same light, is red. */
        const PC_COLOR c = pixel_at(g, target, -26.0f, -40.0f);

        CHECK(c.b > c.r + 20);
        state.world.traffic_damage[0].zones[PC_ZONE_FRONT] = 1.0f;
    }
    state.world.traffic_damage[0].zones[PC_ZONE_FRONT] = 0.0f;
}

/* The lamp that the light shows, on its post. */
static void test_lights(PC_GRAPHICS *g, const PC_IMAGE *target)
{
    static const float along[] = {29.8f, 23.6f, 17.4f}; /* as in DESIGN.md */
    PC_TRAFFIC *t = &state.world.traffic;
    const PC_LIGHT *light = &t->map.lights[0];
    const float angle = light->angle / 57.29578f;
    const uint32_t step = t->step;
    bool seen[3] = {false, false, false};

    CHECK(t->map.light_count > 0);
    for (t->step = 0; t->step < 2000; t->step += 60) {
        const PC_LAMP lamp =
            pc_get_lamp(light->controller, light->phase, t->step);
        const float x = light->foot[0] + cosf(angle) * along[lamp] +
                        sinf(angle) * 3.1f;
        const float y = light->foot[1] + sinf(angle) * along[lamp] -
                        cosf(angle) * 3.1f;
        const PC_COLOR c = pixel_at(g, target, x, y);

        seen[lamp] = true;
        CHECK(c.r > 150 || c.g > 150); /* it shines */
        CHECK(lamp != PC_LAMP_RED || c.r > c.g + 80);
        CHECK(lamp != PC_LAMP_GREEN || c.g > c.r + 50);
        CHECK(lamp != PC_LAMP_AMBER || (c.r > c.b + 80 && c.g > c.b + 40));
    }
    CHECK(seen[0] && seen[1] && seen[2]);
    t->step = step;
}

/* An atlas of one colour, as large as asked. */
static void set_plain_atlas(PC_GRAPHICS *g, PC_DAMAGE_LOOK look, int width,
                            PC_COLOR color)
{
    PC_IMAGE *atlas = pc_create_image(width, width / 2);
    int x, y;

    for (y = 0; y < width / 2; y++) {
        for (x = 0; x < width; x++) {
            pc_put_image_pixel(atlas, x, y, color);
        }
    }
    CHECK(_pc_set_body_atlas(&state.fleet[PC_PLAYER_KIND], g, look, atlas));
    pc_destroy_image(atlas);
}

static const PC_COLOR looks[PC_LOOKS] = {
    {250, 0, 0, 255}, {0, 250, 0, 255}, {0, 0, 250, 255}};

/* On this renderer a damaged vehicle has one look, the worst there is. */
static void test_damaged_look(PC_GRAPHICS *g, const PC_IMAGE *target)
{
    PC_VEHICLE_ART *art = &state.fleet[PC_PLAYER_KIND];
    const PC_NODE *car = pc_get_node(&stage.nodes, state.sprite);
    const float x = car->world.position[0], y = car->world.position[1];
    PC_TEXTURE *wrecked, *dented;
    PC_EVENT key = {0};
    int i;

    for (i = 0; i < PC_LOOKS; i++) { /* the damage at half the size */
        set_plain_atlas(g, (PC_DAMAGE_LOOK)i, i == PC_INTACT ? 512 : 256,
                        looks[i]);
    }
    state.world.car_damage.zones[PC_ZONE_REAR] = 0.1f;
    CHECK(pixel_at(g, target, x, y).r == 250);
    state.world.car_damage.zones[PC_ZONE_REAR] = 0.3f;
    CHECK(pixel_at(g, target, x, y).g == 250);
    state.world.car_damage.zones[PC_ZONE_FRONT] = 0.7f;
    CHECK(pixel_at(g, target, x, y).b == 250);

    /* A missing picture is replaced by the next milder one. */
    wrecked = art->levels[PC_WRECKED][0];
    dented = art->levels[PC_DENTED][0];
    art->levels[PC_WRECKED][0] = NULL;
    CHECK(pixel_at(g, target, x, y).g == 250);
    art->levels[PC_DENTED][0] = NULL;
    CHECK(pixel_at(g, target, x, y).r == 250);
    art->levels[PC_WRECKED][0] = wrecked;
    art->levels[PC_DENTED][0] = dented;

    key.type = PC_EVENT_KEY_DOWN;
    key.code = 'r';
    pc_drive_scene.handle(&stage, &key);
    CHECK(state.world.car_damage.zones[PC_ZONE_FRONT] == 0.0f);
    CHECK(pixel_at(g, target, x, y).r == 250);
}

/*
 * The GPU's pieces, drawn here on the CPU: each zone shows its own atlas, and
 * nothing of what is behind comes through the cuts.
 */
static void test_mixed_cell(PC_GRAPHICS *g, const PC_IMAGE *target)
{
    static const PC_DAMAGE_LOOK zones[PC_DAMAGE_ZONES] = {
        PC_WRECKED, PC_INTACT, PC_DENTED, PC_INTACT};
    const PC_FLEET_VEHICLE *size = &pc_fleet[PC_PLAYER_KIND];
    const PC_COLOR black = {0, 0, 0, 255};
    const float zoom = 4.0f;
    const PC_TEXTURE *atlases[PC_DAMAGE_ZONES];
    PC_TRANSFORM view;
    int i, x, y;

    for (i = 0; i < PC_DAMAGE_ZONES; i++) {
        atlases[i] = state.fleet[PC_PLAYER_KIND].levels[zones[i]][0];
    }
    for (i = 0; i < 24; i++) {
        const PC_POSE pose = {{0.0f, 0.0f}, i * 17.0f};
        const float c = cosf(pose.angle * 3.14159265f / 180.0f);
        const float s = sinf(pose.angle * 3.14159265f / 180.0f);
        int gaps = 0, wrong = 0, inside = 0;

        pc_identity_transform(&view);
        pc_scale_transform(&view, zoom, zoom);
        pc_translate_transform(&view, WIDTH / 2.0f, HEIGHT / 2.0f);
        pc_set_graphics_view(g, &view);
        pc_clear_graphics(g, black);
        _pc_draw_mixed_cell(g, atlases, size, &pose);
        pc_set_graphics_view(g, NULL);
        for (y = 0; y < HEIGHT; y++) {
            for (x = 0; x < WIDTH; x++) {
                const float dx = (x + 0.5f - WIDTH / 2.0f) / zoom;
                const float dy = (y + 0.5f - HEIGHT / 2.0f) / zoom;
                const float along = c * dx + s * dy;
                const float across = c * dy - s * dx;
                const float edge = fminf(fabsf(fabsf(along) - size->cut),
                                         fabsf(across));
                const PC_COLOR pixel = pc_get_image_pixel(target, x, y);
                const PC_DAMAGE_LOOK look =
                    zones[along > size->cut    ? PC_ZONE_FRONT
                          : along < -size->cut ? PC_ZONE_REAR
                          : across < 0.0f      ? PC_ZONE_LEFT
                                               : PC_ZONE_RIGHT];

                if (fabsf(along) > size->cell_width / 2.0f - 0.5f ||
                    fabsf(across) > size->cell_height / 2.0f - 0.5f) {
                    continue;
                }
                inside++;
                gaps += pixel.r + pixel.g + pixel.b != 250;
                wrong += edge > 0.5f &&
                         memcmp(&pixel, &looks[look], sizeof(pixel)) != 0;
            }
        }
        CHECK(inside > 15000);
        CHECK(gaps == 0);
        CHECK(wrong == 0);
    }
}

/* How many pixels change when the smoke is drawn. */
static int count_smoke(PC_GRAPHICS *g, const PC_IMAGE *target, float x,
                       float y)
{
    PC_TEXTURE *atlas = state.smoke_texture;
    static PC_COLOR before[HEIGHT][WIDTH];
    int i, j, changed = 0;

    look_at(x, y);
    state.world.view.zoom = state.previous_view.zoom = 4.0f;
    state.smoke_texture = NULL;
    pc_draw_stage(&stage, 1.0f, g);
    for (j = 0; j < HEIGHT; j++) {
        for (i = 0; i < WIDTH; i++) {
            before[j][i] = pc_get_image_pixel(target, i, j);
        }
    }
    state.smoke_texture = atlas;
    pc_draw_stage(&stage, 1.0f, g);
    for (j = 0; j < HEIGHT; j++) {
        for (i = 0; i < WIDTH; i++) {
            const PC_COLOR c = pc_get_image_pixel(target, i, j);

            changed += memcmp(&c, &before[j][i], sizeof(c)) != 0;
        }
    }
    return changed;
}

/* The player's exhaust shows, and the scene goes on without its atlas. */
static void test_exhaust(PC_GRAPHICS *g, const PC_IMAGE *target)
{
    const PC_CONTROLS input = {0.0f, 0.0f, false, 0};
    const float *car = state.world.car.collider.center;
    int i;

    CHECK(state.smoke_texture != NULL);
    state.world.car.velocity[0] = state.world.car.velocity[1] = 0.0f;
    for (i = 0; i < 120; i++) {
        pc_step_stage(&stage, &input);
    }
    CHECK(count_smoke(g, target, car[0], car[1]) > 200);
}

static int count_engine_puffs(void)
{
    int i, count = 0;

    for (i = 0; i < PC_MAX_PUFFS; i++) {
        PC_VEC2 at;
        float size;
        int column;

        count += state.smoke.puffs[i].tone != PC_SMOKE_EXHAUST &&
                 pc_get_puff(&state.smoke, i, 1.0f, at, &size, &column);
    }
    return count;
}

static void step_many(int steps)
{
    const PC_CONTROLS input = {0.0f, 0.0f, false, 0};

    while (steps-- > 0) {
        pc_step_stage(&stage, &input);
    }
}

static void move_parked(float distance)
{
    int i;

    for (i = 0; i < state.world.parked_count; i++) {
        PC_VEC2 move = {distance, distance};

        pc_translate_polygon(&state.world.parked[i].shape, move);
    }
}

/* Damaged engines in sight smoke until they are repaired. */
static void test_engine_smoke(PC_GRAPHICS *g, const PC_IMAGE *target)
{
    const float *parked = state.world.parked[0].shape.center;
    PC_EVENT key = {0};
    int i, one;

    CHECK(state.world.parked_count > 3);
    CHECK(count_engine_puffs() == 0);
    state.world.parked_damage[0].engine = 1.0f;
    step_many(240);
    one = count_engine_puffs();
    CHECK(one > 10);
    CHECK(count_smoke(g, target, parked[0], parked[1]) > 200);

    /* However many there are, the nearest two and the player's. */
    for (i = 0; i < state.world.parked_count; i++) {
        state.world.parked_damage[i].engine = 1.0f;
    }
    step_many(240);
    CHECK(count_engine_puffs() > one);
    CHECK(count_engine_puffs() <= 2 * one + 2);

    /* Too far to be seen; and back. */
    move_parked(5000.0f);
    step_many(240);
    CHECK(count_engine_puffs() == 0);
    move_parked(-5000.0f);
    step_many(60);
    CHECK(count_engine_puffs() > 0);

    key.type = PC_EVENT_KEY_DOWN;
    key.code = 'r';
    pc_drive_scene.handle(&stage, &key);
    step_many(240);
    CHECK(count_engine_puffs() == 0);
}

/*
 * A broken down vehicle of the traffic smokes, and once out of sight it is
 * put elsewhere, where its picture starts at once: it does not cross the city.
 */
static void test_broken_down(void)
{
    const PC_WORLD *w = &state.world;
    int i, k, exhausts = 0, moved = 0;

    /* The far ones show nothing, but some near one has its exhaust. */
    for (i = 0; i < PC_MAX_PUFFS; i++) {
        const PC_PUFF *puff = &state.smoke.puffs[i];

        exhausts += puff->age < puff->life &&
                    hypotf(puff->origin[0] - w->car.collider.center[0],
                           puff->origin[1] - w->car.collider.center[1]) >
                        60.0f;
    }
    CHECK(exhausts > 0);
    for (i = 0; i < w->traffic.count; i++) {
        state.world.traffic_damage[i].engine = 1.0f;
    }
    step_many(120);
    CHECK(count_engine_puffs() > 0);
    for (i = 0; i < 1200; i++) {
        PC_VEC2 before[PC_MAX_TRAFFIC];

        for (k = 0; k < w->traffic.count; k++) {
            const float *at = w->traffic.cars[k].vehicle.collider.center;

            before[k][0] = at[0];
            before[k][1] = at[1];
        }
        step_many(1);
        for (k = 0; k < w->traffic.count; k++) {
            const float *at = w->traffic.cars[k].vehicle.collider.center;
            const PC_NODE *node = pc_get_node(&stage.nodes, state.traffic[k]);

            moved += hypotf(at[0] - before[k][0], at[1] - before[k][1]) > 100;
            CHECK(hypotf(node->world.position[0] - node->previous.position[0],
                         node->world.position[1] - node->previous.position[1]) <
                  20.0f);
        }
    }
    CHECK(moved > 0);
    pc_repair_world(&state.world);
}

/* A raised roof starts with its own outline, not the paving beside it. */
static void test_roof_edge(PC_GRAPHICS *g, const PC_IMAGE *target)
{
    PC_NODE *car = pc_get_node(&stage.nodes, state.sprite);
    const PC_BUILDING *b = &state.level.buildings[1];
    /* West of the building: that wall shows and the roof leans east. */
    const PC_VEC2 eye = {b->left - 100.0f, b->top + b->height / 2.0f};
    const PC_VEC2 inside = {b->left + 0.2f, eye[1]};
    PC_VEC2 raised;

    CHECK(car != NULL);
    car->world.position[0] = car->previous.position[0] = eye[0];
    car->world.position[1] = car->previous.position[1] = eye[1];
    pc_project_point(raised, inside, eye,
                     pc_get_height_scale(b->floors * PC_FLOOR_HEIGHT));
    look_at(raised[0], raised[1]);
    state.world.view.zoom = 16.0f;
    state.previous_view = state.world.view;
    pc_draw_stage(&stage, 1.0f, g);
    CHECK(pc_get_image_pixel(target, WIDTH / 2, HEIGHT / 2).r < 90);
}

static void test_events(void)
{
    const PC_CONTROLS input = {0.0f, 0.0f, false, 0};
    PC_BODY *cone = &state.world.bodies[PC_WORLD_CONE];
    PC_EVENT key = {0};
    PC_VEC2 ahead, away = {-600.0f, 600.0f};

    pc_set_polygon_position(&cone->shape, away);
    pc_step_stage(&stage, &input);
    CHECK(!state.world.sensor_hit);
    entered = left = 0;

    ahead[0] = state.world.sensor.center[0];
    ahead[1] = state.world.sensor.center[1];
    pc_set_polygon_position(&cone->shape, ahead);
    pc_step_stage(&stage, &input);
    pc_step_stage(&stage, &input);
    CHECK(entered == 1 && left == 0);
    pc_set_polygon_position(&cone->shape, away);
    pc_step_stage(&stage, &input);
    CHECK(entered == 1 && left == 1);

    key.type = PC_EVENT_KEY_DOWN;
    key.code = 'm';
    pc_push_event(&stage.events, &key);
    pc_step_stage(&stage, &input);
    CHECK(state.muted);
    pc_push_event(&stage.events, &key);
    pc_step_stage(&stage, &input);
    CHECK(!state.muted);
}

int main(void)
{
    PC_SCENE scene = pc_drive_scene;
    PC_IMAGE *target = pc_create_image(WIDTH, HEIGHT);
    PC_GRAPHICS *g = pc_create_image_graphics(target);

    scene.handle = count_events;
    CHECK(g != NULL);
    CHECK(pc_load_drive_scene(&state, g, NULL));
    CHECK(pc_start_stage(&stage, &scene, &state));
    if (failures == 0) {
        test_mirror();
        test_zoom_event();
        test_picture(g, target);
        test_traffic(g, target);
        test_lights(g, target);
        test_blending(g, target);
        test_exhaust(g, target);
        test_engine_smoke(g, target);
        test_broken_down();
        test_events();
        test_car_atlas(g, target);
        test_damaged_look(g, target);
        test_mixed_cell(g, target);
        test_roof_edge(g, target);
        test_large(1920, 1080);
        test_large(3840, 2160);
    }
    pc_stop_stage(&stage);
    pc_unload_drive_scene(&state);
    pc_destroy_graphics(g);
    pc_destroy_image(target);

    return report();
}
