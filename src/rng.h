// Small fast random number generators (xorshift).
//
// There are two kinds of randomness:
//   - the global one (rng_*) used by learning,
//   - Rng streams (rng_*_r) used by the simulation, which can be reseeded so
//     every run has exactly the same starting conditions and wandering.
#ifndef RNG_H
#define RNG_H

typedef struct
{
    unsigned int state;
} Rng;

void rng_init(Rng *r, unsigned int seed);
unsigned int rng_u32_r(Rng *r);
float rng_float_r(Rng *r); // [0, 1)
float rng_gauss_r(Rng *r); // normal distribution, mean 0, std 1

void rng_seed(unsigned int seed);
unsigned int rng_u32(void);
float rng_float(void);
float rng_gauss(void);

#endif
