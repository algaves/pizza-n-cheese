/* The camera on him who walks, else on the van. */
#include "walker_internal.h"

#define NEARER 1.5f /* the camera, on foot */

/* A vehicle that is where he is and goes as he does: what the camera knows. */
static void stand_in(const PC_WORLD *w, PC_VEHICLE *out)
{
    const PC_PERSON *p = &w->walker.person;

    *out = w->car;
    out->collider.center[0] = p->place[0];
    out->collider.center[1] = p->place[1];
    /* At the door he turns about, and the view must not with him. */
    out->chassis.angle = w->walker.seat == PC_SEAT_ON_FOOT
                             ? -p->heading
                             : -w->car.collider.angle;
    out->velocity[0] = w->walker.speed / out->ppu;
    out->velocity[1] = 0.0f;
}

void _pc_update_view(PC_WORLD *w, float dt)
{
    PC_VEHICLE him;

    w->view.nearness = pc_is_on_foot(w) ? NEARER : 1.0f;
    if (!pc_is_on_foot(w)) {
        pc_update_camera(&w->view, &w->car, dt);
        return;
    }
    stand_in(w, &him);
    /* On foot the view does not turn: a key is always the same way. */
    {
        const float angle = w->view.angle;

        pc_update_camera(&w->view, &him, dt);
        w->view.angle = angle;
        w->view.spin = 0.0f;
    }
}

void pc_snap_view(PC_WORLD *w)
{
    const float zoom = w->view.zoom_factor;
    PC_VEHICLE him = w->car;

    if (pc_is_on_foot(w)) {
        stand_in(w, &him);
    }
    pc_init_camera(&w->view, &him);
    w->view.nearness = pc_is_on_foot(w) ? NEARER : 1.0f;
    w->view.zoom_factor = zoom;
    w->view.zoom *= zoom * w->view.nearness;
}
