// The swarm: triangles, their senses, physics, scoring and learning.
#ifndef SWARM_H
#define SWARM_H

#include "brain.h"
#include "config.h"
#include "learning.h"
#include "map.h"
#include "neural.h"
#include "rng.h"
#include "raylib.h"

typedef enum
{
    MODE_SWARM,  // swarm rules + route plan, social learning (particle swarm)
    MODE_NEURAL, // "standard AI": neural network + genetic algorithm
    MODE_COUNT
} LearnMode;

typedef struct
{
    Vector2 pos;
    float angle;
    float speed;
    float wander;
    float mem[2]; // neural mode memory
    int active;   // still running (has not reached B)
    int finished; // reached B
    int following; // right now tailing another triangle
    int launched;  // has left the start circle (only then does it collide with others)
    int slow;      // among the slowest at the end of the run (penalised)
    float finishTime;
    float startDistance; // path distance to B at the start of the run
    float followTime; // seconds spent tailing someone
    float alignSum;   // sum of "same direction as neighbours" (-1..1) over steps
    int alignSteps;
    float score;
    float wallRay[NUM_RAYS]; // last sensor readings, kept for drawing
} Agent;

typedef struct
{
    Agent agents[SWARM_SIZE];
    Brain brains[SWARM_SIZE];
    Learner learners[SWARM_SIZE];
    Net nets[SWARM_SIZE];
    LearnMode mode;
    int allowOverlap; // 1 = triangles may pass through each other (walls still solid)
    Rng simRng; // randomness inside a run (reseeded each run if FIXED_CONDITIONS)
    unsigned char met[SWARM_SIZE][SWARM_SIZE]; // met[i][j]: i saw j this run

    int generation;
    float time;      // seconds into the current run
    float timeLimit; // seconds per run
    int steps;

    // live stats for the current run
    float polarization; // 0 = all directions, 1 = everyone the same way
    float polarizationSum;
    float followingNow; // fraction tailing someone right now

    // stats of the last run
    int lastArrived;
    float lastFirstTime; // -1 if nobody arrived
    float lastAvgTime;   // average time of those who arrived
    float lastPolarization;
    float lastFollowing;
    float lastAvgScore;
    float lastTopTime;      // average time of the fastest 10% (non-arrivals = time limit)
    float bestTopTime;      // best (lowest) lastTopTime so far
    float fastestPossible;  // theoretical best: shortest route at top speed
    const char *fastestFor; // map it was computed for
    float bestTimeEver; // -1 if never reached

    // one entry per finished epoch (run)
    float historyArrived[HISTORY_LEN]; // fraction 0..1
    float historyPolar[HISTORY_LEN];   // fraction 0..1
    float historyFollow[HISTORY_LEN];  // fraction 0..1
    float historyFirst[HISTORY_LEN];   // seconds, -1 if nobody arrived
    float historyAvgTime[HISTORY_LEN]; // seconds, -1 if nobody arrived
    float historyScore[HISTORY_LEN];   // average score
    float historyTop[HISTORY_LEN];     // fastest 10% average time (s)
    int historyCount;
} Swarm;

void swarm_init(Swarm *s, LearnMode mode, int allowOverlap); // random brains, epoch 1
void swarm_clear_history(Swarm *s);
const char *swarm_mode_name(LearnMode mode);
void swarm_start_run(Swarm *s, const Map *m);
void swarm_step(Swarm *s, const Map *m); // one fixed physics step
int swarm_run_over(const Swarm *s);
void swarm_learn(Swarm *s, const Map *m); // score the run, everyone adapts
int swarm_arrived(const Swarm *s);
void swarm_average_brain(const Swarm *s, float out[GENE_COUNT]); // mean real value of each setting

#endif
