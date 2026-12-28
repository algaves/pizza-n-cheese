/* The menu's clicks, in the pixels that the window was composed for. */
#include <math.h>

#include "menu_internal.h"

static bool is_in(float x, float y, int left, int top, int width, int height)
{
    return x >= left && x < left + width && y >= top && y < top + height;
}

/* What is clicked and is not an entry: arrows, the knob and the glass. */
static void click_elsewhere(PC_DRIVE_SCENE *scene, float x, float y)
{
    PC_MENU *menu = &scene->menu;
    const _PC_ACTION volume = (_PC_ACTION)(ACT_MASTER + menu->channel);

    if (menu->window == PC_MENU_MAIN) {
        if (is_in(x, y, 335, 253, 84, 20)) {
            _pc_press_menu(scene, '\r');
        } else if (is_in(x, y, 335, 299, 84, 20)) {
            _pc_press_menu(scene, 27);
        } else if (is_in(x, y, 160, 265, 30, 45)) {
            _pc_press_menu(scene, 'a');
        } else if (is_in(x, y, 290, 265, 30, 45)) {
            _pc_press_menu(scene, 'd');
        }
    } else if (menu->window == PC_MENU_OPTIONS) {
        if (is_in(x, y, 169, 128, 93, 93)) {
            _pc_change_menu(scene, volume, x < 215.5f ? -1 : 1);
        } else if (is_in(x, y, 170, 64, 220, 41)) {
            const int value = (int)floorf((x - 179.5f) / 20.0f + 0.5f);

            _pc_change_menu(scene, volume, value - (10 - menu->quieter[menu->channel]));
        }
    } else if (menu->window == PC_MENU_CONTROLS) {
        if (is_in(x, y, _PC_ARROW_X, _PC_ARROW_UP, 20, 20)) {
            _pc_scroll_menu(menu, -1);
        } else if (is_in(x, y, _PC_ARROW_X, _PC_ARROW_DOWN, 20, 20)) {
            _pc_scroll_menu(menu, 1);
        } else {
            _pc_click_controls(menu, x, y);
        }
    }
}

void _pc_click_menu(PC_DRIVE_SCENE *scene, float x, float y)
{
    PC_MENU *menu = &scene->menu;
    const _PC_DOTS d = _pc_get_dots(menu->width, menu->height);
    const _PC_ITEM *items;
    int count, i;

    x = x / d.k - d.left;
    y = y / d.k - d.top;
    items = _pc_get_menu_items(menu->window, &count);
    for (i = 0; i < count; i++) {
        const _PC_ITEM *item = &items[i];

        if (is_in(x, y, item->left, item->top, item->width, item->height)) {
            _pc_focus_menu(menu, i);
            if (item->action >= ACT_SPEED) { /* its left key or its right */
                _pc_change_menu(scene, item->action,
                       x < item->left + item->width / 2 ? -1 : 1);
            } else {
                _pc_accept_menu(scene, item->action);
            }
            return;
        }
    }
    click_elsewhere(scene, x, y);
}
