/*
 * What of the menu's windows changes: the focus, the values and the keys, as
 * the same lines as menu_layouts.c.
 */
#include <math.h>
#include <stdarg.h>
#include <stdio.h>

#include "menu_internal.h"

void _pc_add_line(_PC_LINES *lines, const char *format, ...)
{
    const size_t room = sizeof(lines->text) - lines->length;
    va_list arguments;
    int written;

    va_start(arguments, format);
    written = vsnprintf(lines->text + lines->length, room, format, arguments);
    va_end(arguments);
    if (written >= 0 && (size_t)written < room) {
        lines->length += (size_t)written;
    } else {
        lines->text[lines->length] = '\0';
    }
}

void _pc_add_key(_PC_LINES *lines, int left, int top, int width,
                    bool lit, const char *label)
{
    _pc_add_line(lines, "%s %d %d %d 20\ntext %.1f %.1f m %s %s\n",
                 lit ? "key_lit" : "key", left, top, width,
                 left + width / 2.0, top + (lit ? 9.8 : 9.4),
                 lit ? ON_LIT : ON_CREAM, label);
}

void _pc_add_focus(_PC_LINES *lines, int left, int top, int width)
{
    _pc_add_line(lines, "focus %d %d %d 20\n", left, top, width);
}

/* A piece by its middle, d dots from (x, y) at the angle a, in degrees. */
void _pc_add_around(_PC_LINES *lines, const char *piece, int x, int y,
                       double d, double a, int frame)
{
    const double radians = a * 3.14159265358979 / 180.0;

    _pc_add_line(lines, "about %s %d %d %d\n", piece,
                 x + (int)floor(d * sin(radians) + 0.5),
                 y + (int)floor(-d * cos(radians) + 0.5), frame);
}

/* The knob's dimple and red mark, its middle at (x, y). */
void _pc_add_pointing(_PC_LINES *lines, int x, int y, double angle)
{
    _pc_add_around(lines, "dimple", x, y, 24.0, angle, 0);
    _pc_add_around(lines, "mark", x, y, 38.25, angle,
               (int)floor((angle + 135.0) / 13.5 + 0.5));
}

static void write_main(_PC_LINES *lines, int focus)
{
    const _PC_ITEM *items;
    int count, i;

    items = _pc_get_menu_items(PC_MENU_MAIN, &count);
    for (i = 0; i < count; i++) {
        const int left = items[i].left;

        if (i == focus) {
            _pc_add_line(lines, "needle %d 159 15 62\ntag %d 169 90 29\n",
                         left + 37, left);
        }
        _pc_add_line(lines, "text %d.5 183.8 m %s %s\n", left + 44,
                     i == focus ? "#FFFFFF" : ON_GLASS, items[i].label);
    }
    _pc_add_pointing(lines, 240, 280, -90.0 + 60.0 * focus);
}

void _pc_write_menu(_PC_LINES *lines, const PC_DRIVE_SCENE *scene,
                    PC_MENU_WINDOW window)
{
    const _PC_ITEM *items;
    int count, i, focus;

    items = _pc_get_menu_items(window, &count);
    /* Under the pop-up, the main menu stays on the entry that asked. */
    focus = window == scene->menu.window
                ? scene->menu.focus
                : scene->menu.focused[scene->menu.depth - 1];
    if (window == PC_MENU_MAIN) {
        write_main(lines, focus);
    } else if (window == PC_MENU_OPTIONS) {
        _pc_write_options(lines, scene);
    } else {
        if (window == PC_MENU_CONTROLS) {
            _pc_write_controls(lines, scene->menu.scroll);
        }
        for (i = 0; i < count; i++) {
            _pc_add_key(lines, items[i].left, items[i].top, items[i].width, false,
                    items[i].label);
        }
        _pc_add_focus(lines, items[focus].left, items[focus].top,
                  items[focus].width);
    }
}
