#include "rng.h"

#include <math.h>

static Rng global = { 0x12345678u };

void rng_init(Rng *r, unsigned int seed)
{
    // scramble the seed so nearby seeds give unrelated streams
    seed ^= 0x9E3779B9u;
    seed *= 0x85EBCA6Bu;
    seed ^= seed >> 13;
    r->state = seed ? seed : 0x12345678u;
}

unsigned int rng_u32_r(Rng *r)
{
    unsigned int x = r->state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return r->state = x;
}

float rng_float_r(Rng *r) { return (rng_u32_r(r) & 0xFFFFFF) / (float)0x1000000; }

float rng_gauss_r(Rng *r)
{
    float u = rng_float_r(r) + 1e-7f, v = rng_float_r(r);
    return sqrtf(-2.0f * logf(u)) * cosf(2.0f * 3.14159265f * v);
}

void rng_seed(unsigned int seed) { rng_init(&global, seed ^ global.state); }
unsigned int rng_u32(void) { return rng_u32_r(&global); }
float rng_float(void) { return rng_float_r(&global); }
float rng_gauss(void) { return rng_gauss_r(&global); }
