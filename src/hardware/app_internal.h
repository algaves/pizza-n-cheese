#ifndef _PC_APP_INTERNAL_H
#define _PC_APP_INTERNAL_H

/*
 * Shared by the files that make up the program. No SDL, so the parsing is
 * testable.
 */

#include <stdbool.h>

#include "pc/app.h"
#include "pc/audio.h"
#include "pc/timestep.h"
#include "pc/window.h"

/* Static, so SDL_AppQuit finds zeros for whatever never started. */
struct _PC_PROGRAM {
    PC_APP app;
    PC_WINDOW *window;
    PC_GRAPHICS *graphics;
    PC_AUDIO *audio;
    PC_STAGE stage;
    PC_TIMESTEP timestep;
    double last_time;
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

#endif
