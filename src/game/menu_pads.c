/* The controls' list's gamepad column: the bound button, a stick or a trigger. */
#include "menu_internal.h"

static void add_shoulder(_PC_LINES *lines, int x, int y, const char *side)
{
    _pc_add_line(lines, "pad_shoulder %d %d 30 18\n"
                        "text %d %d.5 m " IVORY " %s\n",
                 x, y + 2, x + 15, y + 10, side);
}

static void add_stick(_PC_LINES *lines, int y, const char *side, bool pressed)
{
    _pc_add_line(lines, "pad_stick 303 %d 24 24\n"
                        "text 315 %d m " IVORY " %s\n",
                 y - 1, y + 11, side);
    if (pressed) {
        _pc_add_line(lines, "text 333 %d l " IVORY " PRESS\n", y + 11);
    }
}

static void add_button(_PC_LINES *lines, int y, const char *word)
{
    _pc_add_line(lines, "pad_button 303 %d 23 23\n"
                        "text 333 %d l " IVORY " %s\n",
                 y - 1, y + 11, word);
}

static void add_bound(_PC_LINES *lines, int binding, int y)
{
    static const int lit[4][2] = {{8, 13}, {14, 7}, {2, 7}, {8, 1}};
    const PC_PAD_BUTTON button = pc_get_pad_button((PC_BINDING)binding);

    if (button <= PC_PAD_NORTH) { /* South, East, West, North */
        _pc_add_line(lines, "pad_face 303 %d 24 24\n"
                            "pad_face_on %d %d 9 9\n",
                     y - 1, 303 + lit[button][0], y - 1 + lit[button][1]);
    } else if (button == PC_PAD_BACK) {
        add_button(lines, y, "BACK");
    } else if (button == PC_PAD_LEFT_STICK || button == PC_PAD_RIGHT_STICK) {
        add_stick(lines, y, button == PC_PAD_LEFT_STICK ? "L" : "R", true);
    } else {
        add_shoulder(lines, 303, y,
                     button == PC_PAD_LEFT_SHOULDER ? "L" : "R");
    }
    if (binding == PC_BIND_HANDBRAKE &&
        pc_is_pad_button_free(PC_PAD_RIGHT_SHOULDER)) {
        add_shoulder(lines, 335, y, "R"); /* its second button */
    }
}

void _pc_add_pad(_PC_LINES *lines, _PC_PAD pad, int binding, const char *word,
                 int y)
{
    if (pad == PAD_BOUND) {
        add_bound(lines, binding, y);
    } else if (pad == PAD_TRIGGER) {
        _pc_add_line(lines, "pad_trigger 305 %d 21 23\n"
                            "text 315 %d.5 m " IVORY " %s\n",
                     y, y + 10, word);
    } else if (pad == PAD_STICK) {
        add_stick(lines, y, word, false);
    } else if (pad == PAD_BUTTON) {
        add_button(lines, y, "START");
    }
}
