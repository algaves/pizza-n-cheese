/* The order of a step. */
#include "pc/timestep.h"

#include "boat_internal.h"
#include "people_internal.h"
#include "world_internal.h"

/*
 * Each player does what is his alone; the traffic, the solver, the boats and
 * the people know players[0] and no other yet.
 */
void pc_step_world(PC_WORLD *w, const PC_INPUT inputs[])
{
    const float dt = (float)(PC_STEP_MS / 1000.0);
    const PC_TERRAIN_MAP map = pc_get_world_map(w);
    _PC_TURN turns[PC_MAX_PLAYERS];
    int i;

    for (i = 0; i < w->player_count; i++) {
        _pc_start_player(w, &w->players[i], &inputs[i], &map, &turns[i], dt);
    }
    _pc_drive_traffic(w, &map, dt);
    _pc_step_bodies(w, &map, dt);
    _pc_step_boats(w, &turns[0].before, dt); /* it adds to the bodies' hits */
    _pc_count_sea_steps(w, &map);
    for (i = 0; i < w->player_count; i++) {
        _pc_finish_player(w, &w->players[i], &inputs[i], &turns[i], dt);
    }
    _pc_step_people(w, dt); /* it moves them out of everything */
    for (i = 0; i < w->player_count; i++) {
        _pc_note_offences(w, &w->players[i], &turns[i].before);
    }
}
