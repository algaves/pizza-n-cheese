/*
 * The controls' list: what each action is on the keyboard (keyboard.c,
 * app_events.c) and on the gamepad (gamepad.c, app_events.c).
 */
#include "menu_internal.h"

typedef enum _PC_PAD {
    PAD_NONE,
    PAD_TRIGGER,  /* the word is its side */
    PAD_STICK,    /* the word is its side, then "PRESS" if it is pressed */
    PAD_SOUTH,    /* face buttons, by their place */
    PAD_EAST,
    PAD_WEST,
    PAD_NORTH,
    PAD_SHOULDER, /* the word is its side */
    PAD_BUTTON    /* the word is its name */
} _PC_PAD;

typedef struct _PC_ROW {
    const char *action, *key, *second; /* second may be NULL */
    int width;                         /* of the first key's cap */
    _PC_PAD pad;
    const char *word;
    bool pressed;
} _PC_ROW;

static const _PC_ROW rows[_PC_CONTROL_ROWS] = {
    {"ACCELERATE", "W", NULL, 21, PAD_TRIGGER, "R", false},
    {"BRAKE, BACK", "S", NULL, 21, PAD_TRIGGER, "L", false},
    {"STEER", "A", "D", 21, PAD_STICK, "L", false},
    {"HANDBRAKE", "SPACE", NULL, 54, PAD_SOUTH, "R", false},
    {"HORN", "H", NULL, 21, PAD_STICK, "L", true},
    {"ZOOM", "Q", "E", 21, PAD_STICK, "R", false},
    {"VAN, BOAT", "F", NULL, 21, PAD_NORTH, NULL, false},
    {"RUN ON FOOT", "SHIFT", NULL, 54, PAD_EAST, NULL, false},
    {"REPAIR", "R", NULL, 21, PAD_WEST, NULL, false},
    {"SOUND ON, OFF", "M", NULL, 21, PAD_BUTTON, "BACK", false},
    {"SAIL", "B", NULL, 21, PAD_SHOULDER, "L", false},
    {"KM/H, MPH", "U", NULL, 21, PAD_STICK, "R", true},
    {"PAUSE", "ESC", NULL, 30, PAD_BUTTON, "START", false},
    {"FULL SCREEN", "F11", NULL, 30, PAD_NONE, NULL, false},
};

static void add_cap(_PC_LINES *lines, int left, int top, int width,
                    const char *key)
{
    _pc_add_line(lines, "cap %d %d %d 20\ntext %.1f %.1f m #FFF4DC %s\n",
                 left, top, width, left + width / 2.0, top + 9.25, key);
}

static void add_pad(_PC_LINES *lines, const _PC_ROW *row, int y)
{
    static const int lit[4][2] = {{8, 13}, {14, 7}, {2, 7}, {8, 1}};

    if (row->pad == PAD_TRIGGER) {
        _pc_add_line(lines, "pad_trigger 305 %d 21 23\n"
                            "text 315 %d.5 m #FFF4DC %s\n",
                     y, y + 10, row->word);
    } else if (row->pad == PAD_STICK) {
        _pc_add_line(lines, "pad_stick 303 %d 24 24\n"
                            "text 315 %d m #FFF4DC %s\n",
                     y - 1, y + 11, row->word);
        if (row->pressed) {
            _pc_add_line(lines, "text 333 %d l #FFF4DC PRESS\n", y + 11);
        }
    } else if (row->pad == PAD_SHOULDER) {
        _pc_add_line(lines, "pad_shoulder 303 %d 30 18\n"
                            "text 318 %d.5 m #FFF4DC %s\n",
                     y + 2, y + 10, row->word);
    } else if (row->pad == PAD_BUTTON) {
        _pc_add_line(lines, "pad_button 303 %d 23 23\n"
                            "text 333 %d l #FFF4DC %s\n",
                     y - 1, y + 11, row->word);
    } else if (row->pad != PAD_NONE) {
        _pc_add_line(lines, "pad_face 303 %d 24 24\n"
                            "pad_face_on %d %d 9 9\n",
                     y - 1, 303 + lit[row->pad - PAD_SOUTH][0],
                     y - 1 + lit[row->pad - PAD_SOUTH][1]);
        if (row->word != NULL) { /* the handbrake's shoulder button too */
            _pc_add_line(lines, "pad_shoulder 335 %d 30 18\n"
                                "text 350 %d.5 m #FFF4DC %s\n",
                         y + 2, y + 10, row->word);
        }
    }
}

void _pc_write_controls(_PC_LINES *lines, int scroll)
{
    static const int tops[_PC_CONTROL_SHOWN] = {87, 112, 136, 161,
                                                186, 211, 235};
    const int last = _PC_CONTROL_ROWS - _PC_CONTROL_SHOWN;
    const int thumb = 125 * _PC_CONTROL_SHOWN / _PC_CONTROL_ROWS;
    int i;

    _pc_add_line(lines, "thumb 423 %d 8 %d\n",
                 110 + (125 - thumb) * scroll / last, thumb);
    for (i = 0; i < _PC_CONTROL_SHOWN; i++) {
        const _PC_ROW *row = &rows[scroll + i];
        const int y = tops[i];

        _pc_add_line(lines, "row 50 %d 357 23\ntext 60 %d l #FFF4DC %s\n", y,
                     y + 11, row->action);
        add_cap(lines, 188, y + 1, row->width, row->key);
        if (row->second != NULL) {
            add_cap(lines, 213, y + 1, 21, row->second);
        }
        add_pad(lines, row, y);
    }
}
