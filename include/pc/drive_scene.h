/*
 * The driving demo as a scene: PC_WORLD simulates, nodes mirror its poses to
 * blend and order the drawing. No SDL.
 */
#ifndef PC_DRIVE_SCENE_H
#define PC_DRIVE_SCENE_H

#include <stdbool.h>

#include "pc/audio.h"
#include "pc/bake.h"
#include "pc/camera.h"
#include "pc/customer.h"
#include "pc/damage.h"
#include "pc/font.h"
#include "pc/graphics.h"
#include "pc/ground_cache.h"
#include "pc/image.h"
#include "pc/node.h"
#include "pc/smoke.h"
#include "pc/solids.h"
#include "pc/sprite.h"
#include "pc/stage.h"
#include "pc/texture.h"
#include "pc/tracks.h"
#include "pc/vehicle_sound.h"
#include "pc/water.h"
#include "pc/world.h"

/* The loose bodies' pictures. */
enum {
    PC_DRIVE_CONE,
    PC_DRIVE_CRATE,
    PC_DRIVE_HEAVY_CRATE,
    PC_DRIVE_BOULDER,
    PC_DRIVE_PICTURES
};

/* Ground chunks along each side of the map. Odd: one is under the start. */
#define PC_GROUND_CHUNKS 29

#define PC_PERSON_PICTURES 3   /* PC_PERSON_ATLAS */
#define PC_TOWELS 3
#define PC_SEA_FRAMES 8        /* ground/sea.png and sea_1 to sea_7 */
#define PC_SEA_SQUARES 8       /* each way in a chunk */
#define PC_SEA_SQUARE (PC_CHUNK_PIXELS / PC_SEA_SQUARES) /* 40 px */

/* The ground, baked a little in each step around the camera. */
typedef struct PC_GROUND_PICTURE {
    PC_GRAPHICS *graphics; /* not owned; NULL until loaded */
    PC_IMAGE *sources[PC_PICTURES]; /* what art points into */
    int source_count;
    PC_GROUND_ART art;
    PC_GROUND_CACHE cache;
    PC_IMAGE *chunk;  /* the one being baked */
    PC_NEARBY nearby; /* what it is baked from */
    int budget;       /* left from the last step, or less than 0 */
    /* NULL if not baked, or failed; outer for all of the open sea */
    PC_TEXTURE *chunks[PC_GROUND_SLOTS];
    /*
     * The bridges and piers of a slot's chunk, whose picture has only what is
     * under them, and its squares with any, as in deep; or NULL.
     */
    PC_TEXTURE *decks[PC_GROUND_SLOTS];
    uint64_t deck_squares[PC_GROUND_SLOTS];
    PC_IMAGE *deck;     /* the ones being baked */
    uint64_t baked_deck;
    PC_TEXTURE *overview; /* all of it, small, where chunks is NULL */
    PC_TEXTURE *outer;    /* a chunk, for everything past the map: see above */
    /*
     * The open sea's loop: sea[0] is outer, the rest NULL if the level has no
     * sea or a picture is missing. plain is the open sea's chunk as baked.
     */
    PC_TEXTURE *sea[PC_SEA_FRAMES];
    PC_IMAGE *plain;
    int frame; /* of the loop, now */
    /*
     * Of each slot: a bit for each square of PC_SEA_SQUARE px, row by row,
     * that is bare open sea and moves with it; and the water's sprites.
     */
    uint64_t deep[PC_GROUND_SLOTS];
    PC_WATER_CHUNK water[PC_GROUND_SLOTS];
} PC_GROUND_PICTURE;

/* A body atlas's copies, each half of the one before. */
#define PC_CAR_LEVELS 4

/*
 * A kind of vehicle's atlases, of any size: pc_fleet has what a cell covers.
 * The shadow's cells have a fixed density instead.
 */
