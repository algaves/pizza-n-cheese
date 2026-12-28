/* The word that says that the police are after him, and how it ended. */
#include <math.h>
#include <stdio.h>

#include "drive_scene_internal.h"

#define IN 162.0f /* px of the 640 x 480 screen from the right edge, */
#define UP 240.0f /* and from the lower one: over the pizzas delivered */
#define BLINK 30  /* steps lit and steps unlit */
#define TOLD 480  /* steps that its end is shown */

void _pc_draw_wanted(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                     const _PC_SCOPE *scope)
{
    const PC_WANTED *wanted = &scene->world.players[0].wanted;
    const uint32_t step = scene->world.traffic.step;
    const float s = fminf(scope->width / 640.0f, scope->height / 480.0f);
    char text[32] = "";

    if (wanted->on) {
        snprintf(text, sizeof(text), "%s",
                 step / BLINK % 2 == 0 ? "! POLICE !" : "  POLICE");
    } else if (wanted->end != PC_WANTED_NOT && step - wanted->ended < TOLD) {
        if (wanted->end == PC_WANTED_ESCAPED) {
            snprintf(text, sizeof(text), "ESCAPED");
        } else {
            snprintf(text, sizeof(text), "CAUGHT: FINE %d", wanted->fine);
        }
    }
    _pc_draw_guide_text(g, scene, scope->width - IN * s,
                        scope->height - UP * s, s, text);
}
