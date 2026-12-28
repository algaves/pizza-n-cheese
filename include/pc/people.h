/*
 * The pedestrians: the pavements and crossings they walk, and the people.
 * A plain table like the props: not nodes or bodies, never in the solver.
 * World pixels, y down. No SDL. Design: docs/plans/pedestrians.md.
 */
#ifndef PC_PEOPLE_H
#define PC_PEOPLE_H

#include <stdbool.h>
#include <stdint.h>

#include "pc/camera.h"
#include "pc/damage.h"
#include "pc/level.h"
#include "pc/traffic.h"
#include "pc/types.h"

struct PC_WORLD; /* pc/world.h, which includes this */

/* PC_MAX_PEOPLE and PC_MAX_CAST are in pc/level.h. */
#define PC_MAX_WALKS 4096        /* pavement stretches and crossings */
#define PC_MAX_WALK_POINTS 32768 /* some 16 px apart */
#define PC_MAX_CORNERS 1280      /* 4 per junction, and boulevard medians */
#define PC_MAX_CROSSINGS 1280
#define PC_MAX_BUMPS 8           /* a step's, for sound and score later */
#define PC_WALK_STEP 16.0f       /* longest distance between two points */
#define PC_MAX_BEACH_SPOTS 2048  /* places for a towel */
#define PC_MAX_KITCHENS 64       /* where the cooks and couriers belong */
#define PC_NO_CORNER 0xFFFFu     /* a walk's dead end */

/* The rows of DESIGN.md's "People". */
typedef enum PC_PERSON_KIND {
    PC_PERSON_STUDENT,
    PC_PERSON_SUNHAT,
    PC_PERSON_SWIMMER,
    PC_PERSON_GROWER,
    PC_PERSON_PARASOL,
    PC_PERSON_KID,
    PC_PERSON_SHOPPER,
    PC_PERSON_SCARF,
    PC_PERSON_COURIER_MAN, /* and his picture with free hands, _free */
    PC_PERSON_COURIER_WOMAN,
    PC_PERSON_CHEF_MAN,
    PC_PERSON_CHEF_WOMAN,
    PC_PERSON_POLICE_MAN,
    PC_PERSON_POLICE_WOMAN,
    PC_PERSON_MEDIC_MAN,
    PC_PERSON_MEDIC_WOMAN,
    PC_PERSON_POSTAL_MAN,
    PC_PERSON_POSTAL_WOMAN,
    PC_PERSON_ONEPIECE,
    PC_PERSON_TRUNKS,
    PC_PERSON_TWOPIECE,
    PC_PERSON_STRAWHAT,
    PC_PERSON_KINDS
} PC_PERSON_KIND;

typedef enum PC_PERSON_ATLAS {
    PC_ATLAS_WALK,
    PC_ATLAS_RUN,
    PC_ATLAS_BEACH,
    PC_PERSON_ATLASES
} PC_PERSON_ATLAS;

/* What the picture shows; a state picks one. */
typedef enum PC_PERSON_MOVE {
    PC_MOVE_WALK,
    PC_MOVE_STAND,
    PC_MOVE_LOOK,
    PC_MOVE_LEAP,
    PC_MOVE_TUMBLE,
    PC_MOVE_RISE,
    PC_MOVE_RUN,
    PC_MOVE_TREAD, /* these are the bathers' */
    PC_MOVE_CRAWL,
    PC_MOVE_HUNCH, /* sitting over the knees */
    PC_MOVE_SIT,   /* back on the hands */
    PC_MOVE_LIE,   /* on the back */
    PC_MOVE_PRONE, /* on the front */
    PC_PERSON_MOVES
} PC_PERSON_MOVE;

typedef enum PC_PERSON_STATE {
    PC_PERSON_WALKING,
    PC_PERSON_STANDING,
    PC_PERSON_WAITING,
    PC_PERSON_CROSSING,
    PC_PERSON_WARY,
    PC_PERSON_FLEEING,
    PC_PERSON_LEAPING,
    PC_PERSON_FALLEN,
    PC_PERSON_RISING,
    PC_PERSON_RETURNING,
    PC_PERSON_SUNNING, /* these are the bathers': on the towel, */
    PC_PERSON_ROAMING, /* on foot, */
    PC_PERSON_SWIMMING
} PC_PERSON_STATE;

/* pc_people[kind]: DESIGN.md's numbers, px and px/s. */
typedef struct PC_PERSON_LOOK {
    const char *name; /* sprites/person_<name>[_run|_beach].png */
    float radius, walk_speed, walk_advance, run_speed, run_advance;
    uint8_t atlases; /* a bit per PC_PERSON_ATLAS that exists */
} PC_PERSON_LOOK;

extern const PC_PERSON_LOOK pc_people[PC_PERSON_KINDS];

/* pc_person_moves[move]: the columns of an atlas. */
typedef struct PC_MOVE_FRAMES {
    uint8_t atlas, first, count;
    bool by_distance, loops;
    float seconds[6], travel[6]; /* per frame, when not by distance */
} PC_MOVE_FRAMES;

extern const PC_MOVE_FRAMES pc_person_moves[PC_PERSON_MOVES];

typedef struct PC_PERSON_FRAME {
    PC_PERSON_ATLAS atlas;
    int column;
    float lift; /* px the shadow lies farther south east, in the air */
} PC_PERSON_FRAME;

/* Where a bather is going. */
typedef enum PC_ERRAND {
    PC_ERRAND_HOME, /* to its towel */
    PC_ERRAND_SWIM,
    PC_ERRAND_STROLL,
    PC_ERRAND_STAY /* nowhere */
} PC_ERRAND;

