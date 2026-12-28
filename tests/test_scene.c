/* The driving scene without a window or audio, drawn into an image. */
#include <string.h>

#include "check.h"
#include "pc/building_view.h"
#include "pc/drive_scene.h"
#include "pc/image.h"

#include "draw_prop_internal.h"
#include "drive_scene_internal.h"
#include "relief_internal.h"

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
static void turn_to(float x, float y)
{
    state.world.view.position[0] = x;
    state.world.view.position[1] = y;
    state.world.view.angle = 0.0f;
    state.world.view.zoom = 1.0f;
    state.previous_view = state.world.view;
}

/* The same, with its ground baked, as it is after driving there. */
static void look_at(float x, float y)
{
    turn_to(x, y);
    _pc_fill_ground(&state);
}

/* The scene starts on foot: these drive. */
static void drive(void)
{
    state.world.walker.seat = PC_SEAT_DRIVING;
    state.world.walker.person.alive = false;
    pc_init_camera(&state.world.view, &state.world.car);
    state.previous_view = state.world.view;
    _pc_fill_ground(&state);
}

static void test_mirror(void)
{
    const PC_CONTROLS input = {.throttle = 1.0f, .steering = 0.3f};
    static PC_WORLD expected;
    int i;

    pc_init_world(&expected);
    pc_apply_level(&expected, &state.level, &state.roads);
    for (i = 0; i < 240; i++) {
        pc_step_stage(&stage, &input);
        pc_step_world(&expected, &(PC_INPUT){.controls = input});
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
    const PC_CONTROLS input = {.throttle = 0.0f};
    PC_EVENT event = {0};

    event.type = PC_EVENT_ZOOM;
    event.value = -1.0f;
    CHECK(pc_push_event(&stage.events, &event));
    pc_step_stage(&stage, &input); /* it comes after this one, */
    pc_step_stage(&stage, &input); /* and this one does it */
    CHECK(state.world.view.zoom_factor < 1.0f);
}

static PC_COLOR pixel_at(PC_GRAPHICS *g, const PC_IMAGE *target, float x,
                         float y)
{
    look_at(x, y);
    pc_draw_stage(&stage, 1.0f, g);
    return pc_get_image_pixel(target, WIDTH / 2, HEIGHT / 2);
}

static int count_baked(void)
{
    const PC_GROUND_CACHE *cache = &state.ground.cache;
    int i, count = 0;

    for (i = 0; i < PC_GROUND_SLOTS; i++) {
        const bool baked = cache->cells[i] >= 0;

        CHECK(baked == (state.ground.chunks[i] != NULL));
        count += baked;
    }
    return count;
}

/* The pond, in the north west of the level; false if it is not blue. */
static bool is_pond_drawn(PC_GRAPHICS *g, const PC_IMAGE *target)
{
    PC_COLOR c;

    pc_draw_stage(&stage, 1.0f, g);
    c = pc_get_image_pixel(target, WIDTH / 2, HEIGHT / 2);

    return c.b > c.r + 25;
}

/*
 * Only what is in sight is baked at the start. Elsewhere the small picture
 * shows until the steps have baked a chunk.
 */
static void test_ground(PC_GRAPHICS *g, const PC_IMAGE *target)
{
    const PC_CAMERA view = state.world.view, previous = state.previous_view;
    const PC_GROUND_CACHE *cache = &state.ground.cache;
    const int middle = PC_GROUND_CHUNKS / 2, pond = middle - 3;
    int row, column, steps = 0;

    CHECK(count_baked() == 9);
    for (row = middle - 1; row <= middle + 1; row++) {
        for (column = middle - 1; column <= middle + 1; column++) {
            CHECK(pc_get_ground_slot(cache, column, row) >= 0);
        }
    }
    turn_to(-920.0f, -820.0f);
    CHECK(pc_get_ground_slot(cache, pond, pond) < 0);
    CHECK(is_pond_drawn(g, target));
    while (pc_get_ground_slot(cache, pond, pond) < 0 && steps < 1000) {
        _pc_step_ground(&state);
        steps++;
    }
    CHECK(steps > 10 && steps < 60); /* it was the first */
    CHECK(count_baked() == 10);
    CHECK(is_pond_drawn(g, target));
    state.world.view = view;
    state.previous_view = previous;
}

/* A device reset bakes again what is in sight; a restart keeps it. */
static void test_reload(PC_GRAPHICS *g)
{
    pc_unload_drive_scene(&state);
    turn_to(0.0f, 0.0f);
    state.world.view.zoom = 1.6f;
    CHECK(pc_load_drive_scene(&state, g, NULL));
    CHECK(state.instrument.scale > 0.0f); /* its pictures are all there */
    CHECK(count_baked() == 9);
    pc_stop_stage(&stage);
    CHECK(pc_start_stage(&stage, &pc_drive_scene, &state));
    drive();
    CHECK(count_baked() == 9);
}

/* The colours are the art's, so only their leaning is checked. */
static void test_picture(PC_GRAPHICS *g, const PC_IMAGE *target)
{
    const float *crate = state.world.bodies[PC_WORLD_CRATE].shape.center;
    PC_COLOR c;

    c = pixel_at(g, target, crate[0], crate[1]); /* wood */
    CHECK(c.r > c.g && c.g > c.b);

    look_at(-920.0f, -820.0f);
    CHECK(is_pond_drawn(g, target));

    /* Past the baked chunks the paving goes on. */
    c = pixel_at(g, target, -6000.0f, -6000.0f);
    CHECK(c.r > c.b);
}

/*
 * A building of every name, turned by eighths, over nothing: each is drawn
 * where it is solid, also those whose pictures are another's or missing.
 */
static void test_looks(int width, int height, float zoom, int eighths)
{
    PC_IMAGE *target = pc_create_image(width, height);
    PC_GRAPHICS *g = pc_create_image_graphics(target);
    const PC_COLOR nothing = {255, 0, 255, 255};
    static PC_DRIVE_SCENE all;
    PC_VEC2 middle = {0.0f, 0.0f};
    PC_POLYGON shape;
    char text[96], error[128];
    int look, turn, i, loaded;

    memset(&all, 0, sizeof(all));
    pc_fill_cells(&all.world.building_cells, &middle, 1, 250.0f);
    CHECK(g != NULL);
    for (loaded = 1; loaded >= 0 && failures == 0; loaded--) {
        for (turn = 0; turn < 8; turn += eighths) {
            for (look = 0; look < PC_BUILDING_LOOKS; look++) {
                const PC_BUILDING *b = &all.level.buildings[0];
                _PC_SCOPE scope = {0};
                const PC_VEC2 eye = {-160.0f, 90.0f};
                float reach;

                snprintf(text, sizeof(text), "building %s 0 0 angle %d",
                         pc_building_looks[look].name, turn * 45);
                CHECK(pc_parse_level(&all.level, text, error, sizeof(error)));
                if (loaded) {
                    CHECK(_pc_load_buildings(&all, g));
                }
                pc_init_rectangle_polygon(&shape, b->width, b->height);
                pc_set_polygon_position(&shape, middle);
                pc_set_polygon_angle(&shape, b->angle);
                scope.width = (float)width;
                scope.height = (float)height;
                scope.zoom = zoom;
                scope.radius = hypotf(scope.width, scope.height) / 2.0f / zoom;
                pc_identity_transform(&scope.view);
                pc_scale_transform(&scope.view, zoom, zoom);
                pc_translate_transform(&scope.view, width / 2.0f,
                                       height / 2.0f);
                pc_set_graphics_view(g, &scope.view);
                pc_clear_graphics(g, nothing);
                _pc_draw_buildings(g, &all, eye, &scope);
                /* A round building leaves its footprint's corners bare. */
                reach = pc_building_looks[look].form->radius >
                                0.25f * fminf(b->width, b->height)
                            ? 0.65f
                            : 0.8f;
                for (i = 0; i < shape.count; i++) {
                    float x = reach * shape.x[i];
                    float y = reach * shape.y[i];
                    PC_COLOR c;

                    pc_transform_coordinates(&scope.view, &x, &y);
                    if (x < 0 || y < 0 || x >= width || y >= height) {
                        continue;
                    }
                    c = pc_get_image_pixel(target, (int)x, (int)y);
                    CHECK(!(c.r == 255 && c.g == 0 && c.b == 255));
                }
            }
        }
        _pc_unload_buildings(&all);
    }
    _pc_unload_buildings(&all);
    pc_destroy_graphics(g);
    pc_destroy_image(target);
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
        _pc_fill_ground(&large);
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
    const PC_CONTROLS input = {.throttle = 0.0f};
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

/* Where a point of the signal's upright face shows from eye. */
static void get_lens_place(const PC_LIGHT *light, float up, float left,
                           const PC_VEC2 eye, PC_VEC2 out)
{
    const _PC_PART part = {-2.7f, left, up};

    _pc_project_part(out, light->foot, light->angle, part, eye);
}

/* The lights alone, on white, from so near that a whole pixel is little. */
static PC_COLOR light_pixel_at(PC_GRAPHICS *g, const PC_IMAGE *target,
                               const PC_VEC2 eye, const PC_VEC2 at)
{
    const PC_COLOR white = {255, 255, 255, 255};
    _PC_SCOPE scope = {.zoom = 4.0f, .width = WIDTH, .height = HEIGHT};

    /* No building is drawn, so this is all of it. */
    memcpy(scope.car.position, eye, sizeof(scope.car.position));
    scope.center[0] = at[0];
    scope.center[1] = at[1];
    scope.radius = 100.0f;
    pc_identity_transform(&scope.view);
    pc_translate_transform(&scope.view, -at[0], -at[1]);
    pc_scale_transform(&scope.view, scope.zoom, scope.zoom);
    pc_translate_transform(&scope.view, WIDTH / 2.0f, HEIGHT / 2.0f);
    pc_clear_graphics(g, white);
    pc_set_graphics_view(g, &scope.view);
    _pc_draw_lights(g, &state, &scope);
    _pc_draw_near_posts(g, &state, &scope);
    pc_set_graphics_view(g, NULL);

    return pc_get_image_pixel(target, WIDTH / 2, HEIGHT / 2);
}

/*
 * The lamp that the light shows, on its signal, whatever its heading, to an
 * eye before it; from behind none shows.
 */
static void test_lights(PC_GRAPHICS *g, const PC_IMAGE *target)
{
    static const float around[4][2] = {{0, 0}, {0, 2}, {0, -2}, {-2, 0}};
    static const float middles[3] = {56.8f, 47.0f, 37.2f}; /* by PC_LAMP */
    PC_TRAFFIC *t = &state.world.traffic;
    PC_LIGHT *light = &t->map.lights[0];
    PC_TEXTURE *lens = state.post_parts.lit;
    const PC_LIGHT was = *light;
    const uint32_t step = t->step;
    int heading, i;

    CHECK(t->map.light_count > 0 && state.post_parts.signal && lens != NULL);
    light->foot[0] = -60.0f; /* in the open */
    light->foot[1] = 40.0f;
    pc_index_world(&state.world);
    for (heading = 0; heading < 16; heading++) {
        bool seen[3] = {false, false, false};
        const _PC_PART front = {-400.0f, 24.0f, 0.0f};
        const _PC_PART back = {400.0f, 24.0f, 0.0f};
        PC_VEC2 eye, behind;

        light->angle = heading * 22.5f - 180.0f;
        _pc_place_part(eye, light->foot, light->angle, front);
        _pc_place_part(behind, light->foot, light->angle, back);
        for (t->step = 0; t->step < 2000; t->step += 120) {
            const PC_LAMP lamp =
                pc_get_lamp(light->controller, light->phase, t->step);
            int r = 0, green = 0, b = 0;

            for (i = 0; i < COUNT(around); i++) {
                PC_VEC2 at;
                PC_COLOR c, unlit;

                get_lens_place(light, middles[lamp] + around[i][0],
                               24.0f + around[i][1], eye, at);
                /* Under it is the unlit lamp, a dim tint of its colour. */
                state.post_parts.lit = NULL;
                c = light_pixel_at(g, target, eye, at);
                CHECK(c.r < 180 && c.r + c.g + c.b < 400);
                state.post_parts.lit = lens;
                c = light_pixel_at(g, target, eye, at);
                r += c.r;
                green += c.g;
                b += c.b;

                get_lens_place(light, middles[lamp] + around[i][0],
                               24.0f + around[i][1], behind, at);
                state.post_parts.lit = NULL;
                unlit = light_pixel_at(g, target, behind, at);
                state.post_parts.lit = lens;
                c = light_pixel_at(g, target, behind, at);
                CHECK(memcmp(&c, &unlit, sizeof(c)) == 0);
            }
            seen[lamp] = true;
            CHECK(r > 600 || green > 600); /* it shines */
            CHECK(lamp != PC_LAMP_RED || r > green + 200);
            CHECK(lamp != PC_LAMP_GREEN || green > r + 100);
            CHECK(lamp != PC_LAMP_AMBER || (r > b + 300 && green > b + 100));
        }
        CHECK(seen[0] && seen[1] && seen[2]);
    }
    *light = was;
    pc_index_world(&state.world);
    t->step = step;
}

/* A pole that is cut behind a building begins at that height. */
static void test_cut_pole(PC_GRAPHICS *g, const PC_IMAGE *target)
{
    const PC_PROP lamp = {{0.0f, 0.0f}, 0.0f, PC_PROP_LAMP, 0};
    const PC_VEC2 eye = {0.0f, 300.0f}; /* it leans up the picture */
    const PC_COLOR white = {255, 255, 255, 255};
    const float scale = pc_get_height_scale(10.0f);
    PC_TRANSFORM to_middle;
    PC_VEC2 at;
    int i;

    /* 10 up on the pole's near side, in the middle of the picture. */
    _pc_project_prop(at, lamp.foot, 10.0f, eye);
    pc_identity_transform(&to_middle);
    pc_translate_transform(&to_middle, -at[0], -at[1] - 1.7f * scale);
    pc_scale_transform(&to_middle, 4.0f, 4.0f);
    pc_translate_transform(&to_middle, WIDTH / 2.0f, HEIGHT / 2.0f);
    for (i = 0; i < 2; i++) {
        PC_COLOR c;

        pc_clear_graphics(g, white);
        pc_set_graphics_view(g, &to_middle);
        _pc_draw_tall_lamp(g, &state.post_parts, &lamp, i * 30.0f, eye);
        pc_set_graphics_view(g, NULL);
        c = pc_get_image_pixel(target, WIDTH / 2, HEIGHT / 2);
        CHECK((c.r == 255 && c.g == 255 && c.b == 255) == (i == 1));
    }
}

/* A building hides of a post only what is under the ray over its edge. */
static void test_hidden_posts(void)
{
    const PC_BUILDING *b = &state.level.buildings[0];
    const float top = b->floors * PC_FLOOR_HEIGHT;
    PC_VEC2 point, eye;

    CHECK(state.level.building_count > 0 && b->angle == 0.0f);
    /* 10 px west of its wall, the eye 200 px east of the point. */
    point[0] = b->left - 10.0f;
    point[1] = b->top + b->height / 2.0f;
    eye[0] = point[0] + 200.0f;
    eye[1] = point[1];
    /* The ray to what is z up passes over the wall at z + (540 - z) / 28.6. */
    CLOSE(_pc_get_hidden_height(&state, point, eye),
          (top - PC_EYE_HEIGHT * 0.035f) / (1.0f - 0.035f), 6.0);
    eye[0] = point[0] - 200.0f; /* now the post is before it */
    CLOSE(_pc_get_hidden_height(&state, point, eye), 0.0, 0.0);
}

static int count_bright(const PC_IMAGE *target)
{
    int x, y, sum = 0;

    for (y = HEIGHT / 2 - 6; y < HEIGHT / 2 + 6; y++) {
        for (x = WIDTH / 2 - 6; x < WIDTH / 2 + 6; x++) {
            const PC_COLOR c = pc_get_image_pixel(target, x, y);

            sum += c.g - c.r;
        }
    }
    return sum;
}

/* A tree's canopy is leafy, and thinner over the car. */
static void test_trees(PC_GRAPHICS *g, const PC_IMAGE *target)
{
    const PC_PROPS *props = &state.world.props;
    PC_NODE *car = pc_get_node(&stage.nodes, state.sprite);
    const PC_POSE previous = car->previous, world = car->world;
    PC_TEXTURE *canopy = state.trees[PC_PROP_BASIL].canopy.texture;
    PC_TEXTURE *faded = state.trees[PC_PROP_BASIL].faded.texture;
    float x, y;
    int i = 0, alone, over, none;

    while (i < props->count - 1 && props->items[i].kind != PC_PROP_BASIL) {
        i++;
    }
    CHECK(props->items[i].kind == PC_PROP_BASIL && canopy != NULL);
    /* The canopy is over the foot, and leans away from the car. */
    x = props->items[i].foot[0];
    y = props->items[i].foot[1];
    car->world.position[0] = car->previous.position[0] = x - 100.0f;
    car->world.position[1] = car->previous.position[1] = y;
    pixel_at(g, target, x, y);
    alone = count_bright(target);
    car->world.position[0] = car->previous.position[0] = x - 24.0f;
    car->world.position[1] = car->previous.position[1] = y;
    pixel_at(g, target, x, y);
    over = count_bright(target);
    state.trees[PC_PROP_BASIL].canopy.texture = NULL;
    state.trees[PC_PROP_BASIL].faded.texture = NULL;
    pixel_at(g, target, x, y);
    none = count_bright(target);
    state.trees[PC_PROP_BASIL].canopy.texture = canopy;
    state.trees[PC_PROP_BASIL].faded.texture = faded;
    CHECK(alone > over + 500 && over > none + 500);
    car->previous = previous;
    car->world = world;
}

/* How many of a level's own lamps, all in sight, are drawn at once here. */
static void test_lamps(PC_GRAPHICS *g, const PC_IMAGE *target)
{
    static PC_PROPS before;
    static PC_COLOR picture[HEIGHT][WIDTH];
    const float x = -140.0f, y = -485.0f;
    int i, k, row, column, drawn = 0;

    before = state.world.props;
    state.world.props.count = 20;
    for (i = 0; i < 20; i++) {
        const PC_PROP lamp = {{x + (float)(i % 5 - 2) * 50.0f + (float)i / 7.0f,
                               y + (float)(i / 5) * 50.0f - 75.0f},
                              0.0f, PC_PROP_LAMP, 0};

        state.world.props.items[i] = lamp;
    }
    state.level.prop_count = 20;
    pc_index_world(&state.world);
    pixel_at(g, target, x, y);
    for (row = 0; row < HEIGHT; row++) {
        for (column = 0; column < WIDTH; column++) {
            picture[row][column] = pc_get_image_pixel(target, column, row);
        }
    }
    for (i = 0; i < 20; i++) { /* those that are missed were drawn */
        const PC_PROP lamp = state.world.props.items[i];
        bool missed = false;

        state.world.props.items[i].foot[0] += 9000.0f; /* out of sight */
        pc_index_world(&state.world);
        pixel_at(g, target, x, y);
        /* Around it, where no other lamp comes; two pixels are one here. */
        for (k = 0; k < 16 * 16; k++) {
            const int sx = (int)(lamp.foot[0] - x) / 2 + WIDTH / 2 + k % 16 - 4;
            const int sy = (int)(lamp.foot[1] - y) / 2 + HEIGHT / 2 + k / 16 - 12;
            const PC_COLOR c = pc_get_image_pixel(target, sx, sy);

            missed = missed || memcmp(&c, &picture[sy][sx], sizeof(c)) != 0;
        }
        drawn += missed;
        state.world.props.items[i] = lamp;
    }
    CHECK(drawn == 12);
    state.level.prop_count = 0;
    state.world.props = before;
    pc_index_world(&state.world);
}

/* The car comes back from the sea in a cut, not across the map. */
static void test_sunk(void)
{
    static const PC_CONTROLS still = {0};
    static PC_WORLD before;
    const PC_CAMERA previous = state.previous_view;
    const PC_NODE *car = pc_get_node(&stage.nodes, state.sprite);
    int i;

    before = state.world;
    for (i = 0; i < PC_MAP_SIDE * PC_MAP_SIDE; i++) {
        state.world.tiles[i] = PC_TERRAIN_SEA;
    }
    state.world.sea_steps = PC_SINK_STEPS - 1;
    pc_step_stage(&stage, &still);
    CHECK(state.world.sunk);
    CHECK(memcmp(&state.previous_view, &state.world.view,
                 sizeof(PC_CAMERA)) == 0);
    CLOSE(car->previous.position[0], car->world.position[0], 0.0);
    CLOSE(car->previous.position[1], car->world.position[1], 0.0);
    state.world = before;
    pc_step_stage(&stage, &still);
    state.previous_view = previous;
}

/* Without any of their pictures the scene is drawn all the same. */
static void test_missing_pictures(PC_GRAPHICS *g, const PC_IMAGE *target)
{
    static PC_DRIVE_SCENE whole;

    look_at(-140.0f, -485.0f); /* nothing to bake while there is a copy */
    whole = state;
    memset(&state.signal, 0, sizeof(state.signal));
    memset(state.lamps, 0, sizeof(state.lamps));
    memset(state.trees, 0, sizeof(state.trees));
    state.lens_texture = NULL;
    CHECK(pixel_at(g, target, -140.0f, -485.0f).r > 0);
    state = whole;
}

static void place_person(int i, int kind, float x, float y, float heading,
                         int move)
{
    PC_PERSON *p = &state.world.people.all[i];

    memset(p, 0, sizeof(*p));
    p->alive = true;
    p->kind = (uint8_t)kind;
    p->move = (uint8_t)move;
    p->heading = heading;
    p->place[0] = p->before[0] = x;
    p->place[1] = p->before[1] = y;
}

static void copy_picture(const PC_IMAGE *target, PC_COLOR (*picture)[WIDTH])
{
    int row, column;

    for (row = 0; row < HEIGHT; row++) {
        for (column = 0; column < WIDTH; column++) {
            picture[row][column] = pc_get_image_pixel(target, column, row);
        }
    }
}

/*
 * Each person in sight changes the picture, one out of sight does not, also
 * with a turned camera; without their pictures nothing is drawn.
 */
static void test_people(PC_GRAPHICS *g, const PC_IMAGE *target)
{
    static PC_COLOR with[HEIGHT][WIDTH], without[HEIGHT][WIDTH];
    static const int moves[4] = {PC_MOVE_STAND, PC_MOVE_RUN, PC_MOVE_LEAP,
                                 PC_MOVE_CRAWL};
    const float x = -140.0f, y = -485.0f;
    int i, angle;

    state.level.people_count = 4;
    state.level.cast_count = 2;
    state.level.cast[0] = PC_PERSON_STUDENT;
    state.level.cast[1] = PC_PERSON_SWIMMER;
    CHECK(_pc_load_people(&state, g));
    CHECK(state.person_art[PC_PERSON_STUDENT][PC_ATLAS_RUN] != NULL);
    CHECK(state.person_shadow == NULL); /* the CPU renderer's */
    for (angle = 0; angle < 90; angle += 45) {
        for (i = 0; i < 4; i++) {
            /* The last one is out of sight. */
            place_person(i, i % 2 ? PC_PERSON_SWIMMER : PC_PERSON_STUDENT,
                         x + (i < 3 ? (float)(i - 1) * 40.0f : 3000.0f), y,
                         (float)i * 100.0f - 22.0f, moves[i]);
        }
        look_at(x, y);
        state.world.view.angle = state.previous_view.angle = (float)angle;
        pc_draw_stage(&stage, 1.0f, g);
        copy_picture(target, with);
        for (i = 0; i < 4; i++) {
            state.world.people.all[i].alive = false;
            pc_draw_stage(&stage, 1.0f, g);
            copy_picture(target, without);
            CHECK((memcmp(with, without, sizeof(with)) != 0) == (i < 3));
            state.world.people.all[i].alive = true;
        }
    }
    _pc_unload_people(&state);
    pc_draw_stage(&stage, 1.0f, g);
    copy_picture(target, with);
    memset(state.world.people.all, 0, sizeof(state.world.people.all));
    pc_draw_stage(&stage, 1.0f, g);
    copy_picture(target, without);
    CHECK(memcmp(with, without, sizeof(with)) == 0);
    state.level.people_count = 0;
    state.level.cast_count = 0;
    state.world.view.angle = state.previous_view.angle = 0.0f;
}

/*
 * A customer shows, each column of its own, and the box on its way; without
 * the pictures nobody does. Who lies on a taken towel is not drawn.
 */
static void test_customer(PC_GRAPHICS *g, const PC_IMAGE *target)
{
    static PC_COLOR with[HEIGHT][WIDTH], without[HEIGHT][WIDTH];
    const float x = -140.0f, y = -485.0f;
    PC_CUSTOMER *c = &state.customers.all[0];
    PC_TOSS *toss = &state.world.delivery.tosses[0];
    PC_TEXTURE *art = state.catch_art[PC_PERSON_STUDENT];
    PC_PERSON bather = {.alive = true, .kind = PC_PERSON_TWOPIECE, .spot = 7};
    int column;

    CHECK(art != NULL && state.catch_art[PC_PERSON_SHOPPER] != NULL);
    CHECK(state.catch_art[PC_PERSON_TWOPIECE] == NULL); /* no sea here */
    CHECK(state.flight_art != NULL && state.toss_art == NULL);
    look_at(x, y);
    pc_draw_stage(&stage, 1.0f, g);
    copy_picture(target, without);
    memset(c, 0, sizeof(*c));
    c->person.alive = true;
    c->person.kind = PC_PERSON_STUDENT;
    c->person.place[0] = c->person.before[0] = x;
    c->person.place[1] = c->person.before[1] = y;
    c->towel = 7;
    for (column = 0; column < 8; column++) {
        c->column = column;
        pc_draw_stage(&stage, 1.0f, g);
        copy_picture(target, with);
        CHECK(memcmp(with, without, sizeof(with)) != 0);
        memcpy(without, with, sizeof(with));
    }
    CHECK(_pc_is_towel_taken(&state, &bather));
    bather.spot = 8;
    CHECK(!_pc_is_towel_taken(&state, &bather));

    *toss = (PC_TOSS){.from = {x - 60.0f, y}, .to = {x, y}, .age = 20,
                      .steps = 48};
    pc_draw_stage(&stage, 1.0f, g);
    copy_picture(target, with);
    CHECK(memcmp(with, without, sizeof(with)) != 0);
    toss->steps = 0;

    state.catch_art[PC_PERSON_STUDENT] = NULL;
    pc_draw_stage(&stage, 1.0f, g);
    copy_picture(target, with);
    CHECK(memcmp(with, without, sizeof(with)) != 0);
    c->person.alive = false;
    pc_draw_stage(&stage, 1.0f, g);
    copy_picture(target, without);
    CHECK(memcmp(with, without, sizeof(with)) == 0);
    state.catch_art[PC_PERSON_STUDENT] = art;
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
    static const PC_CONTROLS idle;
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
    pc_step_stage(&stage, &idle);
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
    const PC_CONTROLS input = {.throttle = 0.0f};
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
    const PC_CONTROLS input = {.throttle = 0.0f};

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
    const PC_CONTROLS input = {.throttle = 0.0f};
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

/*
 * The shadows are found along the coast's walls, and darken the ramps. The
 * test's city has no sea, so an island is put in its place; run it last.
 */
static void test_wall_light(PC_GRAPHICS *g, PC_IMAGE *target)
{
    static const char island[] =
        "sea\nisland grass\n-1200 -1200 0\n1200 -1200 0\n1200 1200 0\n"
        "-1200 1200 0\nclose\nbuilding bakery_cafe 0 1440\n";
    const PC_TRANSFORM to_middle = {1.0f, 0.0f, 0.0f, 1.0f,
                                    WIDTH / 2.0f, HEIGHT / 2.0f};
    const PC_RAMP ramp = {{-100.0f, 0.0f}, {1.0f, 0.0f}, 200.0f, 45.0f, 36.0f,
                          false};
    static float eye[2];
    char error[128] = "";
    int i, dim = 0, lit, dark;

    CHECK(pc_parse_level(&state.level, island, error, sizeof(error)));
    CHECK(pc_build_road_network(&state.roads, &state.level));
    pc_init_world(&state.world);
    CHECK(pc_apply_level(&state.world, &state.level, &state.roads) == NULL);
    _pc_fill_wall_light(&state);
    for (i = 0; i < PC_WALL_LIGHT_SIDE * PC_WALL_LIGHT_SIDE; i++) {
        dim += state.wall_light[i] < 255;
    }
    CHECK(dim > 0);
    CLOSE(_pc_get_wall_light(state.wall_light, 0.0f, 0.0f), 1.0, 1e-6);

    pc_set_graphics_view(g, &to_middle);
    memset(state.wall_light, 255, sizeof state.wall_light);
    _pc_draw_ramp(g, &ramp, 36.0f, eye, state.wall_light);
    lit = pc_get_image_pixel(target, WIDTH / 2, HEIGHT / 2).r;
    memset(state.wall_light, 128, sizeof state.wall_light);
    _pc_draw_ramp(g, &ramp, 36.0f, eye, state.wall_light);
    dark = pc_get_image_pixel(target, WIDTH / 2, HEIGHT / 2).r;
    pc_set_graphics_view(g, NULL);
    CHECK(dark < lit * 0.6f);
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
    drive();
    if (failures == 0) {
        test_ground(g, target);
        test_mirror();
        test_zoom_event();
        test_picture(g, target);
        test_traffic(g, target);
        test_lights(g, target);
        test_hidden_posts();
        test_cut_pole(g, target);
        test_trees(g, target);
        test_missing_pictures(g, target);
        test_lamps(g, target);
        test_people(g, target);
        test_customer(g, target);
        test_sunk();
        test_blending(g, target);
        test_exhaust(g, target);
        test_engine_smoke(g, target);
        test_broken_down();
        test_events();
        test_car_atlas(g, target);
        test_damaged_look(g, target);
        test_mixed_cell(g, target);
        test_roof_edge(g, target);
        test_looks(640, 480, 1.0f, 1);
        test_looks(1920, 1080, 7.0f, 3);
        test_large(1920, 1080);
        test_large(3840, 2160);
        test_reload(g);
        test_wall_light(g, target);
    }
    pc_stop_stage(&stage);
    pc_unload_drive_scene(&state);
    pc_destroy_graphics(g);
    pc_destroy_image(target);

    return report();
}
