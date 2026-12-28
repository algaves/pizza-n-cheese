/* A mark goes away while the player is in its ring (mark_fade.c). */
#ifndef _PC_MARK_FADE_H
#define _PC_MARK_FADE_H

#include "pc/world.h"

#define _PC_ORDER_SIDE 32.0f /* world pixels of a mark's picture at a door */
#define _PC_BASE_SIDE 48.0f  /* and at a pizzeria's */
#define _PC_THROW_SIDE 85.0f /* on the lane: its ring is the reach of a throw */
#define _PC_FADE_STEPS 30    /* a quarter of a second */

/*
 * Where an order's mark lies: at its door on foot, else on its lane. side is
 * the size of its picture, whose ring is three quarters as wide.
 */
const float *_pc_place_order_mark(const PC_WORLD *w, const PC_ORDER *order,
                                  float *side);

/*
 * One step of each order's and pizzeria's counter, up to _PC_FADE_STEPS (gone)
 * while the player is in the ring. A picture only: the world is read.
 */
void _pc_step_mark_fade(uint8_t faded[PC_MAX_PIZZAS],
                        uint8_t base_faded[PC_MAX_BASES], const PC_WORLD *w);

#endif
