/*
 * Out through a door and in, in the world's steps: DESIGN.md, "Getting in and
 * out". His places are in the van's axes, so they follow one that is pushed.
 */
#include <math.h>

#include "walker_internal.h"
#include "world_internal.h"

#define GIVE_UP 480   /* steps of running round, 4 s */

enum { SHUT, OPENING, OPEN, CLOSING };

typedef struct PHASE {
    int steps;
    int point;  /* that he goes to */
    int column; /* -1: walking */
    int faces;  /* degrees from the van's heading, at the driver's door */
    int door;
} PHASE;

#define BOXES 24 /* steps of handing them over, only with pizzas */

/* The one of column 7 is skipped without pizzas. */
static const PHASE in[] = {
    {16, _PC_DOOR_STAND, 0, 90, SHUT},
    {40, _PC_DOOR_STAND, 1, 90, OPENING},
    {24, _PC_DOOR_STEP, -1, 0, OPEN},
    {BOXES, _PC_DOOR_STEP, 7, 90, OPEN},
    {14, _PC_DOOR_DUCK, 2, 90, OPEN},
    {14, _PC_DOOR_HIPS, 3, 45, OPEN},
    {14, _PC_DOOR_SEAT, 4, 0, OPEN},
    {14, _PC_DOOR_SEAT, 5, 0, OPEN},
    {32, _PC_DOOR_SEAT, 5, 0, CLOSING}};
static const PHASE out[] = {
    {40, _PC_DOOR_SEAT, 5, 0, OPENING},
    {14, _PC_DOOR_HIPS, 4, 0, OPEN},
    {14, _PC_DOOR_DUCK, 3, 45, OPEN},
    {14, _PC_DOOR_STEP, 2, 90, OPEN},
    {BOXES, _PC_DOOR_STEP, 7, 90, OPEN},
    {24, _PC_DOOR_STAND, -1, 0, OPEN},
    {32, _PC_DOOR_STAND, 6, 90, CLOSING}};

static void put(PC_WORLD *w, const PC_VEC2 local)
{
    PC_PLAYER *p = &w->players[0];
    _pc_place_beside(p->car.collider.center, p->car.collider.angle, local,
                     p->walker.person.place);
}

/* Back at the wheel. */
static void sit(PC_WORLD *w)
{
    PC_PLAYER *p = &w->players[0];
    p->walker.seat = PC_SEAT_DRIVING;
    p->walker.person.alive = false;
    p->walker.door = 0;
}

static int get_door(const PHASE *f, int step)
{
    switch (f->door) {
    case OPENING:
        return step * 4 / f->steps + 1;
    case CLOSING:
        return 3 - step * 4 / f->steps;
    default:
        return f->door == OPEN ? 4 : 0;
    }
}

/* Where the phase has him after so many of its steps. */
static void pose(PC_WORLD *w, const PHASE *phases)
{
    PC_PLAYER *player = &w->players[0];
    PC_WALKER *walker = &player->walker;
    PC_PERSON *p = &walker->person;
    const PHASE *f = &phases[walker->phase];
    const float side = walker->side == 0 ? 1.0f : -1.0f;
    const float t = (float)(walker->step + 1) / (float)f->steps;
    const bool getting_in = walker->seat == PC_SEAT_GETTING_IN;
    PC_VEC2 from, to, local;
    float length;

    /* From where the phase before left him: one skipped goes nowhere. */
    _pc_get_stand(w, walker->side,
                  walker->phase > 0 ? phases[walker->phase - 1].point
                                    : f->point,
                  from);
    _pc_get_stand(w, walker->side, f->point, to);
    local[0] = from[0] + (to[0] - from[0]) * t;
    local[1] = from[1] + (to[1] - from[1]) * t;
    put(w, local);
    length = hypotf(to[0] - from[0], to[1] - from[1]);
    _pc_set_person_move(p, length > 0.0f ? PC_MOVE_WALK : PC_MOVE_STAND);
    p->distance += length / (float)f->steps;
    p->heading = player->car.collider.angle +
                 (f->column < 0 ? atan2f(to[1] - from[1], to[0] - from[0]) *
                                      _PC_DEGREES
                                : side * (float)f->faces);
    walker->column = f->column;
    walker->door = get_door(f, walker->step);
    /* The stack goes, or comes, at the middle of the handing over. */
    if (f->column == 7 && walker->step >= f->steps / 2) {
        walker->boxes = !getting_in;
    }
    /* The door begins to close: the engine starts, and takes a second. */
    if (getting_in && f->door == CLOSING && walker->step == 0) {
        walker->start_steps = PC_START_STEPS;
    }
}

