/* Exact Constrained Shuffle (ECS) — portable ISO C11 API, zero dependencies. */
#ifndef ECS_H
#define ECS_H

#include "bigint.h"

#ifdef __cplusplus
extern "C" {
#endif

enum {
    ECS_OK = 0,
    ECS_EINVAL = -1,
    ECS_EINFEASIBLE = -2,
    ECS_ERANGE = -3
};

typedef struct {
    const int *caps;   /* NULL => all caps are 1; otherwise length k */
    int previous;      /* -1 => no prefix */
    int previous_run;  /* 0 is treated as 1 when previous >= 0 */
    int previous_cap;  /* cap of previous when previous >= k; values < 1 mean 1 */
} ecs_options;

/* Number of valid words (exact integer). caps may be NULL. Returns ECS_OK or a negative error. */
int ecs_count_valid(const int *counts, const int *caps, int k, ecs_bi *out);

void ecs_reset_caches(void);

typedef struct ecs_sampler ecs_sampler;

/* Returns NULL on invalid input (err, if non-NULL, receives ECS_EINVAL). */
ecs_sampler *ecs_sampler_new(const int *counts, int k, const ecs_options *opt, int *err);
void ecs_sampler_free(ecs_sampler *s);

/* Exact completion count per candidate next category; w points to k initialized ecs_bi. */
int ecs_sampler_weights(ecs_sampler *s, ecs_bi *w, ecs_bi *z);

/* Draws the next category (0..k-1) or returns a negative error. Advances the sampler. */
int ecs_sampler_next(ecs_sampler *s, uint64_t rng[4]);

/* Draws all remaining categories into out[0..total). Returns the number of written entries or a negative error. */
int ecs_sampler_shuffle(ecs_sampler *s, uint64_t rng[4], int *out, int out_cap);

/* Deterministic unrank in lexicographic order, 0 <= rank < A(n). Returns total or a negative error. */
int ecs_unrank(const int *counts, int k, const ecs_options *opt, const ecs_bi *rank, int *out, int out_cap);

/* Fills out[0..n) with indices into the concatenated pools: category c owns
 * concatenated[offsets[c] .. offsets[c+1]). Within each category the items are permuted
 * uniformly at random, turning a uniform category word into a uniform valid item permutation. */
int ecs_assign_tracks(int *out_items, const int *word, int n, const int *pool, const int *offsets, int k, uint64_t rng[4]);

/* xoshiro256** PRNG */
uint64_t ecs_rng_next(uint64_t state[4]);
void ecs_rng_seed(uint64_t state[4], uint64_t seed);
void ecs_rng_seed_random(uint64_t state[4]);
int ecs_random_below(const ecs_bi *n, uint64_t state[4], ecs_bi *out);

#ifdef __cplusplus
}
#endif

#endif
