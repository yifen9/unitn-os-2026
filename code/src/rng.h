#ifndef RST_RNG_H
#define RST_RNG_H

#include <stdint.h>

typedef struct {
    unsigned int seed;
} rng_t;

void rng_seed(rng_t *r, uint64_t seed);
uint64_t rng_next(rng_t *r);
uint32_t rng_below(rng_t *r, uint32_t bound);
int rng_between(rng_t *r, int lo, int hi);
double rng_unit(rng_t *r);

#endif
