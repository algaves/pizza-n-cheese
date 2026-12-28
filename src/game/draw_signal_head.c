/*
 * The signal's head: a box slanted to show its face to the driver and the sky,
 * the lit lens over the face, and a brow over each lamp.
 */
#include "draw_prop_internal.h"

#define LAMPS 3
#define LIT_CELL 36.0f
/* From one lamp's brow to the next: along the traffic, and up. */
#define STEP_ALONG 8.732f
#define STEP_UP 4.449f

/* The faces and their sides: near, far, right, left, and the face itself. */
static const _PC_CORNER head[5][4] = {
    {{-15.55f, 28.8f, 44.33f, 81, 41}, {-15.55f, 19.2f, 44.33f, 107, 41},
     {-13.1f, 19.2f, 39.51f, 107, 55}, {-13.1f, 28.8f, 39.51f, 81, 55}},
    {{10.65f, 19.2f, 57.67f, 81, 25}, {10.65f, 28.8f, 57.67f, 107, 25},
     {13.1f, 28.8f, 52.86f, 107, 39}, {13.1f, 19.2f, 52.86f, 81, 39}},
    {{-15.55f, 19.2f, 44.33f, 1, 29}, {10.65f, 19.2f, 57.67f, 79, 29},
     {13.1f, 19.2f, 52.86f, 79, 43}, {-13.1f, 19.2f, 39.51f, 1, 43}},
    {{10.65f, 28.8f, 57.67f, 79, 29}, {-15.55f, 28.8f, 44.33f, 1, 29},
     {-13.1f, 28.8f, 39.51f, 1, 43}, {13.1f, 28.8f, 52.86f, 79, 43}},
    {{-15.55f, 28.8f, 44.33f, 1, 1}, {10.65f, 28.8f, 57.67f, 79, 1},
     {10.65f, 19.2f, 57.67f, 79, 27}, {-15.55f, 19.2f, 44.33f, 1, 27}}};
static const float head_sides[5] = {180.0f, 0.0f, -90.0f, 90.0f, 0.0f};
/* The amber lamp's brow: outside, under and front. */
static const _PC_CORNER brow[3][4] = {
    {{0.92f, 20, 54.74f, 81, 57}, {0.92f, 28, 54.74f, 103, 57},
     {1.74f, 28, 53.13f, 103, 63}, {1.74f, 20, 53.13f, 81, 63}},
    {{0.3f, 28, 54.42f, 81, 65}, {0.3f, 20, 54.42f, 103, 65},
     {1.11f, 20, 52.82f, 103, 71}, {1.11f, 28, 52.82f, 81, 71}},
    {{0.92f, 28, 54.74f, 81, 73}, {0.92f, 20, 54.74f, 103, 73},
     {0.3f, 20, 54.42f, 103, 75}, {0.3f, 28, 54.42f, 81, 75}}};
static const float brow_sides[3] = {0.0f, 180.0f, 0.0f};
/* The red lamp's lit lens, a square in the face's plane: DESIGN.md. */
static const _PC_CORNER lens[4] = {{0.49f, 30.5f, 52.5f, 0, 0},
                                   {12.07f, 30.5f, 58.4f, LIT_CELL, 0},
                                   {12.07f, 17.5f, 58.4f, LIT_CELL, LIT_CELL},
                                   {0.49f, 17.5f, 52.5f, 0, LIT_CELL}};

/* A lamp's copy of the corners: 1 is amber's place, 0 is higher. */
static void shift(_PC_CORNER *out, const _PC_CORNER *corners, int lamps_up)
{
    int i;

    for (i = 0; i < 4; i++) {
        out[i] = corners[i];
        out[i].x += (float)lamps_up * STEP_ALONG;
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

void _pc_add_signal_head(_PC_FACES *f, const PC_TEXTURE *lit_texture, int lit)
{
    int i, lamp;

    for (i = 0; i < 5; i++) {
        _pc_add_side(f, head[i], 4, 0.0f, head_sides[i]);
    }
    if (lit_texture != NULL) {
        add_lit(f, lit_texture, lit);
    }
    for (lamp = 0; lamp < LAMPS; lamp++) {
        for (i = 0; i < 3; i++) {
            _PC_CORNER out[4];

            if (i == 1 && lamp == lit && lit_texture != NULL) {
                continue;
            }
            shift(out, brow[i], 1 - lamp);
            _pc_add_side(f, out, 4, 0.0f, brow_sides[i]);
        }
    }
}
