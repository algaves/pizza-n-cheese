/* Both sides of the crossings: people and vehicles. Until then nobody crosses. To do (P3). */
#include "people_internal.h"

bool _pc_may_walk(const PC_WORLD *w, int crossing, float seconds)
{
    (void)w;
    (void)crossing;
    (void)seconds;

    return false;
}

void _pc_enter_crossing(PC_WORLD *w, int crossing)
{
    (void)w;
    (void)crossing;
}

void _pc_leave_crossing(PC_WORLD *w, int crossing)
{
    (void)w;
    (void)crossing;
}

void _pc_step_crossings(PC_WORLD *w)
{
    (void)w;
}

bool _pc_is_turn_clear(const PC_WORLD *w, int junction, int turn)
{
    (void)w;
    (void)junction;
    (void)turn;

    return true;
}
