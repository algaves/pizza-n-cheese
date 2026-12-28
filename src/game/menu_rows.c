/*
 * Moving in the controls' list: up and down by rows, the last one the foot's
 * BACK and DEFAULT; left and right between a row's two keys.
 */
#include "menu_internal.h"

static void show_row(PC_MENU *menu)
{
    if (menu->row >= _PC_CONTROL_ROWS) {
        return;
    }
    if (menu->row < menu->scroll) {
        menu->scroll = menu->row;
    } else if (menu->row >= menu->scroll + _PC_CONTROL_SHOWN) {
        menu->scroll = menu->row - _PC_CONTROL_SHOWN + 1;
    }
}

static void await_row(const PC_MENU *menu)
{
    const int binding = _pc_get_row_binding(menu->row, menu->side);

    if (binding >= 0) {
        pc_await_binding((PC_BINDING)binding);
    }
}

void _pc_press_controls(PC_DRIVE_SCENE *scene, int key)
{
    PC_MENU *menu = &scene->menu;
    const bool foot = menu->row == _PC_CONTROL_ROWS;
    const _PC_ITEM *items;
    int count;

    items = _pc_get_menu_items(PC_MENU_CONTROLS, &count);
    if (key == 'w' || key == 's') {
        menu->row = (menu->row + (key == 'w' ? _PC_CONTROL_ROWS : 1)) %
                    (_PC_CONTROL_ROWS + 1);
        menu->side = 0;
        show_row(menu);
    } else if (key == 'a' || key == 'd') {
        if (foot) {
            menu->focus = (menu->focus + 1) % count;
        } else {
            menu->side = key == 'd' && _pc_get_row_binding(menu->row, 1) >= 0;
        }
    } else if (key == '\r' && foot) {
        _pc_accept_menu(scene, items[menu->focus].action);
    } else if (key == '\r') {
        show_row(menu);
        await_row(menu);
    }
}

/* A row asks for the key or button of what is under the pointer. */
void _pc_click_controls(PC_MENU *menu, float x, float y)
{
    int i;

    for (i = 0; i < _PC_CONTROL_SHOWN; i++) {
        const int top = _pc_get_row_top(i);

        if (x >= 50 && x < 407 && y >= top && y < top + 23) {
            menu->row = menu->scroll + i;
            menu->side = _pc_get_row_binding(menu->row, 1) >= 0 && x < 303 &&
                         x >= _pc_get_second_cap(menu->row);
            await_row(menu);
        }
    }
}
