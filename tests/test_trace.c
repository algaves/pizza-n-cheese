/* Asphalt handling must not change: compares with a recorded drive. */
#include "check.h"
#include "drive_trace.h"
#include "pc/handling.h"
#include "pc/vehicle.h"

int main(void)
{
    PC_POLYGON body;
    PC_VEHICLE car;
    PC_HANDLING handling;
    int second, step;

    pc_init_rectangle_polygon(&body, 40.0f, 15.0f);
    pc_init_vehicle(&car, 1.2, 15.0, &body);
    pc_init_handling(&handling);

    for (second = 0; second < COUNT(drive_trace); second++) {
        const int *in = drive_inputs[second];
        const double *expected = drive_trace[second];

        for (step = 0; step < 120; step++) {
            pc_drive_vehicle(&car, &handling, in[0], in[1] != 0, in[2],
                             1.0f / 120.0f);
        }
        CLOSE(car.chassis.position[0], expected[0], 0.01);
        CLOSE(car.chassis.position[1], expected[1], 0.01);
        CLOSE(car.chassis.angle, expected[2], 0.1);
        CLOSE(car.velocity[0], expected[3], 0.005);
        CLOSE(car.velocity[1], expected[4], 0.005);
        CLOSE(car.angular_velocity, expected[5], 0.005);
    }

    return report();
}
