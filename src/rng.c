#include "rng.h"

void rng_seed(Rng *rng, uint64_t seed) {
    rng->state = 0u;
    rng->inc = (seed << 1u) | 1u;
    (void)rng_u32(rng);
    rng->state += seed ^ 0x853c49e6748fea9bULL;
    (void)rng_u32(rng);
}

uint32_t rng_u32(Rng *rng) {
    uint64_t old = rng->state;
    rng->state = old * 6364136223846793005ULL + rng->inc;
    uint32_t xorshifted = (uint32_t)(((old >> 18u) ^ old) >> 27u);
    uint32_t rot = (uint32_t)(old >> 59u);
    return (xorshifted >> rot) | (xorshifted << ((32u - rot) & 31u));
}

uint32_t rng_below(Rng *rng, uint32_t n) {
    /* Rejection sampling to avoid modulo bias. */
    uint32_t threshold = (uint32_t)(0u - n) % n;
    for (;;) {
        uint32_t r = rng_u32(rng);
        if (r >= threshold) {
            return r % n;
        }
    }
}

double rng_double(Rng *rng) {
    /* 53 random bits -> [0, 1). */
    uint64_t hi = (uint64_t)rng_u32(rng) >> 5;
    uint64_t lo = (uint64_t)rng_u32(rng) >> 6;
    return (double)(hi * 67108864ULL + lo) / 9007199254740992.0;
}

double rng_range(Rng *rng, double lo, double hi) { return lo + (hi - lo) * rng_double(rng); }