typedef struct PC_VEHICLE_ART {
    PC_TEXTURE *levels[PC_LOOKS][PC_CAR_LEVELS]; /* NULL without an atlas */
    PC_TEXTURE *shadow;                          /* or NULL */
    float shadow_width, shadow_height;           /* a cell's, world pixels */
} PC_VEHICLE_ART;

/* A boat picture's copies, each half of the one before. */
#define PC_BOAT_LEVELS 3

/* A kind of boat's pictures by heading, or a ship's or crane's: DESIGN.md. */
typedef struct PC_BOAT_ART {
    PC_TEXTURE *bodies[PC_BOAT_PAINTS][PC_BOAT_LEVELS]; /* or NULL */
    PC_TEXTURE *shadow;                                 /* or NULL */
    int columns, rows; /* of cells, in both */
} PC_BOAT_ART;

/* 16 headings of what stands on a curb; each may be NULL. */
typedef struct PC_POST_ART {
    PC_TEXTURE *post, *shadow;
} PC_POST_ART;

/*
 * The posts as solids, DESIGN.md "Posts as solids". lamps and signal say that
 * all that each needs is there: else the flat picture is drawn.
 */
typedef struct PC_POST_PARTS {
    PC_TEXTURE *faces, *lit;                      /* posts, posts_lit.png */
    PC_TEXTURE *lamp_shadows[2], *signal_shadow; /* or NULL */
    bool lamps, signal;
} PC_POST_PARTS;

/* PC_TREE_SHAPES cells in a row, mostly empty. */
typedef struct PC_TREE_PICTURE {
    PC_TEXTURE *texture;            /* or NULL */
    float left, top, right, bottom; /* of a cell, 0 to 1: all that shows */
} PC_TREE_PICTURE;

typedef struct PC_TREE_ART {
    PC_TREE_PICTURE canopy, base, shadow;
    PC_TREE_PICTURE faded; /* the canopy over the car, on the CPU renderer */
    /* If not NULL the tree has height, and base is its pot, one cell. */
    PC_TEXTURE *trunk;
} PC_TREE_ART;

/* A filling station's canopy, DESIGN.md. Each may be NULL. */
typedef struct PC_CANOPY_ART {
    PC_TEXTURE *roof, *base, *shadow;
    PC_TEXTURE *faded; /* the roof over the car, on the CPU renderer */
} PC_CANOPY_ART;

/* Copies of a building's pictures, each half of the one before. */
#define PC_BUILDING_LEVELS 3
/* A wall's, half as high alone: near the car it is seen almost edge on. */
#define PC_WALL_LEANS 5

/* A look's pictures, turned one way; all NULL if not loaded. */
typedef struct PC_BUILDING_ART {
    PC_TEXTURE *roof[PC_BUILDING_LEVELS], *awnings[PC_BUILDING_LEVELS];
    /* Of the sides of the world, as lit by its sun. */
    PC_TEXTURE *walls[PC_BUILDING_SIDES][PC_BUILDING_LEVELS][PC_WALL_LEANS];
} PC_BUILDING_ART;

/* The instrument's pictures, from assets/hud and assets/icons. */
typedef enum PC_HUD {
    PC_HUD_ZONES, /* first: it is in both versions */
    PC_HUD_SHUTTER,
    PC_HUD_NEEDLE,
    PC_HUD_MPH,
    PC_HUD_DIAL_FRAME, /* with the tachometer */
    PC_HUD_DIAL_POINTER,
    PC_HUD_DIAL_TACH,
    PC_HUD_SIGN_SAIL,
    PC_HUD_SIGN_SAIL_OFF,
    PC_HUD_SIGN_BULB,
    PC_HUD_SIGN_COOK,
    PC_HUD_SIGN_COOK_OFF,
    PC_HUD_FRAME, /* with the map */
    PC_HUD_NORTH,
    PC_HUD_WRENCH,
    PC_HUD_FUEL,
    PC_HUD_PLAYER,
    PC_HUD_POINTER,
    PC_HUD_DIGITS,     /* of the delivery's time, */
    PC_HUD_DIGITS_RED, /* and in its last seconds */
    PC_HUDS
} PC_HUD;