static void finish(PC_WORLD *w)
{
    PC_PLAYER *p = &w->players[0];
    PC_WALKER *walker = &p->walker;

    if (walker->seat == PC_SEAT_GETTING_IN) {
        sit(w);
        return;
    }
    walker->seat = PC_SEAT_ON_FOOT;
    walker->door = 0;
    walker->column = -1;
    /* Off he goes, facing away from the van. */
    walker->person.heading = p->car.collider.angle +
                             (walker->side == 0 ? -90.0f : 90.0f);
    _pc_set_person_move(&walker->person, PC_MOVE_STAND);
}

static void begin(PC_WORLD *w, PC_SEAT seat, int side)
{
    PC_PLAYER *p = &w->players[0];
    PC_WALKER *walker = &p->walker;

    walker->seat = seat;
    walker->side = side;
    walker->phase = walker->step = walker->door = 0;
    walker->column = -1;
    walker->speed = 0.0f;
    walker->boxes = walker->carrying;
    walker->z = p->car_z;
}

void _pc_begin_getting_out(PC_WORLD *w, int side)
{
    PC_PLAYER *p = &w->players[0];
    p->walker.carrying = p->delivery.pizzas > 0;
    begin(w, PC_SEAT_GETTING_OUT, side);
    p->walker.boxes = false;
    p->walker.column = out[0].column;
    p->walker.person.heading = p->car.collider.angle;
}

void _pc_begin_getting_in(PC_WORLD *w, int side)
{
    begin(w, PC_SEAT_GETTING_IN, side);
    w->players[0].walker.phase = -1;
}

void _pc_step_sequence(PC_WORLD *w, float dt)
{
    PC_PLAYER *player = &w->players[0];
    PC_WALKER *walker = &player->walker;
    PC_PERSON *p = &walker->person;
    const bool getting_in = walker->seat == PC_SEAT_GETTING_IN;
    const PHASE *phases = getting_in ? in : out;
    const int count = getting_in ? (int)(sizeof(in) / sizeof(in[0]))
                                 : (int)(sizeof(out) / sizeof(out[0]));

    p->before[0] = p->place[0];
    p->before[1] = p->place[1];
    p->steps += p->steps < UINT16_MAX;
    walker->z = player->car_z;
    /* A cut: the sea or the tow has the van, and him in it. */
    if (player->sunk) {
        sit(w);
        pc_snap_view(w);
        return;
    }
    if (walker->phase < 0) {
        if (_pc_run_to_door(w, dt)) {
            walker->phase = walker->step = 0;
        } else if (++walker->step >= GIVE_UP) {
            walker->seat = PC_SEAT_ON_FOOT;
            _pc_set_person_move(p, PC_MOVE_STAND);
        }
        walker->z = pc_get_height(&w->heights, p->place[0], p->place[1]);
        return;
    }
    pose(w, phases);
    if (++walker->step < phases[walker->phase].steps) {
        return;
    }
    walker->step = 0;
    walker->phase++;
    if (walker->phase < count && phases[walker->phase].column == 7 &&
        !walker->carrying) {
        walker->phase++;
    }
    if (walker->phase >= count) {
        finish(w);
    }
}
