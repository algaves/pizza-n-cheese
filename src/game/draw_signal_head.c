/*
 * The signal's head: an upright box, its face to the traffic, with the lit
 * lens over the face and a brow over each lamp.
 */
#include <math.h>

#include "draw_prop_internal.h"

#define DEG_TO_RAD 0.017453293f
#define LAMPS 3
#define FACES 6
#define LIT_CELL 36.0f
#define STEP_UP 9.8f   /* from one lamp's brow to the next */
#define FACE_ALONG -2.7f /* where the face is */

/* The bottom, top, the side by the pole, the far one, the back, the face. */
static const _PC_CORNER head[FACES][4] = {
    {{-2.7f, 28.8f, 32.3f, 81, 41}, {-2.7f, 19.2f, 32.3f, 107, 41},
     {2.7f, 19.2f, 32.3f, 107, 55}, {2.7f, 28.8f, 32.3f, 81, 55}},
    {{-2.7f, 19.2f, 61.7f, 81, 25}, {-2.7f, 28.8f, 61.7f, 107, 25},
     {2.7f, 28.8f, 61.7f, 107, 39}, {2.7f, 19.2f, 61.7f, 81, 39}},
    {{-2.7f, 19.2f, 32.3f, 1, 29}, {-2.7f, 19.2f, 61.7f, 79, 29},
     {2.7f, 19.2f, 61.7f, 79, 43}, {2.7f, 19.2f, 32.3f, 1, 43}},
    {{-2.7f, 28.8f, 61.7f, 79, 29}, {-2.7f, 28.8f, 32.3f, 1, 29},
     {2.7f, 28.8f, 32.3f, 1, 43}, {2.7f, 28.8f, 61.7f, 79, 43}},
    {{2.7f, 19.2f, 61.7f, 79, 29}, {2.7f, 28.8f, 61.7f, 79, 43},
     {2.7f, 28.8f, 32.3f, 1, 43}, {2.7f, 19.2f, 32.3f, 1, 29}},
    {{-2.7f, 28.8f, 32.3f, 1, 1}, {-2.7f, 28.8f, 61.7f, 79, 1},
     {-2.7f, 19.2f, 61.7f, 79, 27}, {-2.7f, 19.2f, 32.3f, 1, 27}}};
static const float head_sides[FACES] = {180.0f, 0.0f, -90.0f,
                                        90.0f,  0.0f, 180.0f};
/* The amber lamp's brow: top, under and front. */
static const _PC_CORNER brow[3][4] = {
    {{-4.5f, 20, 51.7f, 81, 57}, {-4.5f, 28, 51.7f, 103, 57},
     {-2.7f, 28, 51.7f, 103, 63}, {-2.7f, 20, 51.7f, 81, 63}},
    {{-4.5f, 28, 51.0f, 81, 65}, {-4.5f, 20, 51.0f, 103, 65},
     {-2.7f, 20, 51.0f, 103, 71}, {-2.7f, 28, 51.0f, 81, 71}},
    {{-4.5f, 28, 51.7f, 81, 73}, {-4.5f, 20, 51.7f, 103, 73},
     {-4.5f, 20, 51.0f, 103, 75}, {-4.5f, 28, 51.0f, 81, 75}}};
static const float brow_sides[3] = {0.0f, 180.0f, 180.0f};
/* The red lamp's lit lens, a square in the face's plane: DESIGN.md. */
static const _PC_CORNER lens[4] = {{-2.7f, 30.5f, 50.3f, 0, 0},
                                   {-2.7f, 30.5f, 63.3f, LIT_CELL, 0},
                                   {-2.7f, 17.5f, 63.3f, LIT_CELL, LIT_CELL},
                                   {-2.7f, 17.5f, 50.3f, 0, LIT_CELL}};

/* A lamp's copy of the corners, so many lamps higher. */
static void shift(_PC_CORNER *out, const _PC_CORNER *corners, int lamps_up)
{
    int i;

    for (i = 0; i < 4; i++) {
        out[i] = corners[i];
        out[i].up += (float)lamps_up * STEP_UP;
    }
}

/* It makes its own light: the lens and the underside of its brow. */
static void add_lit(_PC_FACES *f, const PC_TEXTURE *texture, int lit)
{
    const PC_TEXTURE *faces = f->texture;
    const float column = (float)lit * LIT_CELL;
    _PC_CORNER out[4];

    _pc_flush_faces(f);
    f->texture = texture;
    shift(out, lens, -lit); /* the lens's corners are red's */
    _pc_add_face(f, out, 4, 0.0f, column, 0.0f);
    shift(out, brow[1], 1 - lit);
    _pc_add_face(f, out, 4, 0.0f, column - 80.0f, -27.0f);
    _pc_flush_faces(f);
    f->texture = faces;
}

static void add_brows(_PC_FACES *f, int lit, bool shining)
{
    int i, lamp;

    for (lamp = 0; lamp < LAMPS; lamp++) {
        for (i = 0; i < 3; i++) {
            _PC_CORNER out[4];

            if (i == 1 && lamp == lit && shining) {
                continue;
            }
            shift(out, brow[i], 1 - lamp);
            _pc_add_side(f, out, 4, 0.0f, brow_sides[i]);
        }
    }
}

void _pc_add_signal_head(_PC_FACES *f, const PC_TEXTURE *lit_texture, int lit)
{
    const float c = cosf(f->degrees * DEG_TO_RAD);
    const float s = sinf(f->degrees * DEG_TO_RAD);
    /* Seen from behind the face, the head hides what is on it. */
    const bool before = c * (f->eye[0] - f->foot[0]) +
                            s * (f->eye[1] - f->foot[1]) <
                        FACE_ALONG;
    int i;

    if (!before) {
        add_brows(f, lit, lit_texture != NULL);
    }
    for (i = 0; i < FACES; i++) {
        _pc_add_side(f, head[i], 4, 0.0f, head_sides[i]);
    }
    if (lit_texture != NULL) {
        add_lit(f, lit_texture, lit);
    }
    if (before) {
        add_brows(f, lit, lit_texture != NULL);
    }
}
