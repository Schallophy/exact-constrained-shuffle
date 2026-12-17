/* Command ecs: CLI around the C Exact Constrained Shuffle library. */
#include "ecs.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int parse_list(const char *s, int *out, int cap) {
    int n = 0;
    const char *p = s;
    if (!*p) return -1;
    while (1) {
        char *end = NULL;
        long v = strtol(p, &end, 10);
        if (end == p || v < 0 || v > 1000000) return -1;
        if (n >= cap) return -1;
        out[n++] = (int)v;
        if (*end == ',') { p = end + 1; if (!*p) return -1; continue; }
        if (*end == '\0') break;
        return -1;
    }
    return n;
}

static void print_word(const int *w, int n) {
    for (int i = 0; i < n; ++i) printf("%s%d", i ? " " : "", w[i]);
    putchar('\n');
}

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "usage: ecs <count|shuffle|weights|unrank> --counts c1,c2,... [flags]\n");
        return 2;
    }
    const char *cmd = argv[1];
    const char *counts_str = NULL, *caps_str = NULL, *rank_str = NULL;
    int prev = -1, run = 0, prev_cap = 1, have_seed = 0;
    unsigned long long seed = 0;
    for (int i = 2; i < argc; ++i) {
        const char *a = argv[i];
        #define NEXT() ((i + 1 < argc) ? argv[++i] : (fprintf(stderr, "ecs: missing value for %s\n", a), exit(2), (char*)0))
        if (!strcmp(a, "--counts")) counts_str = NEXT();
        else if (!strcmp(a, "--caps")) caps_str = NEXT();
        else if (!strcmp(a, "--rank")) rank_str = NEXT();
        else if (!strcmp(a, "--prev")) prev = atoi(NEXT());
        else if (!strcmp(a, "--run")) run = atoi(NEXT());
        else if (!strcmp(a, "--prev-cap")) prev_cap = atoi(NEXT());
        else if (!strcmp(a, "--seed")) { seed = strtoull(NEXT(), NULL, 10); have_seed = 1; }
        else { fprintf(stderr, "ecs: unknown flag %s\n", a); return 2; }
        #undef NEXT
    }
    int counts[512], caps[512];
    int k = counts_str ? parse_list(counts_str, counts, 512) : -1;
    if (k <= 0) { fprintf(stderr, "ecs: invalid --counts\n"); return 2; }
    int ncap = 0;
    if (caps_str) {
        ncap = parse_list(caps_str, caps, 512);
        if (ncap != k) { fprintf(stderr, "ecs: invalid --caps\n"); return 2; }
    }
    ecs_options opt;
    opt.caps = ncap ? caps : NULL;
    opt.previous = prev;
    opt.previous_run = run;
    opt.previous_cap = prev_cap;

    int rc = 0;
    if (!strcmp(cmd, "count")) {
        ecs_bi a;
        ecs_bi_init(&a);
        if (ecs_count_valid(counts, opt.caps, k, &a) != ECS_OK) { fprintf(stderr, "ecs: invalid input\n"); ecs_bi_free(&a); return 1; }
        char *s = ecs_bi_to_string(&a);
        puts(s);
        free(s);
        ecs_bi_free(&a);
    } else if (!strcmp(cmd, "weights")) {
        int err = 0;
        ecs_sampler *sm = ecs_sampler_new(counts, k, &opt, &err);
        if (!sm) { fprintf(stderr, "ecs: invalid input\n"); return 1; }
        int ncats = k + ((prev >= k) ? 1 : 0); /* pseudo category when prev is outside counts */
        ecs_bi w[513], z;
        ecs_bi_init(&z);
        for (int i = 0; i < ncats; ++i) ecs_bi_init(&w[i]);
        ecs_sampler_weights(sm, w, &z);
        for (int i = 0; i < ncats; ++i) {
            char *s = ecs_bi_to_string(&w[i]);
            printf("%s%s", i ? " " : "", s);
            free(s);
        }
        putchar('\n');
        for (int i = 0; i < ncats; ++i) ecs_bi_free(&w[i]);
        ecs_bi_free(&z);
        ecs_sampler_free(sm);
    } else if (!strcmp(cmd, "shuffle")) {
        uint64_t rng[4];
        if (have_seed) ecs_rng_seed(rng, (uint64_t)seed); else ecs_rng_seed_random(rng);
        int err = 0;
        ecs_sampler *sm = ecs_sampler_new(counts, k, &opt, &err);
        if (!sm) { fprintf(stderr, "ecs: invalid input\n"); return 1; }
        int out[512];
        int n = ecs_sampler_shuffle(sm, rng, out, 512);
        if (n < 0) { fprintf(stderr, "ecs: %s\n", n == ECS_EINFEASIBLE ? "infeasible constraints" : "error"); ecs_sampler_free(sm); return 1; }
        print_word(out, n);
        ecs_sampler_free(sm);
    } else if (!strcmp(cmd, "unrank")) {
        ecs_bi rank;
        ecs_bi_init(&rank);
        if (!rank_str || ecs_bi_from_string(&rank, rank_str) != 0) { fprintf(stderr, "ecs: invalid --rank\n"); ecs_bi_free(&rank); return 2; }
        int out[512];
        int n = ecs_unrank(counts, k, &opt, &rank, out, 512);
        if (n < 0) { fprintf(stderr, "ecs: %s\n", n == ECS_EINFEASIBLE ? "infeasible constraints" : "rank out of range or invalid input"); ecs_bi_free(&rank); return 1; }
        print_word(out, n);
        ecs_bi_free(&rank);
    } else {
        fprintf(stderr, "ecs: unknown command %s\n", cmd);
        return 2;
    }
    return rc;
}
