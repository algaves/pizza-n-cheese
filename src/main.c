/* Driving demo. Usage: pizza-n-cheese [fps] [--renderer=cpu|gpu] [--fullscreen] */
#include "pc/app.h"
#include "pc/drive_scene.h"

bool pc_configure_app(PC_APP *app)
{
    static PC_DRIVE_SCENE scene;

    scene.menu.window = PC_MENU_MAIN;
    scene.start.open = true; /* PLAY first chooses the courier */
    app->title = "Pizza 'n' Cheese";
    app->scene = &pc_drive_scene;
    app->state = &scene;
    app->load = pc_load_drive_scene;
    app->unload = pc_unload_drive_scene;

    return true;
}
