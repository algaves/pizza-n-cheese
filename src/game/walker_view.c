/* The camera on him who walks, else on the van. */
#include "walker_internal.h"

#define NEARER 1.5f /* the camera, on foot */

/* A vehicle that is where he is and goes as he does: what the camera knows. */
static void stand_in(const PC_WORLD *w, PC_VEHICLE *out)
{
    const PC_PLAYER *player = &w->players[0];
    const PC_PERSON *p = &player->walker.person;

    *out = player->car;
    out->collider.center[0] = p->place[0];
    out->collider.center[1] = p->place[1];
    /* At the door he turns about, and the view must not with him. */
    out->chassis.angle = player->walker.seat == PC_SEAT_ON_FOOT
                             ? -p->heading
                             : -player->car.collider.angle;
    out->velocity[0] = player->walker.speed / out->ppu;
    out->velocity[1] = 0.0f;
}

void _pc_update_view(PC_WORLD *w, float dt)
{
    PC_PLAYER *p = &w->players[0];
    PC_VEHICLE him;

    p->view.nearness = pc_is_on_foot(w) ? NEARER : 1.0f;
    if (!pc_is_on_foot(w)) {
        pc_update_camera(&p->view, &p->car, dt);
        return;
    }
    stand_in(w, &him);
    /* On foot the view does not turn: a key is always the same way. */
    {
        const float angle = p->view.angle;

        pc_update_camera(&p->view, &him, dt);
        p->view.angle = angle;
        p->view.spin = 0.0f;
    }
}

void pc_snap_view(PC_WORLD *w)
{
    PC_PLAYER *p = &w->players[0];
    const float zoom = p->view.zoom_factor;
    PC_VEHICLE him = p->car;

    if (pc_is_on_foot(w)) {
        stand_in(w, &him);
    }
    pc_init_camera(&p->view, &him);
    p->view.nearness = pc_is_on_foot(w) ? NEARER : 1.0f;
    p->view.zoom_factor = zoom;
    p->view.zoom *= zoom * p->view.nearness;
}
