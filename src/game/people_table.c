/* DESIGN.md's numbers for each kind of person and each move. */
#include "pc/people.h"

#define WALK (1u << PC_ATLAS_WALK)
#define RUN (1u << PC_ATLAS_RUN)
#define BEACH (1u << PC_ATLAS_BEACH)
/* A kind without a run atlas runs with its walk's frames. */
#define NO_RUN(name, speed) {name, 4.0f, speed, 2.5f, 44.0f, 2.5f, WALK}

const PC_PERSON_LOOK pc_people[PC_PERSON_KINDS] = {
    {"student", 4.0f, 16.0f, 2.5f, 48.0f, 4.6f, WALK | RUN},
    {"sunhat", 4.0f, 16.0f, 2.5f, 40.0f, 4.0f, WALK | RUN},
    {"swimmer", 4.0f, 16.0f, 2.5f, 50.0f, 4.8f, WALK | RUN | BEACH},
    {"grower", 4.0f, 16.0f, 2.5f, 38.0f, 3.9f, WALK | RUN},
    {"parasol", 4.0f, 12.0f, 2.5f, 26.0f, 2.9f, WALK | RUN},
    {"kid", 3.0f, 18.0f, 2.05f, 44.0f, 3.8f, WALK | RUN},
    {"shopper", 4.0f, 12.0f, 2.5f, 30.0f, 3.3f, WALK | RUN},
    {"scarf", 4.0f, 16.0f, 2.5f, 48.0f, 4.6f, WALK | RUN},
    {"courier_man", 4.0f, 18.0f, 2.5f, 38.0f, 3.7f, WALK | RUN},
    {"courier_woman", 4.0f, 18.0f, 2.5f, 48.0f, 4.4f, WALK | RUN},
    {"chef_man", 4.0f, 13.0f, 2.5f, 28.0f, 3.2f, WALK | RUN},
    {"chef_woman", 4.0f, 16.0f, 2.5f, 42.0f, 4.0f, WALK | RUN},
    {"police_man", 4.0f, 16.0f, 2.5f, 52.0f, 4.6f, WALK | RUN},
    {"police_woman", 4.0f, 16.0f, 2.5f, 48.0f, 4.5f, WALK | RUN},
    {"medic_man", 4.0f, 16.0f, 2.5f, 47.0f, 4.3f, WALK | RUN},
    {"medic_woman", 4.0f, 20.0f, 2.5f, 52.0f, 4.6f, WALK | RUN},
    {"postal_man", 4.0f, 13.0f, 2.5f, 28.0f, 3.2f, WALK | RUN},
    {"postal_woman", 4.0f, 16.0f, 2.5f, 45.0f, 4.3f, WALK | RUN},
    {"onepiece", 4.0f, 16.0f, 2.5f, 42.0f, 4.0f, WALK | RUN | BEACH},
    {"trunks", 4.0f, 16.0f, 2.5f, 54.0f, 4.9f, WALK | RUN | BEACH},
    {"twopiece", 4.0f, 16.0f, 2.5f, 54.0f, 4.9f, WALK | RUN | BEACH},
    {"strawhat", 4.0f, 16.0f, 2.5f, 32.0f, 3.5f, WALK | RUN | BEACH},
};

/* atlas, first column, count, by distance, loops, seconds, travel in px */
const PC_MOVE_FRAMES pc_person_moves[PC_PERSON_MOVES] = {
    [PC_MOVE_WALK] = {PC_ATLAS_WALK, 0, 8, true, true, {0}, {0}},
    [PC_MOVE_STAND] = {PC_ATLAS_WALK, 8, 1, false, false, {2.0f}, {0}},
    [PC_MOVE_LOOK] = {PC_ATLAS_WALK, 9, 1, false, false, {0.8f}, {0}},
    [PC_MOVE_LEAP] = {PC_ATLAS_WALK, 10, 3, false, false,
                      {0.08f, 0.24f, 0.15f}, {3.0f, 13.0f, 2.0f}},
    [PC_MOVE_TUMBLE] = {PC_ATLAS_WALK, 13, 3, false, false,
                        {0.12f, 0.5f, 0.7f}, {6.0f, 8.0f, 0.0f}},
    [PC_MOVE_RISE] = {PC_ATLAS_WALK, 12, 1, false, false, {0.15f}, {0}},
    [PC_MOVE_RUN] = {PC_ATLAS_RUN, 0, 8, true, true, {0}, {0}},
    [PC_MOVE_TREAD] = {PC_ATLAS_BEACH, 0, 4, false, true,
                       {0.3f, 0.3f, 0.3f, 0.3f}, {0}},
    [PC_MOVE_CRAWL] = {PC_ATLAS_BEACH, 4, 6, true, true, {0}, {0}},
    [PC_MOVE_HUNCH] = {PC_ATLAS_BEACH, 15, 1, false, false, {0.4f}, {0}},
    [PC_MOVE_SIT] = {PC_ATLAS_BEACH, 14, 1, false, false, {0.4f}, {0}},
    [PC_MOVE_LIE] = {PC_ATLAS_BEACH, 10, 2, false, true, {3.0f, 1.1f}, {0}},
    [PC_MOVE_PRONE] = {PC_ATLAS_BEACH, 12, 2, false, true, {3.4f, 1.2f}, {0}},
};
