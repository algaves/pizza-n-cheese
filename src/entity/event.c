#include "pc/event.h"

bool pc_push_event(PC_EVENT_QUEUE *q, const PC_EVENT *event)
{
    if (q->count == PC_MAX_EVENTS) {
        q->dropped++;
        return false;
    }
    q->events[(q->head + q->count) % PC_MAX_EVENTS] = *event;
    q->count++;

    return true;
}

bool pc_pop_event(PC_EVENT_QUEUE *q, PC_EVENT *event)
{
    if (q->count == 0) {
        return false;
    }
    *event = q->events[q->head];
    q->head = (uint16_t)((q->head + 1) % PC_MAX_EVENTS);
    q->count--;

    return true;
}

void pc_clear_events(PC_EVENT_QUEUE *q)
{
    q->head = 0;
    q->count = 0;
}
