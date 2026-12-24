#ifndef _PC_LEVEL_INTERNAL_H
#define _PC_LEVEL_INTERNAL_H

/* Shared by the files that read a level. */

#include "pc/level.h"

typedef struct _PC_PARSER {
    PC_LEVEL *level;
    PC_ROAD *road; /* the one still open, or NULL */
    int road_line;
} _PC_PARSER;

/* Each takes a line's words and returns what is wrong with them, or NULL. */
/* Fills the boxes of a path, which has at least one sample. */
void _pc_set_road_bounds(PC_ROAD_PATH *path);

const char *_pc_add_building(PC_LEVEL *level, char *const *words, int count);
/* Reads count finite numbers. */
bool _pc_to_numbers(char *const *words, float *numbers, int count);
const char *_pc_add_parked(PC_LEVEL *level, char *const *words, int count);
const char *_pc_add_zone(PC_LEVEL *level, char *const *words, int count);
const char *_pc_start_road(_PC_PARSER *p, char *const *words, int count,
                           int line);
/* The words after a road's width; its width must be set. */
const char *_pc_set_road_kind(PC_ROAD *road, char *const *words, int count);
/* A line inside a road: a point, "close" or "end". */
const char *_pc_continue_road(_PC_PARSER *p, char *const *words, int count);

#endif
