#include "pc/transform.h"

#include <math.h>

void pc_identity_transform(PC_TRANSFORM *t)
{
    t->a = 1.0f;
    t->b = 0.0f;
    t->c = 0.0f;
    t->d = 1.0f;
    t->tx = 0.0f;
    t->ty = 0.0f;
}

void pc_translate_transform(PC_TRANSFORM *t, float x, float y)
{
    t->tx += x;
    t->ty += y;
}

/* Turns one column (or the translation) of the matrix. */
static void turn(float *x, float *y, float cosine, float sine)
{
    const float old_x = *x;

    *x = cosine * old_x - sine * *y;
    *y = sine * old_x + cosine * *y;
}

void pc_rotate_transform(PC_TRANSFORM *t, float angle)
{
    const float cosine = cosf(angle);
    const float sine = sinf(angle);

    turn(&t->a, &t->b, cosine, sine);
    turn(&t->c, &t->d, cosine, sine);
    turn(&t->tx, &t->ty, cosine, sine);
}

void pc_scale_transform(PC_TRANSFORM *t, float x, float y)
{
    t->a *= x;
    t->c *= x;
    t->tx *= x;
    t->b *= y;
    t->d *= y;
    t->ty *= y;
}

void pc_transform_coordinates(const PC_TRANSFORM *t, float *x, float *y)
{
    const float old_x = *x;

    *x = t->a * old_x + t->c * *y + t->tx;
    *y = t->b * old_x + t->d * *y + t->ty;
}
