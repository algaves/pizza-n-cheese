/*
 * What is heard of the vehicles and the water (docs/plans/audio.md): which
 * sample each voice plays, how loud and at what pitch. A picture of the world,
 * made after each step: it reads and changes nothing in it. No SDL.
 */
#ifndef PC_VEHICLE_SOUND_H
#define PC_VEHICLE_SOUND_H

#include <stdbool.h>
#include <stdint.h>

#include "pc/controls.h"
#include "pc/tracks.h"
#include "pc/tyre_slip.h"
#include "pc/world.h"

/* The files of assets/sounds; variants of one sound follow each other. */
typedef enum PC_SOUND {
    PC_SOUND_ENGINE_IDLE, /* the van's seven, in this order */
    PC_SOUND_ENGINE_LOW,
    PC_SOUND_ENGINE_MID,
    PC_SOUND_ENGINE_HIGH,
    PC_SOUND_ENGINE_TOP,
    PC_SOUND_ENGINE_OFF_LOW,
    PC_SOUND_ENGINE_OFF_HIGH,
    PC_SOUND_ENGINE_CAR,
    PC_SOUND_ENGINE_DIESEL,
    PC_SOUND_ENGINE_RATTLE,
    PC_SOUND_TYRE_ROLL,
    PC_SOUND_TYRE_SQUEAL,
    PC_SOUND_TYRE_GRAVEL,
    PC_SOUND_TYRE_DIRT = PC_SOUND_TYRE_GRAVEL + 3,
    PC_SOUND_TYRE_SOFT = PC_SOUND_TYRE_DIRT + 3,
    PC_SOUND_TYRE_SPLASH,
    PC_SOUND_SCRAPE,
    PC_SOUND_CRASH_LIGHT,
    PC_SOUND_CRASH_MEDIUM = PC_SOUND_CRASH_LIGHT + 3,
    PC_SOUND_CRASH_HEAVY = PC_SOUND_CRASH_MEDIUM + 3,
    PC_SOUND_THUD_WALL = PC_SOUND_CRASH_HEAVY + 2,
    PC_SOUND_THUD_TREE = PC_SOUND_THUD_WALL + 2,
    PC_SOUND_KNOCK_PROP = PC_SOUND_THUD_TREE + 2,
    PC_SOUND_GLASS = PC_SOUND_KNOCK_PROP + 2,
    PC_SOUND_FALL_GROUND = PC_SOUND_GLASS + 2,
    PC_SOUND_FALL_SAND = PC_SOUND_FALL_GROUND + 2,
    PC_SOUND_WATER_LIGHT = PC_SOUND_FALL_SAND + 2,
    PC_SOUND_WATER_HEAVY = PC_SOUND_WATER_LIGHT + 2,
    PC_SOUND_WAKE = PC_SOUND_WATER_HEAVY + 3,
    PC_SOUND_BUBBLES,
    PC_SOUND_HORN_VAN_1,
    PC_SOUND_HORN_VAN_2,
    PC_SOUND_HORN_VAN_3,
    PC_SOUND_HORN_CAR,
    PC_SOUND_HORN_DIESEL,
    PC_SOUND_HORN_BOAT, /* for the boats, which cannot be driven yet */
    PC_SOUND_SEA_OPEN,
    PC_SOUND_SEA_SHORE,
    PC_SOUND_SIREN_AMBULANCE,
    PC_SOUND_SIREN_FIRE,
    PC_SOUND_SIREN_POLICE,
    PC_SOUND_HORN_FIRE,
    PC_SOUND_ENGINE_START, /* by the van: a to d */
    PC_SOUND_ENGINE_STOP = PC_SOUND_ENGINE_START + 4,
    PC_SOUND_DOOR_OPEN = PC_SOUND_ENGINE_STOP + 4,
    PC_SOUND_DOOR_CLOSE,
    PC_SOUND_PIZZA_LOAD,
    PC_SOUND_PIZZA_DELIVER,
    PC_SOUND_PIZZA_LOST = PC_SOUND_PIZZA_DELIVER + 2,
    PC_SOUND_PIZZA_LOST_SEA = PC_SOUND_PIZZA_LOST + 2,
    PC_SOUND_PIZZA_LATE,
    PC_SOUND_DOORBELL,  /* a pizza handed over at a door, */
    PC_SOUND_HAND_BELL, /* or on the beach */
    PC_SOUND_PIZZA_TOSS, /* the box leaves the van */
    PC_SOUNDS
} PC_SOUND;

