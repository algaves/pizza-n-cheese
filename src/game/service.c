/* Which buildings are garages and filling stations, and their forecourts. */
#include "pc/service.h"

#include <math.h>
#include <string.h>

/* The forecourts as in tools/map/buildings.py, which keeps them free. */
#define GARAGE_DEPTH 26.0f
#define GARAGE_HALF 55.0f
#define STATION_DEPTH 107.0f
#define STATION_HALF 75.0f

bool pc_get_service(PC_SERVICE *out, const PC_BUILDING *b)
{
    const float turn = b->angle * 0.017453293f;
    bool fuel;

    if (b->look == NULL) {
        return false;
    }
    fuel = strcmp(b->look->name, "gas_station") == 0;
    if (!fuel && strcmp(b->look->name, "garage") != 0) {
        return false;
    }
    out->kind = fuel ? PC_SERVICE_FUEL : PC_SERVICE_REPAIR;
    out->middle[0] = b->left + b->width / 2.0f;
    out->middle[1] = b->top + b->height / 2.0f;
    out->right[0] = cosf(turn);
    out->right[1] = sinf(turn);
    out->front[0] = -out->right[1];
    out->front[1] = out->right[0];
    out->from = b->height / 2.0f;
    out->to = out->from + (fuel ? STATION_DEPTH : GARAGE_DEPTH);
    out->half_width = fuel ? STATION_HALF : GARAGE_HALF;

    return true;
}

void pc_get_service_place(const PC_SERVICE *s, float front, float right,
                          PC_VEC2 out)
{
    out[0] = s->middle[0] + front * s->front[0] + right * s->right[0];
    out[1] = s->middle[1] + front * s->front[1] + right * s->right[1];
}

void pc_get_service_offset(const PC_SERVICE *s, const PC_VEC2 at, PC_VEC2 out)
{
    const float x = at[0] - s->middle[0], y = at[1] - s->middle[1];

    out[0] = x * s->front[0] + y * s->front[1];
    out[1] = x * s->right[0] + y * s->right[1];
}
