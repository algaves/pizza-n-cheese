/* What a player asks for once, but for PC_INPUT.seat: see walker_seat.c. */
#include "world_internal.h"

void _pc_use_input(PC_WORLD *w, PC_PLAYER *p, const PC_INPUT *input)
{
    if (input->repair) {
        pc_repair_world(w);
    }
    if (input->sail) {
        p->sails = !p->sails;
        p->sail_steps = 0;
    }
    if (input->notches != 0.0f) {
        pc_zoom_camera(&p->view, input->notches);
    }
}
