/*
 * 2D affine transform, built like Allegro's: each call applies after the ones
 * before it. Pure math, no SDL.
 */
#ifndef PC_TRANSFORM_H
#define PC_TRANSFORM_H

/* x' = a*x + c*y + tx, y' = b*x + d*y + ty */
typedef struct PC_TRANSFORM {
    float a, b, c, d, tx, ty;
} PC_TRANSFORM;

void pc_identity_transform(PC_TRANSFORM *t);
void pc_translate_transform(PC_TRANSFORM *t, float x, float y);
/* Radians; positive turns x toward y (clockwise on screen). */
void pc_rotate_transform(PC_TRANSFORM *t, float angle);
void pc_scale_transform(PC_TRANSFORM *t, float x, float y);
void pc_transform_coordinates(const PC_TRANSFORM *t, float *x, float *y);

#endif
