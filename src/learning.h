// Social learning (particle swarm optimisation).
//
// Every triangle remembers the best settings it has ever had. After a run it
// shifts its current settings a little towards
//   - its own best settings, and
//   - the best settings of the triangles it met during the run.
// Good ideas spread through the swarm from neighbour to neighbour.
#ifndef LEARNING_H
#define LEARNING_H

#include "brain.h"
#include "config.h"

typedef struct
{
    float velocity[GENE_COUNT]; // current direction of change
    Brain best;                 // best settings this triangle has had
    float bestScore;            // score they got (fades slowly)
    int lastWasBest;            // did the last run beat the best?
} Learner;

void learner_init(Learner *l, const Brain *start);

// Record this run's score for the brain that earned it.
void learner_record(Learner *l, const Brain *b, float score);

// Move b towards its own best and towards socialBest.
void learner_adapt(Learner *l, Brain *b, const Brain *socialBest, float inertia);

#endif
