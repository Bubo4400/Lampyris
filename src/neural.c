#include "neural.h"

#include <math.h>

#include "raylib.h"
#include "rng.h"

#define FOV (FOV_DEG * DEG2RAD)

void net_randomize(Net *n)
{
    for (int i = 0; i < NN_WEIGHTS; i++) n->w[i] = rng_gauss() * 0.7f;
}

void net_mutate(Net *n, float rate, float strength)
{
    for (int i = 0; i < NN_WEIGHTS; i++)
        if (rng_float() < rate) n->w[i] += rng_gauss() * strength;
}

void net_crossover(const Net *a, const Net *b, Net *child)
{
    // one-point crossover per hidden neuron keeps useful neurons whole
    for (int i = 0; i < NN_WEIGHTS; i++) child->w[i] = a->w[i];
    for (int h = 0; h < NN_HIDDEN; h++)
        if (rng_float() < 0.5f)
            for (int i = 0; i < NN_IN; i++) child->w[h * NN_IN + i] = b->w[h * NN_IN + i];
    const int out = NN_IN * NN_HIDDEN;
    for (int i = out; i < NN_WEIGHTS; i++)
        if (rng_float() < 0.5f) child->w[i] = b->w[i];
}

void net_decide(const Net *n, const Perception *p, float speedNow, float mem[2], float *turn, float *speed)
{
    float in[NN_IN];
    int k = 0;

    for (int r = 0; r < NUM_RAYS; r++) in[k++] = 1.0f - p->wallRay[r] / WALL_RANGE;

    float sectors[NUM_RAYS] = { 0 }, align = 0;
    for (int i = 0; i < p->nbCount; i++)
    {
        const Neighbour *nb = &p->nb[i];
        int s = (int)lroundf((nb->rel + FOV / 2) / FOV * (NUM_RAYS - 1));
        if (s < 0) s = 0;
        if (s >= NUM_RAYS) s = NUM_RAYS - 1;
        float v = 1.0f - (nb->dist - 2 * AGENT_RADIUS) / AGENT_RANGE;
        if (v > sectors[s]) sectors[s] = v;
        align += sinf(nb->headingDiff);
    }
    for (int r = 0; r < NUM_RAYS; r++) in[k++] = sectors[r];
    in[k++] = p->nbCount ? align / p->nbCount : 0;

    in[k++] = cosf(p->heading);
    in[k++] = sinf(p->heading);
    in[k++] = p->time / (ROUTE_STEPS * ROUTE_SEGMENT) * 2.0f - 1.0f;
    in[k++] = speedNow / MAX_SPEED;
    in[k++] = mem[0];
    in[k++] = mem[1];
    in[k++] = 1.0f; // bias

    float h[NN_HIDDEN];
    const float *w = n->w;
    for (int j = 0; j < NN_HIDDEN; j++)
    {
        float s = 0;
        for (int i = 0; i < NN_IN; i++) s += in[i] * (*w++);
        h[j] = tanhf(s);
    }
    float out[NN_OUT];
    for (int o = 0; o < NN_OUT; o++)
    {
        float s = *w++; // bias
        for (int j = 0; j < NN_HIDDEN; j++) s += h[j] * (*w++);
        out[o] = tanhf(s);
    }

    *turn = out[0] * MAX_TURN;
    *speed = (out[1] + 1.0f) * 0.5f * MAX_SPEED;
    mem[0] = out[2];
    mem[1] = out[3];
}