/* The file's name, without its folder and ".ogg"; and its length, s. */
const char *pc_get_sound_name(PC_SOUND sound);
float pc_get_sound_length(PC_SOUND sound); /* one-shots alone; else 0 */

/* The horn of a kind of vehicle, and in pitch how it is played. */
PC_SOUND pc_get_horn(PC_FLEET_KIND kind, float *pitch);

/* --- The virtual engine: a speed and gears, for the sound only --- */

typedef struct PC_ENGINE_SOUND {
    float rpm, load, target;
    float shift, rough; /* seconds left */
    int gear;           /* -1, 1 to 4 */
    uint32_t random;    /* its own: the same drive sounds the same */
} PC_ENGINE_SOUND;

#define PC_VAN_LOOPS 7

void pc_init_engine_sound(PC_ENGINE_SOUND *e, uint32_t seed);
/*
 * One step of PC_STEP_MS: f is the forward speed in m/s, grip the terrain's
 * under the rear axle, damage the engine's. Airborne, the wheels turn free.
 */
void pc_step_engine_sound(PC_ENGINE_SOUND *e, float f, float throttle,
                          float grip, float damage, bool airborne);
/* The load that is heard: less just after a change of gear. */
float pc_get_engine_load(const PC_ENGINE_SOUND *e);
/*
 * The gains of the van's loops as the plan mixes them, before its -6 dB; and
 * what every loop's pitch (rpm / made at) is times.
 */
void pc_get_engine_gains(const PC_ENGINE_SOUND *e, float gains[PC_VAN_LOOPS]);
float pc_get_engine_detune(const PC_ENGINE_SOUND *e, float damage);
/* Times the gain, for a misfire. */
float pc_get_engine_misfire(const PC_ENGINE_SOUND *e);

/* --- The tyres --- */

typedef struct PC_TYRE_VOICE {
    PC_SOUND slip;   /* the first of its variants */
    int variants;    /* 1 or 3 */
    float slip_gain, slip_pitch;
    float roll_gain, roll_pitch; /* a second voice, of hard ground and ice */
} PC_TYRE_VOICE;

/* slip and speed in m/s; braking: the wheels are braking. */
void pc_get_tyre_voice(PC_TYRE_GROUND ground, float slip, float speed,
                       bool braking, PC_TYRE_VOICE *out);

/* Which of three stones or clods: one for each time the wheels come on. */
typedef struct PC_TYRE_VARIANTS {
    int chosen[2]; /* gravel and dirt, + 1; 0: never yet */
    int away[2];   /* steps off that ground */
} PC_TYRE_VARIANTS;

/* --- The mix --- */

/* The voices that loop: their places in PC_SOUND_MIX.loops. */
enum {
    PC_LOOP_ENGINE, /* PC_VAN_LOOPS of them */
    PC_LOOP_RATTLE = PC_LOOP_ENGINE + PC_VAN_LOOPS,
    PC_LOOP_ROLL,
    PC_LOOP_SLIP,
    PC_LOOP_SCRAPE,
    PC_LOOP_WATER, /* wake or sink_bubbles */
    PC_LOOP_SEA_SHORE,
    PC_LOOP_SEA_OPEN,
    PC_LOOP_HORN,
    PC_LOOP_TRAFFIC_HORN,
    PC_LOOP_TRAFFIC_ENGINE, /* PC_TRAFFIC_ENGINES of them */
    PC_LOOP_TRAFFIC_TYRES = PC_LOOP_TRAFFIC_ENGINE + 4,
    PC_LOOP_SIREN, /* PC_SIRENS; the second also plays the air horn */
    PC_SOUND_LOOPS = PC_LOOP_SIREN + 2
};

#define PC_TRAFFIC_ENGINES 4
#define PC_SIRENS 2
#define PC_CRASH_VOICES 3
/* The one-shot voices after the crashes': a new sound replaces the last. */
enum {
    PC_VOICE_ENGINE = PC_CRASH_VOICES,
    PC_VOICE_DOOR, /* apart: a door moves as the engine stops or starts */
    PC_VOICE_PIZZA,
    PC_VOICE_BELL, /* over the pizza's own sound */
    PC_SHOT_VOICES
};
#define PC_SOUND_QUEUE 8
#define PC_SOUND_PAIRS 16

