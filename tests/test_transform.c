#include "check.h"
#include "pc/transform.h"

#define QUARTER 1.57079632679f
#define CHECK_POINT(t, x, y, want_x, want_y)        \
    do {                                            \
        float px = (x), py = (y);                   \
        pc_transform_coordinates((t), &px, &py);    \
        CLOSE(px, (want_x), 1e-5);                  \
        CLOSE(py, (want_y), 1e-5);                  \
    } while (0)

int main(void)
{
    PC_TRANSFORM t;

    pc_identity_transform(&t);
    CHECK_POINT(&t, 3, 4, 3, 4);

    /* Positive turns x toward y. */
    pc_rotate_transform(&t, QUARTER);
    CHECK_POINT(&t, 1, 0, 0, 1);
    CHECK_POINT(&t, 0, 1, -1, 0);

    /* Each call applies after the ones before it. */
    pc_identity_transform(&t);
    pc_translate_transform(&t, 1, 0);
    pc_rotate_transform(&t, QUARTER);
    CHECK_POINT(&t, 0, 0, 0, 1);

    pc_identity_transform(&t);
    pc_rotate_transform(&t, QUARTER);
    pc_translate_transform(&t, 1, 0);
    CHECK_POINT(&t, 0, 0, 1, 0);

    pc_identity_transform(&t);
    pc_translate_transform(&t, 1, 2);
    pc_scale_transform(&t, 2, 3);
    CHECK_POINT(&t, 0, 0, 2, 6);
    CHECK_POINT(&t, 1, 1, 4, 9);

    /* The camera's order: center, rotate, zoom, move to the screen. */
    pc_identity_transform(&t);
    pc_translate_transform(&t, -10, -20);
    pc_rotate_transform(&t, QUARTER);
    pc_scale_transform(&t, 2, 2);
    pc_translate_transform(&t, 100, 50);
    CHECK_POINT(&t, 10, 20, 100, 50);
    CHECK_POINT(&t, 11, 20, 100, 52);

    return report();
}
