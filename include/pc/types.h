/* Shared declarations. Kept free of dependencies so headers stay cheap. */
#ifndef PC_TYPES_H
#define PC_TYPES_H

/* Same layout as cglm's vec2, without pulling cglm into every file. */
typedef float PC_VEC2[2];

typedef struct PC_POLYGON PC_POLYGON;
typedef struct PC_VEHICLE PC_VEHICLE;
typedef struct PC_BODY PC_BODY;
typedef struct PC_HANDLING PC_HANDLING;
typedef struct PC_TERRAIN PC_TERRAIN;
typedef struct PC_TERRAIN_MAP PC_TERRAIN_MAP;

#endif