#define PC_MAX_POSTS 1024

/* Under the side of a pier or a bridge. */
typedef struct PC_POST {
    float at[2];   /* the deck's side */
    float foot[2]; /* of the post: a bridge's stand under it */
    int before;    /* the post that a beam joins it to, or -1 */
    bool concrete; /* a bridge's; else a wooden pier's */
    bool stands;   /* else only the beam is there: a clear span, or too near
                      the land */
    float depth;   /* of the beam there */
} PC_POST;

/* The instrument in the corner, sized for the window. */
typedef struct PC_INSTRUMENT {
    PC_IMAGE *sources[PC_HUDS];  /* all NULL without one of them */
    PC_TEXTURE *pictures[PC_HUDS];
    float scale;     /* of the 640 x 480 screen's pixels, or 0 */
    bool with_map;   /* the other version, not shown */
    bool miles;      /* mph and not km/h: the U key */
    PC_TEXTURE *map; /* the whole level, flat; NULL without with_map */
    /* Where the map shows a picture: garages and filling stations */
    struct {
        PC_VEC2 at;
        PC_HUD picture;
    } markers[PC_MAX_SERVICES];
    int marker_count;
} PC_INSTRUMENT;

/* The voices of PC_SOUND_MIX and what they play; all may be NULL. */
typedef struct PC_SOUND_DEVICE {
    PC_SAMPLE *samples[PC_SOUNDS];
    PC_VOICE *loops[PC_SOUND_LOOPS], *shots[PC_SHOT_VOICES];
    int playing[PC_SOUND_LOOPS]; /* the sample each was last given */
    uint32_t starts[PC_SOUND_LOOPS];
    bool sounding[PC_SOUND_LOOPS]; /* started and not told to stop */
} PC_SOUND_DEVICE;

/* The light on the walls of the coast, every 8 px, to the heights' far edge. */
#define PC_WALL_LIGHT_STEPS 5 /* to a cell of the heights */
#define PC_WALL_LIGHT_SIDE (PC_HEIGHT_SIDE * PC_WALL_LIGHT_STEPS + 1)

/* What a mark of the round says is there. */
typedef enum PC_STOP_MARK {
    PC_STOP_MARK_BASE,
    PC_STOP_MARK_DOOR,
    PC_STOP_MARK_BEACH,
    PC_STOP_MARK_PARK,
    PC_STOP_MARKS
} PC_STOP_MARK;

#define PC_START_PIECES 16 /* of assets/ui, that the start window shows */

/*
 * The window that the game opens with, where the courier is chosen, over the
 * street and with the world still (docs/plans/interface.md). Zeroed: closed,
 * and the woman.
 */
typedef struct PC_START {
    bool open; /* set before loading to have it */
    bool man;  /* the courier chosen */
    PC_IMAGE *pieces[PC_START_PIECES];
    PC_FONT *fonts[3]; /* of the dark plate, of lit keys and of cream keys */
    /* Composed again when what it was composed for changes. */
    PC_TEXTURE *frame, *title;
    int width, height; /* of the window */
    bool framed_man;
} PC_START;

/* The windows of docs/plans/interface.md, over the courier's or the street. */
typedef enum PC_MENU_WINDOW {
    PC_MENU_NONE, /* closed: in play, or at the courier's window */
    PC_MENU_MAIN,
    PC_MENU_OPTIONS,
    PC_MENU_CONTROLS,
    PC_MENU_PAUSE,
    PC_MENU_QUIT
} PC_MENU_WINDOW;

#define PC_MENU_PIECES 48 /* of assets/ui, at most, that they show */
#define PC_MENU_LETTERS 12 /* fonts and colours of their words */

