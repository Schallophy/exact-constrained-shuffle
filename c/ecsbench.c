/* Command ecsbench: cold/warm single-shuffle timings (median of 3), same instances as Go/C++. */
#include "ecs.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static double now_ms(void) {
    struct timespec ts;
    timespec_get(&ts, TIME_UTC);
    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1e6;
}

static int cmp_double(const void *a, const void *b) {
    double x = *(const double *)a, y = *(const double *)b;
    return x < y ? -1 : (x > y ? 1 : 0);
}

struct cfg { const char *name; int k; int counts[32]; int caps[32]; };

int main(void) {
    struct cfg cfgs[11];
    int nc = 0;
    #define CFG(NAME, K, ...) do { cfgs[nc].name = NAME; cfgs[nc].k = K; int cc_[32] = {__VA_ARGS__}; \
        for (int i = 0; i < K; ++i) { cfgs[nc].counts[i] = cc_[i]; cfgs[nc].caps[i] = 1; } nc++; } while (0)
    CFG("6x5", 5, 6,6,6,6,6);
    CFG("6x10", 10, 6,6,6,6,6,6,6,6,6,6);
    CFG("10x10 cap1", 10, 10,10,10,10,10,10,10,10,10,10);
    CFG("(25,12,12)", 3, 25,12,12);
    CFG("10x10 cap2", 10, 10,10,10,10,10,10,10,10,10,10);
    for (int i = 0; i < 10; ++i) cfgs[4].caps[i] = 2;
    for (int k = 8; k <= 25; k += (k == 8 ? 2 : (k == 10 ? 2 : (k == 12 ? 3 : 5)))) {
        cfgs[nc].k = k;
        char *nm = (char *)malloc(16);
        sprintf(nm, "1..%d", k);
        cfgs[nc].name = nm;
        for (int i = 0; i < k; ++i) { cfgs[nc].counts[i] = i + 1; cfgs[nc].caps[i] = 1; }
        nc++;
        if (k == 15) k = 15; /* next: +5 -> 20, then 25 */
    }
    printf("%-14s %5s %4s %10s %10s\n", "instance", "N", "caps", "cold ms", "warm ms");
    for (int ci = 0; ci < nc; ++ci) {
        struct cfg *c = &cfgs[ci];
        ecs_options opt; memset(&opt, 0, sizeof opt);
        opt.caps = c->caps; opt.previous = -1; opt.previous_cap = 1;
        uint64_t rng[4];
        ecs_rng_seed(rng, 42);
        double colds[3], warms[3];
        for (int r = 0; r < 3; ++r) {
            ecs_reset_caches();
            int err = 0;
            ecs_sampler *s = ecs_sampler_new(c->counts, c->k, &opt, &err);
            int out[128];
            double t0 = now_ms();
            ecs_sampler_shuffle(s, rng, out, 128);
            colds[r] = now_ms() - t0;
            ecs_sampler_free(s);
        }
        for (int r = 0; r < 3; ++r) {
            int err = 0;
            ecs_sampler *s = ecs_sampler_new(c->counts, c->k, &opt, &err);
            int out[128];
            double t0 = now_ms();
            ecs_sampler_shuffle(s, rng, out, 128);
            warms[r] = now_ms() - t0;
            ecs_sampler_free(s);
        }
        qsort(colds, 3, sizeof(double), cmp_double);
        qsort(warms, 3, sizeof(double), cmp_double);
        int N = 0; for (int i = 0; i < c->k; ++i) N += c->counts[i];
        int capLabel = 1; for (int i = 0; i < c->k; ++i) if (c->caps[i] != 1) capLabel = c->caps[i];
        printf("%-14s %5d %4d %10.1f %10.1f\n", c->name, N, capLabel, colds[1], warms[1]);
    }
    ecs_reset_caches();
    return 0;
}
