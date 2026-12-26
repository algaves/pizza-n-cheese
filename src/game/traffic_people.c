/* What a vehicle does about people. To do (P3). */
#include "people_internal.h"

float _pc_see_people(const PC_WORLD *w, int index, const _PC_PIECE *pieces,
                     int count)
{
    (void)w;
    (void)index;
    (void)pieces;
    (void)count;

    return _PC_NO_HIT;
}

bool _pc_has_person_near(const PC_WORLD *w, const PC_VEC2 place, float reach)
{
    (void)w;
    (void)place;
    (void)reach;

    return false;
}
