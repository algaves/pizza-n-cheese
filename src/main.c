/* Driving demo. Usage: pizza-n-cheese [fps] [--renderer=cpu|gpu] */
#include "pc/app.h"
#include "pc/drive_scene.h"

bool pc_configure_app(PC_APP *app, int argc, char **argv)
{
    static PC_DRIVE_SCENE scene;

    (void)argc; /* src/hardware/app.c reads them */
    (void)argv;
    app->title = "Pizza n' Cheese";
    app->scene = &pc_drive_scene;
    app->state = &scene;
    app->load = pc_load_drive_scene;
    app->unload = pc_unload_drive_scene;

    return true;
}
