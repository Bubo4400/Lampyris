// "Standard AI" mode: a small neural network brain per triangle, trained by a
// genetic algorithm (keep the best, breed the rest from top scorers, mutate).
// It gets the same senses as the swarm mode: 60 degree cone, compass, clock.
// It never senses B.
#ifndef NEURAL_H
#define NEURAL_H

#include "brain.h"
#include "config.h"

// inputs: NUM_RAYS wall sensors, NUM_RAYS triangle sensors, neighbours' average
//         heading difference, compass (cos, sin), clock, own speed,
//         2 memory values, bias
#define NN_IN (NUM_RAYS * 2 + 1 + 2 + 1 + 1 + 2 + 1)
#define NN_HIDDEN 12
#define NN_OUT 4 // turn, throttle, memory0, memory1
#define NN_WEIGHTS (NN_IN * NN_HIDDEN + (NN_HIDDEN + 1) * NN_OUT)

typedef struct
{
    float w[NN_WEIGHTS];
} Net;

void net_randomize(Net *n);
void net_mutate(Net *n, float rate, float strength);
void net_crossover(const Net *a, const Net *b, Net *child);

// Decide turn (rad/s) and speed (px/s) from what the triangle perceives.
// mem holds 2 values the network carries from one step to the next.
void net_decide(const Net *n, const Perception *p, float speedNow, float mem[2], float *turn, float *speed);

#endif
