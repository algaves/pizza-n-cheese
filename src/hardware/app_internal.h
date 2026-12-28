#ifndef _PC_APP_INTERNAL_H
#define _PC_APP_INTERNAL_H

/*
 * Shared by the files that make up the program. No SDL, so the parsing is
 * testable.
 */

#include <stdbool.h>

#include "pc/app.h"
#include "pc/audio.h"
#include "pc/font.h"
#include "pc/timestep.h"
#include "pc/window.h"

/* app_counter.c: what it has summed since "since", and the last averages. */
struct _PC_COUNTER {
    double since, work; /* seconds */
    int frames;
    double fps, ms; /* 0 until the first period ends */
};

/* Static, so SDL_AppQuit finds zeros for whatever never started. */
struct _PC_PROGRAM {
    PC_APP app;
    PC_WINDOW *window;
    PC_GRAPHICS *graphics;
    PC_AUDIO *audio;
    PC_STAGE stage;
    PC_TIMESTEP timestep;
    double last_time;
    struct _PC_COUNTER counter;
    bool input_installed, load_called, stage_started;
};

extern struct _PC_PROGRAM _pc_program; /* app.c */

/*
 * app_arguments.c: applies [fps], [--renderer=cpu|gpu] and
 * [--fullscreen] to the app. An fps
 * outside 10..1000, or not a number, gives 60. Prints the usage and returns
 * false on an unknown --option.
 */
bool _pc_parse_arguments(PC_APP *app, int argc, char **argv);

/* app_counter.c: draw the numbers, then count the frame from start to end. */
void _pc_draw_counter(PC_GRAPHICS *g);
void _pc_unload_counter(void); /* before the graphics go, or are reset */
void _pc_count_frame(double start, double end);

/*
 * app_buttons.c: a button of SDL_GamepadButton, or a value of an
 * SDL_GamepadAxis, pushed to the stage as a key.
 */
void _pc_press_button(int button);
void _pc_press_stick(int axis, int value);

#endif
