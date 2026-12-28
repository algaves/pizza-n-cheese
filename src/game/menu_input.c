/*
 * The menu's keys, clicks and wheel. Every device comes as these (see
 * app_events.c): w, a, s and d move and change, Enter accepts, Esc or
 * Backspace go back, p is the gamepad's Start.
 */
#include "menu_internal.h"

/* Opens from nothing forget what was open before. */
static void close_menu(PC_MENU *menu)
{
    menu->window = PC_MENU_NONE;
    menu->depth = 0;
}

void _pc_open_menu(PC_MENU *menu, PC_MENU_WINDOW window)
{
    if (menu->depth < 4) {
        menu->openers[menu->depth] = menu->window;
        menu->focused[menu->depth++] = menu->focus;
    }
    menu->window = window;
    menu->focus = window == PC_MENU_QUIT ? 1 : 0; /* NO */
    menu->scroll = 0;
    menu->row = 0;
    menu->side = 0;
    menu->stale = true;
}

/* Back to the opener, at the entry it was on. */
static void pop(PC_MENU *menu)
{
    if (menu->depth == 0) {
        close_menu(menu);
        return;
    }
    menu->window = menu->openers[--menu->depth];
    menu->focus = menu->focused[menu->depth];
}

static void go_back(PC_MENU *menu)
{
    if (menu->window != PC_MENU_MAIN) {
        pop(menu);
        return;
    }
#ifndef __EMSCRIPTEN__
    _pc_open_menu(menu, PC_MENU_QUIT);
#endif
}

/* A volume or a choice of two, down or left, or up or right. */
void _pc_change_menu(PC_DRIVE_SCENE *scene, _PC_ACTION action, int way)
{
    PC_MENU *menu = &scene->menu;

    if (action >= ACT_MASTER && action <= ACT_EFFECTS) {
        int *quieter = &menu->quieter[action - ACT_MASTER];

        *quieter -= way;
        *quieter = *quieter < 0 ? 0 : *quieter > 10 ? 10 : *quieter;
    } else if (action == ACT_SPEED) {
        scene->instrument.miles = way > 0;
    } else if (action == ACT_SOUND) {
        scene->muted = way > 0;
        pc_set_audio_muted(scene->audio, scene->muted);
    } else if (action == ACT_SCREEN) {
        pc_set_graphics_fullscreen(scene->ground.graphics, way > 0);
    }
}

void _pc_accept_menu(PC_DRIVE_SCENE *scene, _PC_ACTION action)
{
    PC_MENU *menu = &scene->menu;

    switch (action) {
    case ACT_PLAY: /* to the courier's window, if none was chosen */
    case ACT_RESUME:
        close_menu(menu);
        break;
    case ACT_OPTIONS:
        _pc_open_menu(menu, PC_MENU_OPTIONS);
        break;
    case ACT_CONTROLS:
        _pc_open_menu(menu, PC_MENU_CONTROLS);
        break;
    case ACT_QUIT:
        _pc_open_menu(menu, PC_MENU_QUIT);
        break;
    case ACT_MAIN_MENU: /* the game stays as it is, for PLAY */
        close_menu(menu);
        _pc_open_menu(menu, PC_MENU_MAIN);
        break;
    case ACT_YES:
        menu->quit_asked = true;
        break;
    case ACT_NO:
    case ACT_BACK:
        pop(menu);
        break;
    case ACT_DEFAULT:
        pc_reset_bindings();
        break;
    case ACT_SPEED:
        _pc_change_menu(scene, action, scene->instrument.miles ? -1 : 1);
        break;
    case ACT_SOUND:
        _pc_change_menu(scene, action, scene->muted ? -1 : 1);
        break;
    case ACT_SCREEN:
        _pc_change_menu(scene, action,
               pc_is_graphics_fullscreen(scene->ground.graphics) ? -1 : 1);
        break;
    default:
        break;
    }
}

void _pc_focus_menu(PC_MENU *menu, int focus)
{
    const _PC_ITEM *items;
    int count;

    items = _pc_get_menu_items(menu->window, &count);
    menu->focus = (focus + count) % count;
    if (menu->window == PC_MENU_CONTROLS) {
        menu->row = _PC_CONTROL_ROWS; /* its entries are the foot's */
    }
    if (items[menu->focus].action >= ACT_MASTER &&
        items[menu->focus].action <= ACT_EFFECTS) {
        menu->channel = items[menu->focus].action - ACT_MASTER;
    }
}

void _pc_scroll_menu(PC_MENU *menu, int by)
{
    const int last = _PC_CONTROL_ROWS - _PC_CONTROL_SHOWN;

    menu->scroll += by;
    menu->scroll = menu->scroll < 0      ? 0
                   : menu->scroll > last ? last
                                         : menu->scroll;
}

void _pc_press_menu(PC_DRIVE_SCENE *scene, int key)
{
    PC_MENU *menu = &scene->menu;
    const _PC_ITEM *items;
    int count, way;

    if (pc_get_awaited_binding() >= 0) {
        return; /* the next press is the binding's, not the window's */
    }
    items = _pc_get_menu_items(menu->window, &count);
    way = key == 'a' || key == 'w' ? -1 : key == 'd' || key == 's' ? 1 : 0;
    if (key == 27 || key == '\b') {
        go_back(menu);
    } else if (key == 'p' && menu->window == PC_MENU_PAUSE) {
        close_menu(menu);
    } else if (menu->window == PC_MENU_CONTROLS) {
        _pc_press_controls(scene, key);
    } else if (key == '\r' || (key == 'p' && menu->window == PC_MENU_MAIN)) {
        _pc_accept_menu(scene, items[menu->focus].action);
    } else if (way == 0) {
        return;
    } else if (menu->window == PC_MENU_OPTIONS && (key == 'a' || key == 'd')) {
        _pc_change_menu(scene, items[menu->focus].action, way);
    } else {
        _pc_focus_menu(menu, menu->focus + way);
    }
}

void _pc_handle_menu(PC_DRIVE_SCENE *scene, const PC_EVENT *event)
{
    if (event->type == PC_EVENT_KEY_DOWN) {
        _pc_press_menu(scene, event->code);
    } else if (event->type == PC_EVENT_CLICK && scene->menu.width > 0) {
        _pc_click_menu(scene, (float)event->code, event->value);
    } else if (event->type == PC_EVENT_ZOOM &&
               scene->menu.window == PC_MENU_CONTROLS) {
        _pc_scroll_menu(&scene->menu, event->value > 0.0f ? -1 : 1);
    }
}