typedef struct PC_PERSON {
    bool alive;
    uint8_t kind, state, move;
    int8_t way, flee_side;
    uint8_t lane;            /* how far to its right it walks, 0 to 3 */
    uint8_t pace;            /* px/s while it is behind another, or 0 */
    uint8_t blocked;         /* steps that it has got no farther */
    PC_VEC2 place, before;   /* this step's and the last: drawing blends them */
    float heading, distance; /* degrees clockwise from east; px in this move */
    uint16_t walk, next;     /* its stretch, and the one after */
    float along, aside;      /* on it, and lateral px */
    uint16_t steps, wary;    /* in this state; since the last threat */
    PC_HIT_REF threat;
    PC_VEC2 pushed;
    uint32_t random;
    /* A bather's, in the place of a walk: */
    uint8_t errand;
    uint8_t laps;  /* that it still swims */
    int8_t round;  /* the side on which it goes round something, or 0 */
    uint16_t spot; /* of its towel, in PC_BEACH.spots */
    uint16_t left; /* steps that it goes on with what it does */
    PC_VEC2 goal;
} PC_PERSON;

/* A pavement stretch or a crossing: a polyline. */
typedef struct PC_WALK {
    uint16_t first, count; /* into points */
    uint16_t ends[2];      /* corners at its start and end, or PC_NO_CORNER */
    int16_t crossing;      /* into crossings; -1 on a pavement */
    float length;
} PC_WALK;

/* Where walks meet. */
typedef struct PC_CORNER {
    PC_VEC2 at;
    uint8_t count;
    uint16_t walks[4];
} PC_CORNER;

/* The part of a crossing that never changes. */
typedef struct PC_CROSSING {
    uint16_t walk;
    int16_t junction, controller; /* -1 without lights */
    int8_t phase;    /* PC_PHASE of the road it crosses; -1 without lights */
    uint64_t turns;  /* bits: the junction's turns that drive over it */
    /* lanes[0]: first of those that end at it; lanes[1]: that start after. */
    uint16_t lanes[2], lane_count[2];
} PC_CROSSING;

typedef struct PC_CROSSING_USE {
    uint8_t on; /* people on it */
    uint32_t wanted, refused, closed;
} PC_CROSSING_USE;

/* About half a MiB. */
typedef struct PC_WALK_MAP {
    const char *full; /* what did not fit, or NULL */
    int walk_count, point_count, corner_count, crossing_count;
    PC_WALK walks[PC_MAX_WALKS];
    PC_VEC2 points[PC_MAX_WALK_POINTS];
    /* Pixels beside each point that are clear too, left and right of the way. */
    uint8_t room[PC_MAX_WALK_POINTS][2];
    /* How many people each point draws, in percent of a city's pavement. */
    uint8_t weight[PC_MAX_WALK_POINTS];
    PC_CORNER corners[PC_MAX_CORNERS];
    PC_CROSSING crossings[PC_MAX_CROSSINGS]; /* by junction */
    uint16_t junction_first[PC_MAX_JUNCTIONS + 1];
} PC_WALK_MAP;

/* A place for a towel. */
typedef struct PC_BEACH_SPOT {
    PC_VEC2 at, way; /* unit, to the water */
    float heading;   /* of who lies there: the feet, near that way */
    float out;       /* px along the way to where one swims */
} PC_BEACH_SPOT;

/* The sand under the walls, clear of ramps, roads, piers and what stands. */
typedef struct PC_BEACH {
    int count;
    PC_BEACH_SPOT spots[PC_MAX_BEACH_SPOTS];
} PC_BEACH;

/*
 * Those of the cast who have pictures of the beach live there alone, and all
 * others beside the roads.
 */
typedef struct PC_PEOPLE {
    PC_WALK_MAP map;
    PC_BEACH beach; /* empty without bathers in the cast */
    int kitchen_count;
    PC_VEC2 kitchens[PC_MAX_KITCHENS];
    int wanted, count, cast_count;
    int target, recount; /* walkers that where the camera is calls for */
    int walker_count;          /* the first so many of the cast walk, */
    uint8_t cast[PC_MAX_CAST]; /* PC_PERSON_KIND; the others are bathers */
    PC_PERSON all[PC_MAX_PEOPLE];
    PC_CROSSING_USE use[PC_MAX_CROSSINGS];
    int bump_count;
    struct {
        int16_t person;
        PC_HIT_REF by;
        float speed;
    } bumps[PC_MAX_BUMPS];
} PC_PEOPLE;

/*
 * The pavements and crossings of the roads, clear of what stands in the world,
 * which must be complete and indexed. Junction i is the traffic map's, if it
 * has one; without it, crossings have no lights and no turns. False, with
 * map->full set, if something does not fit: then the map lacks some of it.
 */
bool pc_build_walk_map(PC_WALK_MAP *map, const PC_LEVEL *level,
                       const PC_ROAD_NETWORK *network,
                       const struct PC_WORLD *world);

/* The point at a distance along a walk, and its unit direction. */
void pc_get_walk_point(const PC_WALK_MAP *map, int walk, float along,
                       PC_VEC2 point, PC_VEC2 way);

/* What the picture shows; the drawing derives the row from the heading. */
PC_PERSON_FRAME pc_get_person_frame(const PC_PERSON *p);

/* True if it lives on the beach. */
static inline bool pc_is_bather(const PC_PERSON *p)
{
    return (pc_people[p->kind].atlases & (1u << PC_ATLAS_BEACH)) != 0;
}

/* px from the camera: nothing appears or goes nearer. */
float pc_get_people_sight(const PC_CAMERA *view);

#endif
