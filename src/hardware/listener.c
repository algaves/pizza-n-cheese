#include <math.h>

#include "pc/audio.h"

#define DEG_TO_RAD (3.14159265358979323846 / 180.0)

void pc_get_listener_position(float position[3], const PC_VEC2 source,
                              const PC_VEC2 listener, float angle_degrees,
                              float pixels_per_unit)
{
    const float angle = (float)(angle_degrees * DEG_TO_RAD);
    const float c = cosf(angle), s = sinf(angle);
    const float x = source[0] - listener[0];
    const float y = source[1] - listener[1];

    position[0] = (c * x - s * y) / pixels_per_unit;
    position[1] = 0.0f;
    position[2] = (s * x + c * y) / pixels_per_unit;
}
