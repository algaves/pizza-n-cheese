/*
 * The program: src/hardware/app*.c have SDL's main callbacks, which create the
 * window, graphics, audio and input and run one stage. The game only defines
 * pc_configure_app.
 *
 * Start: pc_install_system, pc_configure_app, window, graphics, input, audio,
 * load, pc_start_stage. Each frame: pc_read_controls, pc_advance_timestep,
 * that many pc_step_stage, view reset to identity, pc_draw_stage,
 * pc_present_graphics (the scene clears, the app presents). Keys go to
 * stage.events. Esc, closing the window or a stage that stops running end the
 * program; Esc is not sent to the scene.
 */
#ifndef PC_APP_H
#define PC_APP_H

#include <stdbool.h>

#include "pc/graphics.h"
#include "pc/stage.h"

struct PC_AUDIO;

typedef struct PC_APP {
    const char *title;
    int width, height;
    double fps; /* frames drawn per second */
    PC_RENDERER_TYPE renderer;
    const PC_SCENE *scene;
    void *state;
    /*
     * Loads what needs the devices, before the scene's init. audio may be
     * NULL. unload runs after the scene's quit, even if load failed. When the
     * graphics device is reset both run again, unload first, with the scene
     * running: load must leave it as it was.
     */
    bool (*load)(void *state, PC_GRAPHICS *g, struct PC_AUDIO *audio);
    void (*unload)(void *state);
} PC_APP;

/*
 * The fields arrive filled with defaults (640x480, 60 fps,
 * PC_DEFAULT_RENDERER); the game sets the title, the scene and what it wants
 * to change. Returning false ends with failure. The scene's draw receives the
 * PC_GRAPHICS as its context.
 */
bool pc_configure_app(PC_APP *app);

#endif
