/* Contact points between bodies and the impulse solver. */
#ifndef PC_CONTACT_H
#define PC_CONTACT_H

#include <stdbool.h>

#include "pc/types.h"

#define PC_MAX_CONTACTS 128

typedef struct PC_CONTACT {
    int a; /* indices into the body array */
    int b;
    /*
     * Unit, from a toward b. Usually opposite to the vector
     * pc_collide_polygons(a, b) returns; on some deep overlaps that vector
     * points the long way out, and the sign is corrected here.
     */
    PC_VEC2 normal;
    int count;      /* 1 or 2 points */
    PC_VEC2 points[2]; /* world pixels, on b's surface */
    float depth[2]; /* pixels of overlap */
} PC_CONTACT;

/*
 * Fills everything but a and b (left 0 and 1). Returns false without overlap.
 */
bool pc_collide_bodies(const PC_BODY *a, const PC_BODY *b,
                       PC_CONTACT *contact);

/*
 * All touching pairs with at least one dynamic body, in index order with
 * a < b, up to max: the last bodies lose theirs first. Returns how many.
 */
int pc_find_contacts(const PC_BODY *bodies, int count, PC_CONTACT *contacts,
                     int max);

/*
 * Impulses with restitution (the larger of both bodies', applied only above a
 * closing speed of 0.5 m/s, hence pixels_per_meter) and Coulomb friction
 * sqrt(fa * fb), then a correction of the overlap split by inverse_mass.
 * A light body squeezed between much heavier ones can be crushed: keep mass
 * ratios below about 80 to 1.
 * Static and kinematic bodies never move, but a kinematic body's velocity
 * counts. Contacts past PC_MAX_CONTACTS are ignored. Changes velocities, angular velocities and positions.
 */
void pc_solve_contacts(PC_BODY *bodies, const PC_CONTACT *contacts, int count,
                       float pixels_per_meter);

/*
 * As pc_solve_contacts. impulses, unless NULL, has count rows and gets each
 * point's total normal impulse in kg px/s; 0 for points that do not exist and
 * contacts that are ignored or between bodies that cannot move.
 */
void pc_solve_contacts_measured(PC_BODY *bodies, const PC_CONTACT *contacts,
                                int count, float pixels_per_meter,
                                float (*impulses)[2]);

#endif
