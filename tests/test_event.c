#include "pc/event.h"

#include "check.h"

static PC_EVENT_QUEUE queue;

static bool push(int code)
{
    const PC_EVENT event = {
        .type = PC_EVENT_USER, .node = 5, .other = 6, .code = code,
        .value = 0.5f,
    };

    return pc_push_event(&queue, &event);
}

int main(void)
{
    PC_EVENT event = {.code = -1};

    /* zeroed storage is an empty queue */
    CHECK(!pc_pop_event(&queue, &event));
    CHECK(event.code == -1);

    CHECK(push(42));
    CHECK(pc_pop_event(&queue, &event));
    CHECK(event.type == PC_EVENT_USER && event.node == 5 && event.other == 6);
    CHECK(event.code == 42 && event.value == 0.5f);

    /* head is 1 now, so filling the queue wraps around its end */
    for (int i = 0; i < PC_MAX_EVENTS; i++) {
        CHECK(push(i));
    }
    CHECK(queue.dropped == 0);
    CHECK(!push(1000));
    CHECK(!push(1001));
    CHECK(queue.dropped == 2);
    for (int i = 0; i < PC_MAX_EVENTS; i++) {
        CHECK(pc_pop_event(&queue, &event));
        CHECK(event.code == i);
    }
    CHECK(!pc_pop_event(&queue, &event));

    /* clearing empties it but keeps the count of dropped events */
    CHECK(push(1));
    pc_clear_events(&queue);
    CHECK(!pc_pop_event(&queue, &event));
    CHECK(queue.dropped == 2);
    CHECK(push(2));
    CHECK(pc_pop_event(&queue, &event) && event.code == 2);

    return report();
}
