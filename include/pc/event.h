/* A fixed queue of events. No SDL. */
#ifndef PC_EVENT_H
#define PC_EVENT_H

#include <stdbool.h>
#include <stdint.h>

#include "pc/node.h"

#define PC_MAX_EVENTS 128

typedef enum PC_EVENT_TYPE {
    PC_EVENT_NONE,
    /*
     * code: an action's letter or a window key (pc/app.h); repeats are not
     * sent. value, if not 0: the code instead while a window is open.
     */
    PC_EVENT_KEY_DOWN,
    PC_EVENT_KEY_UP,
    PC_EVENT_SENSOR,   /* node: the sensor; code: 1 entered, 0 left */
    PC_EVENT_ZOOM,     /* value: mouse wheel notches, positive away */
    /* The left mouse button went down, on pixel (code, value) of the window */
    PC_EVENT_CLICK,
    PC_EVENT_USER = 64 /* the game's own types start here */
} PC_EVENT_TYPE;

typedef struct PC_EVENT {
    uint16_t type;
    PC_NODE_ID node, other;
    int32_t code;
    float value;
} PC_EVENT;

typedef struct PC_EVENT_QUEUE {
    PC_EVENT events[PC_MAX_EVENTS];
    uint16_t head, count;
    uint32_t dropped; /* events refused because the queue was full */
} PC_EVENT_QUEUE;

bool pc_push_event(PC_EVENT_QUEUE *q, const PC_EVENT *event);
bool pc_pop_event(PC_EVENT_QUEUE *q, PC_EVENT *event);
void pc_clear_events(PC_EVENT_QUEUE *q); /* keeps dropped */

#endif