/* The window that is open, and the world is still behind it. Zeroed: none. */
typedef struct PC_MENU {
    PC_MENU_WINDOW window; /* set before loading to start in it */
    PC_MENU_WINDOW openers[4]; /* what back returns to */
    int focused[4]; /* and the entry that each was on */
    int depth;
    int focus;   /* of the window's entries */
    int scroll;  /* of the controls' rows */
    int row, side; /* theirs in focus, and which of its two keys */
    unsigned revision; /* of the bindings that the picture shows */
    int channel; /* whose volume the knob shows: master, engines, effects */
    int quieter[3]; /* their steps below 10 */
    bool quit_asked;
    /* Composed again when stale or for another size. */
    bool stale, fullscreen;
    PC_TEXTURE *picture;
    int width, height;
    PC_IMAGE *pieces[PC_MENU_PIECES]; /* loaded as they are first shown */
    PC_IMAGE *logo;                   /* reduced to the window's size */
    PC_IMAGE *mark;                   /* the studio's signature, the same */
    struct {
        PC_LETTERS *letters; /* loaded as they are first written */
        const char *font;
        PC_COLOR color;
    } letters[PC_MENU_LETTERS];
} PC_MENU;

/* The scene's state. Zero it once before loading (static storage is enough). */
/* What the courier carries: nothing, one box, two or three, more. */
#define PC_PILES 4

