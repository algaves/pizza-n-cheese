/* What a player asks for once, but for PC_INPUT.seat: see walker_seat.c. */
#include "world_internal.h"

void _pc_use_input(PC_WORLD *w, const PC_INPUT *input)
{
    if (input->repair) {
        pc_repair_world(w);
    }
    if (input->sail) {
        w->sails = !w->sails;
        w->sail_steps = 0;
    }
    if (input->notches != 0.0f) {
        pc_zoom_camera(&w->view, input->notches);
    }
}
