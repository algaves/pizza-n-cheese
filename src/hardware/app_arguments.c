#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app_internal.h"

bool _pc_parse_arguments(PC_APP *app, int argc, char **argv)
{
    int i;

    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--renderer=cpu") == 0) {
            app->renderer = PC_RENDERER_CPU;
        } else if (strcmp(argv[i], "--renderer=gpu") == 0) {
            app->renderer = PC_RENDERER_GPU;
        } else if (strcmp(argv[i], "--fullscreen") == 0) {
            app->fullscreen = true;
        } else if (strncmp(argv[i], "--", 2) == 0) {
            fprintf(stderr,
                    "Usage: %s [fps (10..1000)] [--renderer=cpu|gpu] "
                    "[--fullscreen]\n",
                    argv[0]);
            return false;
        } else {
            const double fps = strtod(argv[i], NULL);

            /* Written so that NaN falls back too. */
            app->fps = fps >= 10.0 && fps <= 1000.0 ? fps : 60.0;
        }
    }
    return true;
}
