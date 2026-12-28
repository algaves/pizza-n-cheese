/* The pictures and fonts of the round's marks, guide and counts. */
#include <string.h>

#include "pc/system.h"

#include "draw_prop_internal.h"

bool _pc_load_delivery(PC_DRIVE_SCENE *scene, PC_GRAPHICS *g)
{
    static const PC_COLOR ink = {255, 255, 255, 255};
    static const PC_COLOR shadow = {0, 0, 0, 255};
    static const char *const marks[PC_STOP_MARKS] = {
        "icons/mark_base.png", "icons/mark_door.png", "icons/mark_beach.png",
        "icons/mark_park.png"};
    char path[1024];
    bool broken = false;
    int i;

    /* A pizzeria has no circle. */
    for (i = PC_STOP_MARK_DOOR; i < PC_STOP_MARKS; i++) {
        scene->mark_art[i] = _pc_load_picture(g, marks[i], 2, 1.0f, &broken);
    }
    /* The CPU renderer tints slowly: it fades by a second picture. */
    if (strcmp(pc_get_graphics_name(g), "software") == 0) {
        for (i = PC_STOP_MARK_DOOR; i < PC_STOP_MARKS; i++) {
            scene->mark_faded_art[i] =
                _pc_load_picture(g, marks[i], 2, 0.5f, &broken);
        }
    }
    scene->arrow_art = _pc_load_picture(g, "hud/arrow.png", 1, 1.0f, &broken);
    scene->symbol_art[PC_STOP_MARK_BASE] =
        _pc_load_picture(g, "hud/arrow_base.png", 2, 1.0f, &broken);
    scene->symbol_art[PC_STOP_MARK_DOOR] =
        _pc_load_picture(g, "hud/arrow_door.png", 2, 1.0f, &broken);
    scene->symbol_art[PC_STOP_MARK_BEACH] =
        _pc_load_picture(g, "hud/arrow_beach.png", 2, 1.0f, &broken);
    scene->symbol_art[PC_STOP_MARK_PARK] =
        _pc_load_picture(g, "hud/arrow_park.png", 2, 1.0f, &broken);
    scene->flight_art =
        _pc_load_picture(g, "effects/pizza_flight.png", 1, 1.0f, &broken);
    if (scene->flight_art == NULL) {
        scene->toss_art =
            _pc_load_picture(g, "effects/pizza_toss.png", 2, 1.0f, &broken);
    }
    scene->count_art[0] =
        _pc_load_picture(g, "hud/count_pizza.png", 2, 1.0f, &broken);
    scene->count_art[1] =
        _pc_load_picture(g, "hud/count_money.png", 2, 1.0f, &broken);
    if (pc_get_asset_path(path, sizeof(path), "fonts/tactical_18")) {
        scene->fonts[0] = pc_load_font(g, path, ink);
        scene->fonts[1] = pc_load_font(g, path, shadow);
    }
    return !broken;
}

void _pc_unload_delivery(PC_DRIVE_SCENE *scene)
{
    int i;

    for (i = 0; i < PC_STOP_MARKS; i++) {
        pc_destroy_texture(scene->mark_art[i]);
        scene->mark_art[i] = NULL;
        pc_destroy_texture(scene->mark_faded_art[i]);
        scene->mark_faded_art[i] = NULL;
    }
    pc_destroy_texture(scene->flight_art);
    scene->flight_art = NULL;
    pc_destroy_texture(scene->toss_art);
    scene->toss_art = NULL;
    pc_destroy_texture(scene->arrow_art);
    scene->arrow_art = NULL;
    for (i = 0; i < PC_STOP_MARKS; i++) {
        pc_destroy_texture(scene->symbol_art[i]);
        scene->symbol_art[i] = NULL;
    }
    for (i = 0; i < 2; i++) {
        pc_destroy_texture(scene->count_art[i]);
        scene->count_art[i] = NULL;
    }
    for (i = 0; i < 2; i++) {
        pc_destroy_font(scene->fonts[i]);
        scene->fonts[i] = NULL;
    }
}
