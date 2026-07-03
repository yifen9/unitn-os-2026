#include "rng.h"

#include <stdlib.h>

void rng_seed(rng_t *r, uint64_t seed)
{
    r->seed = (unsigned int)seed;
}

uint64_t rng_next(rng_t *r)
{
    return (uint64_t)rand_r(&r->seed);
}

uint32_t rng_below(rng_t *r, uint32_t bound)
{
    if (bound == 0) {
        return 0;
    }
    return (uint32_t)rand_r(&r->seed) % bound;
}

int rng_between(rng_t *r, int lo, int hi)
{
    if (hi <= lo) {
        return lo;
    }
    return lo + rand_r(&r->seed) % (hi - lo + 1);
}

double rng_unit(rng_t *r)
{
    return (double)rand_r(&r->seed) / ((double)RAND_MAX + 1.0);
}
