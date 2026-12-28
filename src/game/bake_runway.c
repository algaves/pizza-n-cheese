/* A runway's marks: bars, numbers and lines at both ends. Sizes in pixels. */
#include <math.h>

#include "bake_internal.h"

#define THRESHOLD 42.0f /* a runway's bars, from its end */
#define FIGURES 158.0f  /* the middle of its number */
#define FIGURE_WIDTH 25.0f
#define FIGURE_HEIGHT 60.0f
#define DEGREES 57.29578f /* in a radian */

void _pc_sample_part(float color[3], const PC_SOURCE *source, int left,
                     int top, int width, int height, float x, float y)
{
    const float u = fminf(fmaxf(x - 0.5f, 0.0f), (float)width - 1.001f);
    const float v = fminf(fmaxf(y - 0.5f, 0.0f), (float)height - 1.001f);
    const uint8_t *p = source->pixels + (top + (int)v) * source->pitch +
                       (left + (int)u) * 4;
    const float s = u - floorf(u), t = v - floorf(v);
    int i;

    for (i = 0; i < 3; i++) {
        const float above = p[i] + (p[i + 4] - p[i]) * s;
        const float below = p[i + source->pitch] +
                            (p[i + source->pitch + 4] - p[i + source->pitch]) *
                                s;

        color[i] = above + (below - above) * t;
    }
}

/* A figure's mask at (x, y) from its middle, y down. */
static float get_figure(const PC_GROUND_ART *art, int figure, float x, float y)
{
    float color[3];

    if (fabsf(x) > FIGURE_WIDTH / 2.0f || fabsf(y) > FIGURE_HEIGHT / 2.0f) {
        return 0.0f;
    }
    _pc_sample_part(color, &art->pictures[PC_PICTURE_MARKS],
                figure * PC_MARK_WIDTH, 0, PC_MARK_WIDTH, PC_MARK_HEIGHT,
                PC_MARK_WIDTH / 2.0f + x * PC_TEXELS_PER_PIXEL,
                PC_MARK_HEIGHT / 2.0f + y * PC_TEXELS_PER_PIXEL);

    return color[0] / 255.0f;
}

/*
 * The marks of one end, a from it and b to the right of who lands there. The
 * number is that heading's, clockwise from the north, in tens of degrees.
 */
static float get_end_marks(const PC_GROUND_ART *art, float a, float b,
                           float half, const PC_VEC2 right)
{
    const float side = fabsf(b);
    const float bearing = atan2f(right[1], right[0]) * DEGREES;
    const int tens = (int)roundf(bearing / 10.0f);
    const int number = tens <= 0 ? tens + 36 : tens;
    float mark = _pc_cover(a, 28.0f, 32.0f);

    if (side > 6.0f && side < half - 13.0f) {
        mark = fmaxf(mark, _pc_cover(fmodf(side - 6.0f, 11.2f), 0.0f, 6.2f) *
                               _pc_cover(a, THRESHOLD, THRESHOLD + 70.0f));
    }
    mark = fmaxf(mark, get_figure(art, number / 10, b + 16.0f, FIGURES - a));
    mark = fmaxf(mark, get_figure(art, number % 10, b - 16.0f, FIGURES - a));

    return fmaxf(mark, _pc_cover(side, 26.0f, 38.0f) *
                           _pc_cover(a, 420.0f, 500.0f));
}

void _pc_paint_runway(float color[3], const PC_GROUND_ART *art,
                      const PC_STRIP *strip, float paint)
{
    const float a = strip->along, b = strip->across;
    const float half = strip->path->half;
    const PC_VEC2 back = {-strip->right[0], -strip->right[1]};
    const bool second = a > strip->length / 2.0f;
    const float from = second ? strip->length - a : a;
    float mark = second ? get_end_marks(art, from, -b, half, back)
                        : get_end_marks(art, from, b, half, strip->right);

    mark = fmaxf(mark, _pc_cover(fabsf(b), half - 7.0f, half - 4.0f));
    if (from > 208.0f) {
        mark = fmaxf(mark, _pc_fill(fabsf(b) - 1.9f) *
                               _pc_cover(fmodf(from - 208.0f, 130.0f), 0.0f,
                                         78.0f));
    }
    _pc_mix_color(color, _pc_paint_white, mark * paint);
}