typedef struct PC_DRIVE_SCENE {
    PC_WORLD world;
    /*
     * What the player asked for since the last step, for the next one. It is
     * kept while a window is open, and done as play goes on; what is pressed
     * in a window is the window's, and never gets here.
     */
    PC_INPUT input;
    PC_CAMERA previous_view; /* world.view one step ago */
    PC_SMOKE smoke;
    PC_TRACKS tracks;
    PC_CUSTOMERS customers;
    PC_SOUND_MIX sound;
    PC_SOUND_DEVICE speakers;
    PC_NODE_ID bodies[PC_WORLD_BODY_COUNT];
    PC_NODE_ID parked[PC_MAX_PARKED];
    PC_NODE_ID traffic[PC_MAX_TRAFFIC];
    PC_NODE_ID car, sensor, sprite;

    /* Loaded; they outlive a restart of the scene */
    PC_TEXTURE *car_texture;
    PC_SPRITE car_sprite;
    PC_VEHICLE_ART fleet[PC_FLEET_KINDS];
    /* Each kind's other colours, without the shadow. */
    PC_VEHICLE_ART paints[PC_FLEET_KINDS][PC_PAINTS - 1];
    /* One cell of sprites/<name>_lights_a.png and _b, on duty; or NULL. */
    PC_TEXTURE *beacons[PC_FLEET_KINDS][2];
    PC_BOAT_ART boats[PC_BOAT_KINDS], crane;
    /* The cast's pictures, by PC_PERSON_KIND; or NULL. */
    PC_TEXTURE *person_art[PC_PERSON_KINDS][PC_PERSON_PICTURES];
    PC_TEXTURE *towels[PC_TOWELS]; /* or NULL */
    PC_TEXTURE *person_shadow; /* or NULL, as on the CPU renderer */
    /* The courier's: hands free, one box, the stack and the tower, each walk
     * and run; or NULL. */
    PC_TEXTURE *walker_art[PC_PILES][2];
    PC_TEXTURE *walker_shadow; /* as person_shadow */
    /* Getting in and out, person_courier_woman_van.png; or NULL. */
    PC_TEXTURE *walker_van;
    /* The delivery vehicles' doors: looks by level, and the shadow; or NULL. */
    PC_VEHICLE_ART doors[PC_FLEET_KINDS];
    PC_TEXTURE *smoke_texture; /* or NULL */
    PC_TEXTURE *spray_texture; /* or NULL */
    PC_TEXTURE *tracks_texture; /* or NULL */
    PC_TEXTURE *water_texture;  /* or NULL */
    PC_WATER_LIFE water;
    PC_POST_ART signal, lamps[2]; /* for the curb, for medians */
    PC_TEXTURE *lens_texture;     /* the signal's lit lamps, or NULL */
    PC_TREE_ART trees[PC_TREE_KINDS];
    PC_POST_PARTS post_parts;
    PC_CANOPY_ART canopy;
    PC_TEXTURE *item_art[PC_ITEM_KINDS], *item_shadows[PC_ITEM_KINDS];
    /* By quarters turned clockwise, those that the level uses. */
    PC_BUILDING_ART buildings[PC_DRAWN_LOOKS][4];
    PC_LEVEL level; /* no zones or roads until loaded */
    PC_ROAD_NETWORK roads;
    PC_GROUND_PICTURE ground;
    PC_TEXTURE *sand_texture; /* for the mounds, or NULL */
    int post_count; /* under the piers and bridges */
    PC_POST posts[PC_MAX_POSTS];
    PC_INSTRUMENT instrument;
    PC_START start;
    PC_MENU menu;
    /* The round's guide; each may be NULL. The fonts: ink, and its shadow. */
    PC_TEXTURE *mark_art[PC_STOP_MARKS], *arrow_art;
    PC_TEXTURE *mark_faded_art[PC_STOP_MARKS]; /* on the CPU renderer */
    /* How far each mark has faded, with the player in its ring. */
    uint8_t mark_faded[PC_MAX_PIZZAS];
    /* What goes over the arrow, and beside the counts: pizzas and money. */
    PC_TEXTURE *symbol_art[PC_STOP_MARKS], *count_art[2];
    /* The box that is thrown: 16 x 8 cells of its flight, or without them the
     * flat one. Each may be NULL. */
    PC_TEXTURE *flight_art, *toss_art;
    PC_TEXTURE *catch_art[PC_PERSON_KINDS]; /* the customers', or NULL */
    /*
     * At the pizzerias: the stack of boxes, a sheet of 4 x 4, and the oven, its
     * fire low and bright, with one lit lamp. Each may be NULL.
     */
    PC_TEXTURE *stack_art, *stack_shadow, *oven_art[2], *oven_shadow;
    PC_TEXTURE *lamp_art;
    PC_FONT *fonts[2];
    /* 255 in full light; what the buildings' shadows leave of it */
    uint8_t wall_light[PC_WALL_LIGHT_SIDE * PC_WALL_LIGHT_SIDE];
    PC_TEXTURE *body_textures[PC_DRIVE_PICTURES];
    PC_SPRITE body_sprites[PC_DRIVE_PICTURES];
    /* props/crate.png and heavy_crate.png, and the cone's; or NULL. */
    PC_TEXTURE *crate_art[2], *cone_stand, *cone_fall;
    PC_CONE cones[PC_WORLD_CONES]; /* which have fallen: a picture only */
    PC_AUDIO *audio; /* not owned; it and the next two may be NULL */
    PC_SAMPLE *boulder_sample;
    PC_VOICE *boulder_voice;
    bool muted;
} PC_DRIVE_SCENE;

/*
 * The M key mutes, R repairs every vehicle and B turns the water power-up on and
 * off, and F gets on a boat and off it, or out of the van and back in. Esc (27)
 * or p pauses. While a window is open (menu.window, or start.open) the world
 * waits and the keys are the window's. QUIT stops the stage.
 * PC_EVENT_SENSOR is pushed when world.sensor_hit changes.
 */
extern const PC_SCENE pc_drive_scene;

/*
 * Draws the car from an 8 x 8 atlas of its 64 headings (see DESIGN.md) instead
 * of its one picture. Loading does this with assets/sprites/delivery_a.png, if
 * there is one.
 */
bool pc_set_drive_car_atlas(PC_DRIVE_SCENE *scene, PC_GRAPHICS *g,
                            const PC_IMAGE *atlas);

/* For PC_APP.load and unload; state is a PC_DRIVE_SCENE. */
bool pc_load_drive_scene(void *state, PC_GRAPHICS *g, PC_AUDIO *audio);
void pc_unload_drive_scene(void *state);

#endif
