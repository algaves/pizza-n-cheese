/*
 * Composes the ground's picture on the CPU, in square chunks, from the level
 * and a few source pictures. All pixels are RGBA bytes. No SDL.
 */
#ifndef PC_BAKE_H
#define PC_BAKE_H

#include <stdint.h>

#include "pc/level.h"

#define PC_CHUNK_TEXELS 512
#define PC_CHUNK_BORDER 1
#define PC_CHUNK_IMAGE (PC_CHUNK_TEXELS + 2 * PC_CHUNK_BORDER)
#define PC_TEXELS_PER_PIXEL 1.6f /* 64 texels per 40 world pixels */
#define PC_CHUNK_PIXELS (PC_CHUNK_TEXELS / PC_TEXELS_PER_PIXEL) /* 320 */

/* Texels are baked in square blocks; divides PC_PIECE_SIDE and the chunk. */
#define PC_BAKE_BLOCK 8
/* Rows of blocks in a chunk: its border adds two. */
#define PC_CHUNK_ROWS (PC_CHUNK_TEXELS / PC_BAKE_BLOCK + 2)

#define PC_OVERVIEW_TEXELS 32 /* a chunk's side in the overview */

#define PC_SOURCE_SIDE 256 /* natural grounds and detail, seamless */
#define PC_PIECE_SIDE 64   /* one Wang or paving piece */

typedef struct PC_SOURCE {
    const uint8_t *pixels;
    int pitch; /* bytes per row */
} PC_SOURCE;

typedef struct PC_GROUND_ART {
    /*
     * PC_SOURCE_SIDE square, by terrain; the asphalt entry is not used (see
     * wang).
     */
    PC_SOURCE terrain[PC_TERRAIN_COUNT];
    /*
     * 4x4 asphalt pieces with two edge colours: piece i, at column i % 4 and
     * row i / 4, has north colour i & 1, east (i >> 1) & 1, south
     * (i >> 2) & 1, west (i >> 3) & 1.
     */
    PC_SOURCE wang;
    PC_SOURCE paving; /* 4 variants side by side */
    PC_SOURCE detail; /* PC_SOURCE_SIDE square grey, mean 128 */
} PC_GROUND_ART;

/*
 * Writes a PC_CHUNK_IMAGE square picture, opaque, border included. The chunk's
 * content starts at world pixel (left, top) and covers PC_CHUNK_PIXELS each
 * way; the border repeats what lies just outside, so chunks join.
 */
void pc_bake_chunk(const PC_LEVEL *level, const PC_ROAD_NETWORK *network,
                   const PC_GROUND_ART *art, float left, float top,
                   uint8_t *pixels, int pitch);
/*
 * Only its rows of blocks from first on, of PC_CHUNK_ROWS. Returns how many of
 * the blocks were the slow ones, which look at the level for each texel.
 */
int pc_bake_chunk_rows(const PC_LEVEL *level, const PC_ROAD_NETWORK *network,
                       const PC_GROUND_ART *art, float left, float top,
                       uint8_t *pixels, int pitch, int first, int count);

/* What a chunk's bake looks at, of a level of any size. Big: static. */
typedef struct PC_NEARBY {
    PC_LEVEL level; /* zones and buildings alone */
    PC_ROAD_NETWORK roads;
} PC_NEARBY;

/* The chunk at (left, top) baked from nearby is the same, to the byte. */
void pc_find_nearby(PC_NEARBY *nearby, const PC_LEVEL *level,
                    const PC_ROAD_NETWORK *network, float left, float top);

/*
 * The ground of cells x cells chunks, the first at (left, top), in plain
 * colours without paint: PC_OVERVIEW_TEXELS a chunk each way, no border. It
 * overwrites nearby.
 */
void pc_bake_overview(const PC_LEVEL *level, const PC_ROAD_NETWORK *network,
                      const PC_GROUND_ART *art, PC_NEARBY *nearby, float left,
                      float top, int cells, uint8_t *pixels, int pitch);

#endif