typedef struct PC_SOUND_SLOT {
    int sample; /* PC_SOUND, or -1 */
    float gain, pitch;
    bool placed;
    PC_VEC2 at;
    bool on;         /* the horns: sounding, */
    uint32_t starts; /* and how often they have begun */
} PC_SOUND_SLOT;

typedef struct PC_SOUND_SHOT {
    PC_SOUND sample;
    int voice; /* 0 to PC_SHOT_VOICES - 1 */
    float gain, pitch;
    bool placed;
    PC_VEC2 at;
} PC_SOUND_SHOT;

/* A loop's gain before it reaches its voice. */
typedef struct PC_SOUND_LEVEL {
    float gain; /* smoothed */
    float fade; /* 0 to 1, down while the sample changes */
} PC_SOUND_LEVEL;

typedef struct PC_SOUND_PAIR {
    PC_HIT_REF a, b;
    float severity; /* that sounded */
    int age, quiet; /* steps since it sounded, and since its last hit */
    bool used, louder; /* louder: the one louder hit has been heard */
} PC_SOUND_PAIR;

typedef struct PC_CRASH_VOICE {
    float left, gain; /* seconds, and how loud */
    bool player;
} PC_CRASH_VOICE;

typedef struct PC_TRAFFIC_ENGINE {
    int vehicle, wanted; /* of the traffic, + 1; 0: nobody */
    float fade;
    PC_ENGINE_SOUND engine;
} PC_TRAFFIC_ENGINE;

/* What one of the traffic that the player keeps waiting does. */
typedef struct PC_HORN_WAIT {
    int stage; /* patterns sounded */
    int steps; /* to the next */
} PC_HORN_WAIT;

/* A siren, which outlives for a moment its vehicle's duty. */
typedef struct PC_SIREN {
    int vehicle; /* of the traffic, + 1; 0: nobody */
    PC_SOUND sample;
    float gain, trim, fade;
} PC_SIREN;

typedef struct PC_SOUND_MIX {
    PC_SOUND_SLOT loops[PC_SOUND_LOOPS];
    int shot_count; /* who plays them sets it to 0 */
    PC_SOUND_SHOT shots[PC_SOUND_QUEUE];

    uint32_t step, random;
    PC_SOUND_LEVEL levels[PC_SOUND_LOOPS];
    PC_ENGINE_SOUND engine;
    float duck; /* 1 lowers the player's engine and tyres */
    /* Tyres */
    PC_TYRE_VARIANTS tyres, traffic_tyres;
    /* Crashes */
    PC_CRASH_VOICE crashes[PC_CRASH_VOICES];
    PC_SOUND_PAIR pairs[PC_SOUND_PAIRS];
    int crash_wait; /* steps to the next new one */
    int last[PC_SOUNDS]; /* by the first of a family: its variant + 1 */
    bool wrecked[PC_DAMAGE_ZONES];
    float scrape_left, scrape_gain, scrape_pitch;
    /* Horns */
    int horn_hold;
    bool horn_down, horn_mute;
    PC_HORN_WAIT waits[PC_MAX_TRAFFIC];
    int honker, taps, tap_on, tap_off, tap_length, horn_gap;
    /* Traffic engines */
    PC_TRAFFIC_ENGINE traffic[PC_TRAFFIC_ENGINES];
    /* Sirens */
    PC_SIREN sirens[PC_SIRENS];
    int blast, blast_length; /* steps into the air horn's pattern; 0: silent */
    int blast_rest;          /* steps until it may start again */
    bool blast_again;        /* the last one did not help */
    /* Falls and water */
    bool aloft, soaked, wet;
    float car_vz;
    int low, water_wait, sinking;
    bool plunged[PC_MAX_TRAFFIC]; /* in the sea, in the last step */
    float shore, open, shore_pitch; /* where the sea's gains go */
    /* Getting out and in; the pizzas */
    int seat, seat_age; /* 0 unknown, 1 in, 2 on foot; steps since */
    int door;           /* PC_WALKER.door, as it was */
    int lost_wait;      /* steps to the sound of a loss */
    bool driven;        /* the throttle, since getting in */
} PC_SOUND_MIX;

/* Silent, the engine at rest. */
void pc_init_sound_mix(PC_SOUND_MIX *m);
/*
 * After pc_step_world and pc_step_tracks, which it only reads; input is what
 * the step was given.
 */
void pc_step_sound_mix(PC_SOUND_MIX *m, const PC_WORLD *w,
                       const PC_TRACKS *tracks, const PC_CONTROLS *input);

#endif
