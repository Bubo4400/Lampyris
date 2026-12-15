#include "learning.h"

#include "rng.h"

void learner_init(Learner *l, const Brain *start)
{
    for (int i = 0; i < GENE_COUNT; i++) l->velocity[i] = (rng_float() - 0.5f) * 0.1f;
    l->best = *start;
    l->bestScore = -1e9f;
}

void learner_record(Learner *l, const Brain *b, float score)
{
    l->bestScore *= LEARN_FORGET; // the rest of the swarm changes, so old scores fade slowly
    l->lastWasBest = score > l->bestScore;
    if (l->lastWasBest)
    {
        l->bestScore = score;
        l->best = *b;
    }
}

void learner_adapt(Learner *l, Brain *b, const Brain *socialBest, float inertia)
{
    for (int i = 0; i < GENE_COUNT; i++)
    {
        float v = inertia * l->velocity[i] +
                  LEARN_SELF * rng_float() * (l->best.g[i] - b->g[i]) +
                  LEARN_SOCIAL * rng_float() * (socialBest->g[i] - b->g[i]);
        if (v > LEARN_MAX_STEP) v = LEARN_MAX_STEP;
        if (v < -LEARN_MAX_STEP) v = -LEARN_MAX_STEP;

        float x = b->g[i] + v;
        if (x < 0) { x = 0; v = 0; }
        if (x > 1) { x = 1; v = 0; }
        b->g[i] = x;
        l->velocity[i] = v;
    }
}
