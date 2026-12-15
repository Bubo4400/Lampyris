// A triangle's "brain": a handful of steering behaviours, each with a learned
// strength, plus a learned route plan. It never knows where B is: everything
// it reacts to comes from its 60 degree cone and its own compass.
#ifndef BRAIN_H
#define BRAIN_H

#include "config.h"

typedef enum
{
    G_SEPARATION,  // turn away from triangles that are too close
    G_SEP_DIST,    // how close is "too close"
    G_ALIGNMENT,   // turn to fly the same way as visible neighbours
    G_COHESION,    // turn towards visible neighbours further away
    G_ROUTE,       // how strongly to follow its route plan
    G_WALL,        // turn away from walls
    G_SIDE,        // which way to turn when something is dead ahead
    G_WANDER,      // random wandering (exploration)
    G_SPEED,       // cruising speed
    G_BRAKE,       // slow down when something is ahead
    G_WALL_LOOK,   // how far ahead walls start to matter
    G_ROUTE_FIRST, // route plan: heading for each segment of the run
    GENE_COUNT = G_ROUTE_FIRST + ROUTE_STEPS
} GeneId;

// Settings are stored scaled to 0..1 so learning treats them all alike.
typedef struct
{
    float g[GENE_COUNT];
} Brain;

typedef struct
{
    float rel;         // angle to it, relative to my nose (radians)
    float dist;        // centre distance
    float headingDiff; // its heading minus mine (radians)
} Neighbour;

typedef struct
{
    float wallRay[NUM_RAYS]; // distance to wall along each ray
    Neighbour nb[MAX_NEIGHBOURS];
    int nbCount;
    float heading; // own compass heading (radians)
    float time;    // seconds since the run started
    float wander;  // smooth random value in about -1..1
} Perception;

const char *brain_gene_name(int gene);
int brain_gene_is_heading(int gene);
float brain_value(const Brain *b, int gene); // real value from the 0..1 setting
void brain_randomize(Brain *b);
void brain_decide(const Brain *b, const Perception *p, float *turn, float *speed);

#endif
