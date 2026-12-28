/*
 * The menu's picture, composed again only when what it shows changes, and the
 * pieces that it loads.
 */
#include <stdio.h>

#include "menu_internal.h"

/* Those that the menu's lines may name, and their place in PC_MENU.pieces. */
static const char *const names[] = {
    "shadow",    "window",     "glow",      "bulb_on",    "tin",
    "brushed",   "rivet",      "plate",     "well",       "glass",
    "bar",       "knob",       "dimple",    "mark",       "scale",
    "scale_on",  "scale_short", "scale_short_on",         "arrow_left_ivory",
    "arrow_right_ivory",       "arrow_up",  "arrow_down", "screw",
    "key",       "key_lit",    "focus",     "pointer",    "needle",
    "tag",       "tick",       "tick_short", "readout",   "line",
    "cap",       "lamp_on",    "lamp_off",  "groove_v",   "thumb",
    "row",       "pad_trigger", "pad_stick", "pad_face",  "pad_face_on",
    "pad_shoulder",            "pad_button"};

PC_IMAGE *_pc_get_menu_piece(PC_MENU *menu, const char *name)
{
    const int count = (int)(sizeof(names) / sizeof(names[0]));
    char file[64], path[1024];
    int i = 0;

    while (i < count && strcmp(names[i], name) != 0) {
        i++;
    }
    if (i == count || i >= PC_MENU_PIECES) {
        return NULL;
    }
    snprintf(file, sizeof(file), "ui/%s.png", name);
    if (menu->pieces[i] == NULL &&
        pc_get_asset_path(path, sizeof(path), file)) {
        menu->pieces[i] = pc_load_image(path);
    }
    return menu->pieces[i];
}

void _pc_draw_menu(PC_GRAPHICS *g, PC_DRIVE_SCENE *scene)
{
    PC_MENU *menu = &scene->menu;
    const bool fullscreen = pc_is_graphics_fullscreen(g); /* F11 too */
    const unsigned revision = pc_get_bindings_revision();
    int width, height;

    pc_get_graphics_size(g, &width, &height);
    if (menu->picture == NULL || menu->stale || width != menu->width ||
        height != menu->height || fullscreen != menu->fullscreen || revision != menu->revision) {
        PC_IMAGE *image;

        menu->width = width;
        menu->height = height;
        menu->fullscreen = fullscreen;
        menu->revision = revision;
        menu->stale = false;
        image = _pc_compose_menu(scene, width, height);
        pc_destroy_texture(menu->picture);
        menu->picture = pc_create_texture(g, image);
        pc_destroy_image(image);
    }
    pc_set_graphics_view(g, NULL);
    if (menu->picture != NULL) {
        pc_copy_texture_part(g, menu->picture, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f,
                             0.0f, (float)width, (float)height);
    }
}

void _pc_unload_menu(PC_DRIVE_SCENE *scene)
{
    PC_MENU *menu = &scene->menu;
    int i;

    for (i = 0; i < PC_MENU_PIECES; i++) {
        pc_destroy_image(menu->pieces[i]);
        menu->pieces[i] = NULL;
    }
    for (i = 0; i < PC_MENU_LETTERS; i++) {
        pc_destroy_letters(menu->letters[i].letters);
        menu->letters[i].letters = NULL;
    }
    pc_destroy_image(menu->logo);
    pc_destroy_image(menu->mark);
    pc_destroy_texture(menu->picture);
    menu->logo = NULL;
    menu->mark = NULL;
    menu->picture = NULL;
}
