/*
 * The instrument's pictures (DESIGN.md, "Instrument"), made again to the
 * window's size when that changes.
 */
#include <math.h>

#include "drive_scene_internal.h"

/* Which version a picture is for. */
typedef enum VERSION { BOTH, TACHOMETER, MAP } VERSION;

/* Each one's size on the 640 x 480 screen. */
static const struct {
    const char *path;
    float width, height;
    bool exact;  /* copied 1 to 1, so made to the very pixel */
    bool opaque;
    VERSION version;
} pictures[PC_HUDS] = {
    {"hud/zones.png", 42, 26, false, true, BOTH},
    {"hud/shutter.png", 20, 10, true, true, BOTH},
    {"hud/needle.png", 8, 30, false, false, BOTH},
    {"hud/mph.png", 168, 170, true, false, BOTH},
    {"hud/dial_frame.png", 168, 170, true, false, TACHOMETER},
    {"hud/dial_pointer.png", 10, 28, false, false, TACHOMETER},
    {"hud/dial_tach.png", 10, 54, false, false, TACHOMETER},
    {"hud/sign_sail.png", 64, 80, true, false, TACHOMETER},
    {"hud/sign_sail_off.png", 64, 80, true, false, TACHOMETER},
    {"hud/sign_bulb.png", 8, 8, true, false, TACHOMETER},
    {"hud/sign_cook.png", 64, 80, true, false, TACHOMETER},
    {"hud/sign_cook_off.png", 64, 80, true, false, TACHOMETER},
    {"hud/frame.png", 168, 170, true, false, MAP},
    {"hud/north.png", 14, 14, true, false, MAP},
    {"icons/map_wrench.png", 15, 15, true, false, MAP},
    {"icons/map_fuel.png", 15, 15, true, false, MAP},
    {"hud/player.png", 14, 18, false, false, MAP},
    {"hud/pointer.png", 10, 18, false, false, MAP},
    {"hud/digits.png", 68, 10, true, true, BOTH},
    {"hud/digits.png", 68, 10, true, true, BOTH}, /* made red */
};

static bool is_shown(const PC_INSTRUMENT *in, int i)
{
    return pictures[i].version == BOTH ||
           pictures[i].version == (in->with_map ? MAP : TACHOMETER);
}

static void drop_pictures(PC_INSTRUMENT *in)
{
    int i;

    for (i = 0; i < PC_HUDS; i++) {
        pc_destroy_texture(in->pictures[i]);
        in->pictures[i] = NULL;
    }
    in->scale = 0.0f;
}

static void drop_sources(PC_INSTRUMENT *in)
{
    int i;

    for (i = 0; i < PC_HUDS; i++) {
        pc_destroy_image(in->sources[i]);
        in->sources[i] = NULL;
    }
}

void _pc_fit_instrument(PC_DRIVE_SCENE *scene, PC_GRAPHICS *g)
{
    PC_INSTRUMENT *in = &scene->instrument;
    int width, height, i;
    float scale;

    pc_get_graphics_size(g, &width, &height);
    scale = fminf(width / 640.0f, height / 480.0f);
    if (in->sources[0] == NULL || scale <= 0.0f || scale == in->scale) {
        return;
    }
    drop_pictures(in);
    for (i = 0; i < PC_HUDS; i++) {
        if (!is_shown(in, i)) {
            continue;
        }
        const int w = (int)fmaxf(roundf(pictures[i].width * scale), 1.0f);
        const int h = (int)fmaxf(roundf(pictures[i].height * scale), 1.0f);
        PC_IMAGE *image =
            pictures[i].exact
                ? pc_create_resized_image(in->sources[i], w, h)
                : pc_create_reduced_image(in->sources[i], w);

        in->pictures[i] = pictures[i].opaque
                              ? pc_create_opaque_texture(g, image)
                              : pc_create_texture(g, image);
        pc_destroy_image(image);
        if (in->pictures[i] == NULL) {
            /* Not tried again until the size changes. */
            drop_pictures(in);
            break;
        }
    }
    in->scale = scale;
}

/* The figures are the light pixels of their dark drums. */
static void redden(PC_IMAGE *image)
{
    int x, y;

    for (y = 0; y < pc_get_image_height(image); y++) {
        for (x = 0; x < pc_get_image_width(image); x++) {
            PC_COLOR c = pc_get_image_pixel(image, x, y);

            if (c.r > 90) {
                c.g = (uint8_t)(c.g / 5);
                c.b = (uint8_t)(c.b / 6);
                pc_put_image_pixel(image, x, y, c);
            }
        }
    }
}

bool _pc_load_instrument(PC_DRIVE_SCENE *scene, PC_GRAPHICS *g)
{
    PC_INSTRUMENT *in = &scene->instrument;
    bool broken = false;
    int i;

    for (i = 0; i < PC_HUDS; i++) {
        if (!is_shown(in, i)) {
            continue;
        }
        in->sources[i] = _pc_load_optional_file(pictures[i].path, &broken);
        if (in->sources[i] == NULL) {
            drop_sources(in);
            return !broken;
        }
    }
    redden(in->sources[PC_HUD_DIGITS_RED]);
    if (in->with_map && !_pc_load_minimap(scene, g)) {
        return false;
    }
    _pc_fit_instrument(scene, g);

    return in->scale > 0.0f;
}

void _pc_unload_instrument(PC_DRIVE_SCENE *scene)
{
    PC_INSTRUMENT *in = &scene->instrument;

    drop_pictures(in);
    drop_sources(in);
    pc_destroy_texture(in->map);
    in->map = NULL;
}
