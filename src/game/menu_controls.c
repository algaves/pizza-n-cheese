/*
 * The controls' list: each action's key and gamepad button (pc/bindings.h),
 * and the sticks and triggers, which are fixed. menu_rows.c moves in it.
 */
#include <stdio.h>

#include "menu_internal.h"

#define FIXED PC_BINDING_COUNT /* no binding: its key is written */

typedef struct _PC_ROW {
    const char *action;
    int binding, second; /* PC_BINDING; second may be FIXED */
    _PC_PAD pad;
    const char *word; /* of the fixed pad, or of a fixed key */
} _PC_ROW;

static const _PC_ROW rows[_PC_CONTROL_ROWS] = {
    {"ACCELERATE", PC_BIND_ACCELERATE, FIXED, PAD_TRIGGER, "R"},
    {"BRAKE, BACK", PC_BIND_BRAKE, FIXED, PAD_TRIGGER, "L"},
    {"STEER", PC_BIND_LEFT, PC_BIND_RIGHT, PAD_STICK, "L"},
    {"HANDBRAKE", PC_BIND_HANDBRAKE, FIXED, PAD_BOUND, NULL},
    {"HORN", PC_BIND_HORN, FIXED, PAD_BOUND, NULL},
    {"ZOOM", PC_BIND_ZOOM_OUT, PC_BIND_ZOOM_IN, PAD_STICK, "R"},
    {"VAN, BOAT", PC_BIND_SEAT, FIXED, PAD_BOUND, NULL},
    {"RUN ON FOOT", PC_BIND_RUN, FIXED, PAD_BOUND, NULL},
    {"REPAIR", PC_BIND_REPAIR, FIXED, PAD_BOUND, NULL},
    {"SOUND ON, OFF", PC_BIND_SOUND, FIXED, PAD_BOUND, NULL},
    {"SAIL", PC_BIND_SAIL, FIXED, PAD_BOUND, NULL},
    {"KM/H, MPH", PC_BIND_UNITS, FIXED, PAD_BOUND, NULL},
    {"PAUSE", FIXED, FIXED, PAD_BUTTON, "ESC"},
    {"FULL SCREEN", FIXED, FIXED, PAD_NONE, "F11"},
};

static const int tops[_PC_CONTROL_SHOWN] = {87, 112, 136, 161, 186, 211, 235};

int _pc_get_row_binding(int row, int side)
{
    const int binding = side != 0 ? rows[row].second : rows[row].binding;

    return binding == FIXED ? -1 : binding;
}

int _pc_get_row_top(int shown)
{
    return tops[shown];
}

/* The cap's name and width; two on a row share its room. */
static int get_cap(const _PC_ROW *row, int side, char *name, size_t size)
{
    const int binding = side != 0 ? row->second : row->binding;
    size_t length;

    if (binding == FIXED) {
        snprintf(name, size, "%s", row->word);
    } else {
        pc_get_key_name((PC_BINDING)binding, name,
                        row->second != FIXED ? 6 : 11);
    }
    length = strlen(name);
    return length <= 1 ? 21 : length <= 3 ? 30 : 11 * (int)length - 1;
}

/* Where the row's second cap begins. */
int _pc_get_second_cap(int row)
{
    char name[12];

    return 188 + get_cap(&rows[row], 0, name, sizeof(name)) + 4;
}

static void add_cap(_PC_LINES *lines, const _PC_ROW *row, int side, int left,
                    int top, bool focused)
{
    char name[12];
    const int width = get_cap(row, side, name, sizeof(name));
    const int binding = side != 0 ? row->second : row->binding;
    const bool waits =
        binding != FIXED && binding == pc_get_awaited_binding();

    _pc_add_line(lines, "%s %d %d %d 20\ntext %.1f %.1f m %s %s\n",
                 waits ? "key_lit" : "cap", left, top, width,
                 left + width / 2.0, top + 9.25, waits ? ON_LIT : IVORY,
                 waits ? "..." : name);
    if (focused) {
        _pc_add_focus(lines, left, top, width);
    }
}

/* The foot: what moves, or what a press will do now. */
static void write_foot(_PC_LINES *lines)
{
    const int awaited = pc_get_awaited_binding();

    if (awaited >= 0) {
        _pc_add_line(lines, "text 188 284.2 l #FFB930 PRESS A KEY%s\n",
                     pc_get_pad_button((PC_BINDING)awaited) != PC_PAD_NONE
                         ? " OR BUTTON"
                         : ", OR ESC");
        return;
    }
    _pc_add_line(lines, "cap 195 274 30 20\ncap 228 274 30 20\n"
                        "text 265 284.2 l " IVORY " MOVE\n");
    _pc_add_hint(lines, 210.0, 283.5, PC_BIND_ACCELERATE, 4);
    _pc_add_hint(lines, 243.0, 283.5, PC_BIND_BRAKE, 4);
}

void _pc_write_controls(_PC_LINES *lines, const PC_MENU *menu)
{
    const int last = _PC_CONTROL_ROWS - _PC_CONTROL_SHOWN;
    const int thumb = 125 * _PC_CONTROL_SHOWN / _PC_CONTROL_ROWS;
    int i;

    _pc_add_line(lines, "thumb 423 %d 8 %d\n",
                 110 + (125 - thumb) * menu->scroll / last, thumb);
    for (i = 0; i < _PC_CONTROL_SHOWN; i++) {
        const _PC_ROW *row = &rows[menu->scroll + i];
        const bool focused = menu->scroll + i == menu->row;
        const int y = tops[i];

        _pc_add_line(lines, "%s 50 %d 357 23\ntext 60 %d l " IVORY " %s\n",
                     focused ? "tag" : "row", y, y + 11, row->action);
        add_cap(lines, row, 0, 188, y + 1,
                focused && row->binding != FIXED && menu->side == 0);
        if (row->second != FIXED) {
            add_cap(lines, row, 1, _pc_get_second_cap(menu->scroll + i),
                    y + 1, focused && menu->side == 1);
        }
        _pc_add_pad(lines, row->pad, row->binding, row->word, y);
    }
    write_foot(lines);
}
