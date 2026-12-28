/* What of the options changes: the volume's glass and knob, and the keys. */
#include "menu_internal.h"

/* The glass and the knob of the chosen volume, 0 to 10. */
static void write_volume(_PC_LINES *lines, const char *name, int value)
{
    int i;

    _pc_add_line(lines,
                 "sign 55.5 84.75 l 21 " ON_GLASS " %s\n"
                 "needle %d 66 15 38\n"
                 "sign 417 84.75 m 21 #FFB930 %d\n",
                 name, 171 + 20 * value, value);
    for (i = 0; i <= 10; i++) {
        const bool is_long = i % 5 == 0;

        _pc_add_around(lines,
                   i <= value ? (is_long ? "scale_on" : "scale_short_on")
                              : (is_long ? "scale" : "scale_short"),
                   215, 174, is_long ? 50.25 : 49.05, -135.0 + 27.0 * i, i);
    }
    _pc_add_line(lines, "knob 169 128\n");
    _pc_add_pointing(lines, 215, 174, -135.0 + 27.0 * value);
}

/* A choice of two keys; on says that the right one is chosen. */
static void write_choice(_PC_LINES *lines, const _PC_ITEM *item,
                         const char *left, const char *right, bool on,
                         bool focused)
{
    _pc_add_key(lines, item->left, item->top, 74, !on, left);
    _pc_add_key(lines, item->left + 78, item->top, 74, on, right);
    if (focused) {
        _pc_add_focus(lines, item->left + (on ? 78 : 0), item->top, 74);
    }
}

void _pc_write_options(_PC_LINES *lines, const PC_DRIVE_SCENE *scene)
{
    const PC_MENU *menu = &scene->menu;
    const _PC_ITEM *items;
    int count, i;

    items = _pc_get_menu_items(PC_MENU_OPTIONS, &count);
    _pc_add_hint(lines, 198.0, 258.8, PC_BIND_ACCELERATE, 4);
    _pc_add_hint(lines, 224.2, 258.8, PC_BIND_BRAKE, 4);
    _pc_add_hint(lines, 198.0, 285.8, PC_BIND_LEFT, 4);
    _pc_add_hint(lines, 224.2, 285.8, PC_BIND_RIGHT, 4);
    write_volume(lines, items[menu->channel].label,
                 10 - menu->quieter[menu->channel]);
    for (i = 0; i < count; i++) {
        const _PC_ITEM *item = &items[i];
        const bool focused = i == menu->focus;

        if (item->action == ACT_SPEED) {
            write_choice(lines, item, "KM/H", "MPH", scene->instrument.miles,
                         focused);
        } else if (item->action == ACT_SOUND) {
            write_choice(lines, item, "ON", "OFF", scene->muted, focused);
        } else if (item->action == ACT_SCREEN) {
            _pc_add_line(lines, "text 358.5 199.5 m " IVORY " SCREEN\n"
                                "line 283 197 39 5\nline 395 197 39 5\n");
            write_choice(lines, item, "WINDOW", "FULL", menu->fullscreen,
                         focused);
        } else {
            const bool volume = item->action >= ACT_MASTER;
            const bool lit = volume && i == menu->channel;

            if (volume) {
                _pc_add_line(lines, "%s 44 %d 11 11\n",
                             lit ? "lamp_on" : "lamp_off", item->top + 4);
            }
            _pc_add_key(lines, item->left, item->top, item->width, lit,
                    item->label);
            if (focused) {
                _pc_add_focus(lines, item->left, item->top, item->width);
                if (volume) {
                    _pc_add_line(lines, "pointer 149 %d 20 20\n", item->top);
                }
            }
        }
    }
}
