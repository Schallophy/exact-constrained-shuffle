/* Tests for the C Exact Constrained Shuffle: same suite as the Go/C++/Python versions. */
#include "ecs.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_checks = 0;
#define CHECK(cond, ...) do { ++g_checks; if (!(cond)) { printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); exit(1); } } while (0)

#define MAXK 16
#define MAXW 4096
#define MAXLEN 20

static int g_words[MAXW][MAXLEN];
static int g_nwords;
static int g_blen;

static void brute_rec(int k, int *rem, const int *caps, int *cur, int depth, int prev, int run) {
    int left = 0;
    for (int i = 0; i < k; ++i) left += rem[i];
    if (left == 0) {
        if (g_nwords >= MAXW) { printf("brute overflow\n"); exit(1); }
        memcpy(g_words[g_nwords], cur, (size_t)depth * sizeof(int));
        g_nwords++;
        return;
    }
    for (int c = 0; c < k; ++c) {
        if (!rem[c]) continue;
        if (c == prev && run >= caps[c]) continue;
        rem[c]--;
        cur[depth] = c;
        brute_rec(k, rem, caps, cur, depth + 1, c, c == prev ? run + 1 : 1);
        rem[c]++;
    }
}

static int brute_words(const int *counts, const int *caps, int k) {
    int rem[MAXK], cur[MAXLEN];
    memcpy(rem, counts, (size_t)k * sizeof(int));
    g_nwords = 0;
    g_blen = 0;
    for (int i = 0; i < k; ++i) g_blen += counts[i];
    brute_rec(k, rem, caps, cur, 0, -1, 0);
    return g_nwords;
}

static void key_of(const int *w, int len, char *out) {
    for (int i = 0; i < len; ++i) out[i] = (char)('a' + w[i]);
    out[len] = 0;
}

static int seq_valid(const int *seq, int len, const int *caps) {
    int run = 0, last = -1;
    for (int i = 0; i < len; ++i) {
        int x = seq[i];
        if (x == last) run++; else { last = x; run = 1; }
        if (run > caps[x]) return 0;
    }
    return 1;
}

static int key_cmp(const void *a, const void *b) { return strcmp((const char *)a, (const char *)b); }

/* -------- count test -------- */
static void gen_contents_rec(int k, int N, int *cur, int depth, int (*visit)(int *, int, void *), void *ctx) {
    if (k == 1) { cur[depth] = N; visit(cur, depth + 1, ctx); return; }
    for (int first = 0; first <= N; ++first) {
        cur[depth] = first;
        gen_contents_rec(k - 1, N - first, cur, depth + 1, visit, ctx);
    }
}

struct count_ctx { int k, N, checks; };
static int count_visit(int *counts, int k, void *vctx) {
    struct count_ctx *ctx = (struct count_ctx *)vctx;
    (void)k;
    for (int mask = 0; mask < (1 << ctx->k); ++mask) {
        int caps[MAXK];
        for (int i = 0; i < ctx->k; ++i) caps[i] = (mask >> i & 1) ? 2 : 1;
        int nw = brute_words(counts, caps, ctx->k);
        ecs_bi got, want;
        ecs_bi_init(&got); ecs_bi_init(&want);
        if (ecs_count_valid(counts, caps, ctx->k, &got) != ECS_OK) {
            printf("count_valid failed: k=%d N=%d counts=[", ctx->k, ctx->N);
            for (int q = 0; q < ctx->k; ++q) printf("%d%s", counts[q], q + 1 < ctx->k ? "," : "");
            printf("] caps=[");
            for (int q = 0; q < ctx->k; ++q) printf("%d%s", caps[q], q + 1 < ctx->k ? "," : "");
            printf("]\n");
            exit(1);
        }
        ecs_bi_set_i64(&want, nw);
        if (ecs_bi_cmp(&got, &want) != 0) {
            char *s = ecs_bi_to_string(&got);
            CHECK(0, "count mismatch got %s want %d (k=%d N=%d capmask=%d)", s, nw, ctx->k, ctx->N, mask);
        }
        int crit = 1;
        for (int i = 0; i < ctx->k; ++i) if (counts[i] > caps[i] * (ctx->N - counts[i] + 1)) crit = 0;
        CHECK((got.sign > 0) == crit, "feasibility mismatch");
        ecs_bi_free(&got); ecs_bi_free(&want);
        ctx->checks++;
    }
    return 0;
}

static void test_count_matches_brute_force(void) {
    struct count_ctx ctx = {0, 0, 0};
    int cur[MAXK];
    for (int k = 2; k <= 4; ++k) {
        for (int N = 0; N <= 7; ++N) {
            if (k == 4 && N > 6) continue;
            ctx.k = k; ctx.N = N;
            gen_contents_rec(k, N, cur, 0, count_visit, &ctx);
        }
    }
    printf("count test: %d (counts,caps) cases match brute force; feasibility criterion holds\n", ctx.checks);
}

/* -------- weights test -------- */
struct state { int m[MAXK]; int prev, ell; };
static struct state g_states[2048];
static int g_nstates;
static int state_find(const int *m, int k, int prev, int ell) {
    for (int i = 0; i < g_nstates; ++i) {
        if (g_states[i].prev == prev && g_states[i].ell == ell && memcmp(g_states[i].m, m, (size_t)k * sizeof(int)) == 0) return i;
    }
    memcpy(g_states[g_nstates].m, m, (size_t)k * sizeof(int));
    g_states[g_nstates].prev = prev; g_states[g_nstates].ell = ell;
    return g_nstates++;
}

struct wcase { int k; int counts[MAXK]; int caps[MAXK]; };
static void test_weights_match_brute_force(void) {
    struct wcase cases[] = {
        {3, {2,1,1}, {1,1,1}}, {3, {2,2,1}, {1,1,1}}, {3, {3,1,1}, {1,1,1}}, {3, {2,2,2}, {1,1,1}},
        {3, {3,2,1}, {1,1,1}}, {4, {2,2,1,1}, {1,1,1,1}}, {3, {2,2,2}, {2,2,2}}, {3, {3,1,2}, {2,1,2}},
        {3, {1,1,1}, {2,2,2}}, {3, {4,2,2}, {2,2,2}},
    };
    int states_checked = 0, pairs_checked = 0;
    for (size_t ci = 0; ci < sizeof cases / sizeof cases[0]; ++ci) {
        const int k = cases[ci].k;
        int *counts = cases[ci].counts, *caps = cases[ci].caps;
        g_nstates = 0;
        int nw = brute_words(counts, caps, k);
        int n0 = g_blen;
        int copy[MAXW][MAXLEN];
        int nsaved = nw;
        memcpy(copy, g_words, (size_t)nw * MAXLEN * sizeof(int));
        state_find(counts, k, -1, 0);
        int rem[MAXK];
        for (int wi = 0; wi < nsaved; ++wi) {
            memcpy(rem, counts, (size_t)k * sizeof(int));
            int run = 0, prev = -1;
            for (int i = 0; i < n0; ++i) {
                int c = copy[wi][i];
                rem[c]--;
                if (c == prev) run++; else { prev = c; run = 1; }
                state_find(rem, k, prev, run);
            }
        }
        for (int p = 0; p < k; ++p) state_find(counts, k, p, 1);
        for (int si = 0; si < g_nstates; ++si) {
            struct state *st = &g_states[si];
            ecs_options opt; memset(&opt, 0, sizeof opt);
            opt.caps = caps; opt.previous = st->prev; opt.previous_run = st->ell; opt.previous_cap = 1;
            int err = 0;
            ecs_sampler *s = ecs_sampler_new(st->m, k, &opt, &err);
            CHECK(s != NULL, "sampler_new failed");
            ecs_bi w[MAXK + 1], z;
            for (int i = 0; i <= k; ++i) ecs_bi_init(&w[i]);
            ecs_bi_init(&z);
            ecs_sampler_weights(s, w, &z);
            int nbf = brute_words(st->m, caps, k);
            int nbl = g_blen;
            int bf[MAXW][MAXLEN];
            memcpy(bf, g_words, (size_t)nbf * MAXLEN * sizeof(int));
            ecs_bi sum; ecs_bi_init(&sum); ecs_bi_set_i64(&sum, 0);
            for (int c = 0; c < k; ++c) {
                int cnt = 0;
                for (int wi = 0; wi < nbf; ++wi) {
                    if (nbl == 0 || bf[wi][0] != c) continue;
                    int seq[MAXLEN + 8], sl = 0;
                    if (st->prev >= 0) for (int t = 0; t < st->ell; ++t) seq[sl++] = st->prev;
                    for (int p = 0; p < nbl; ++p) seq[sl++] = bf[wi][p];
                    if (seq_valid(seq, sl, caps)) cnt++;
                }
                ecs_bi want; ecs_bi_init(&want); ecs_bi_set_i64(&want, cnt);
                if (ecs_bi_cmp(&w[c], &want) != 0) {
                    char *s1 = ecs_bi_to_string(&w[c]);
                    CHECK(0, "weight mismatch m0=%d prev=%d ell=%d c=%d got %s want %d", st->m[0], st->prev, st->ell, c, s1, cnt);
                }
                ecs_bi_free(&want);
                ecs_bi_add_assign(&sum, &w[c]);
                pairs_checked++;
            }
            CHECK(ecs_bi_cmp(&z, &sum) == 0, "Z mismatch");
            ecs_bi_free(&sum);
            for (int i = 0; i <= k; ++i) ecs_bi_free(&w[i]);
            ecs_bi_free(&z);
            ecs_sampler_free(s);
            states_checked++;
        }
    }
    printf("weight test: %d states, %d (state,candidate) pairs match brute force completions\n", states_checked, pairs_checked);
}

/* -------- chi-square helper -------- */
static void chi2_check(const char *label, const int *freq, char allowed[][MAXLEN], int nallowed, int trials) {
    (void)allowed;
    double exp = (double)trials / (double)nallowed;
    double chi2 = 0;
    for (int i = 0; i < nallowed; ++i) {
        double f = freq[i];
        chi2 += (f - exp) * (f - exp) / exp;
    }
    double df = (double)(nallowed - 1);
    double thr = df + 4.5 * sqrt(2 * df) + 20;
    printf("%s: allowed=%d trials=%d chi2=%.1f df=%.0f (threshold~%.0f)\n", label, nallowed, trials, chi2, df, thr);
    CHECK(chi2 < thr, "%s chi2=%.1f exceeds %.1f", label, chi2, thr);
}

static int find_key(char allowed[][MAXLEN], int nallowed, const char *key) {
    for (int i = 0; i < nallowed; ++i) if (strcmp(allowed[i], key) == 0) return i;
    return -1;
}

/* -------- uniformity -------- */
struct ucase { int k; int counts[MAXK]; int caps[MAXK]; int trials; };
static void test_uniformity(void) {
    struct ucase cases[] = {
        {3, {2,2,1}, {1,1,1}, 20000}, {3, {3,1,1}, {1,1,1}, 12000}, {3, {2,2,2}, {1,1,1}, 30000},
        {4, {2,2,1,1}, {1,1,1,1}, 40000}, {3, {3,2,1}, {2,2,1}, 25000}, {2, {3,3}, {2,2}, 20000},
        {3, {7,3,3}, {1,1,1}, 20000}, {3, {1,2,3}, {1,1,1}, 20000},
    };
    uint64_t rng[4];
    ecs_rng_seed(rng, 12345);
    for (size_t ci = 0; ci < sizeof cases / sizeof cases[0]; ++ci) {
        const struct ucase *c = &cases[ci];
        int nw = brute_words(c->counts, c->caps, c->k);
        static char allowed[MAXW][MAXLEN];
        int len = 0; for (int i = 0; i < c->k; ++i) len += c->counts[i];
        for (int i = 0; i < nw; ++i) { key_of(g_words[i], len, allowed[i]); }
        qsort(allowed, (size_t)nw, MAXLEN, key_cmp);
        int *freq = (int *)calloc((size_t)nw, sizeof(int));
        for (int t = 0; t < c->trials; ++t) {
            ecs_options opt; memset(&opt, 0, sizeof opt);
            opt.caps = c->caps; opt.previous = -1; opt.previous_cap = 1;
            int err = 0;
            ecs_sampler *s = ecs_sampler_new(c->counts, c->k, &opt, &err);
            int out[MAXLEN];
            int n = ecs_sampler_shuffle(s, rng, out, MAXLEN);
            CHECK(n == len, "shuffle length");
            char key[MAXLEN];
            key_of(out, n, key);
            int idx = find_key(allowed, nw, key);
            CHECK(idx >= 0, "sampled word not allowed: %s", key);
            freq[idx]++;
            ecs_sampler_free(s);
        }
        char label[64];
        snprintf(label, sizeof label, "uniformity k=%d N=%d", c->k, len);
        chi2_check(label, freq, allowed, nw, c->trials);
        free(freq);
    }
}

static void test_continuation(void) {
    uint64_t rng[4];
    ecs_rng_seed(rng, 7);
    const int trials = 20000;
    {
        int counts[3] = {2,2,1}, caps[3] = {1,1,1};
        int nw = brute_words(counts, caps, 3);
        int saved[MAXW][MAXLEN];
        int nsave = nw;
        memcpy(saved, g_words, (size_t)nw * MAXLEN * sizeof(int));
        static char allowed[MAXW][MAXLEN];
        int na = 0;
        for (int i = 0; i < nsave; ++i) if (saved[i][0] != 0) key_of(saved[i], 5, allowed[na++]);
        qsort(allowed, (size_t)na, MAXLEN, key_cmp);
        int freq[256] = {0};
        for (int t = 0; t < trials; ++t) {
            ecs_options opt; memset(&opt, 0, sizeof opt);
            opt.caps = caps; opt.previous = 0; opt.previous_cap = 1;
            int err = 0;
            ecs_sampler *s = ecs_sampler_new(counts, 3, &opt, &err);
            int out[MAXLEN];
            int n = ecs_sampler_shuffle(s, rng, out, MAXLEN);
            CHECK(n == 5 && out[0] != 0, "continuation first category");
            char key[MAXLEN]; key_of(out, n, key);
            int idx = find_key(allowed, na, key);
            CHECK(idx >= 0, "word not allowed");
            freq[idx]++;
            ecs_sampler_free(s);
        }
        chi2_check("continuation r=1 prev=0", freq, allowed, na, trials);
    }
    for (int ell = 1; ell <= 2; ++ell) {
        int counts[3] = {3,2,1}, caps[3] = {2,2,1};
        int len = 6;
        int nw = brute_words(counts, caps, 3);
        int saved[MAXW][MAXLEN];
        int nsave = nw;
        memcpy(saved, g_words, (size_t)nw * MAXLEN * sizeof(int));
        static char allowed[MAXW][MAXLEN];
        int na = 0;
        for (int i = 0; i < nsave; ++i) {
            int seq[MAXLEN + 4], sl = 0;
            for (int t = 0; t < ell; ++t) seq[sl++] = 0;
            for (int p = 0; p < len; ++p) seq[sl++] = saved[i][p];
            if (seq_valid(seq, sl, caps)) key_of(saved[i], len, allowed[na++]);
        }
        qsort(allowed, (size_t)na, MAXLEN, key_cmp);
        int freq[512] = {0};
        for (int t = 0; t < trials; ++t) {
            ecs_options opt; memset(&opt, 0, sizeof opt);
            opt.caps = caps; opt.previous = 0; opt.previous_run = ell; opt.previous_cap = 1;
            int err = 0;
            ecs_sampler *s = ecs_sampler_new(counts, 3, &opt, &err);
            int out[MAXLEN];
            int n = ecs_sampler_shuffle(s, rng, out, MAXLEN);
            int seq[MAXLEN + 4], sl = 0;
            for (int q = 0; q < ell; ++q) seq[sl++] = 0;
            for (int p = 0; p < n; ++p) seq[sl++] = out[p];
            CHECK(seq_valid(seq, sl, caps), "continuation sample invalid");
            char key[MAXLEN]; key_of(out, n, key);
            int idx = find_key(allowed, na, key);
            CHECK(idx >= 0, "word not allowed");
            freq[idx]++;
            ecs_sampler_free(s);
        }
        char label[64];
        snprintf(label, sizeof label, "continuation cap=2 ell=%d", ell);
        chi2_check(label, freq, allowed, na, trials);
    }
}

static void test_boundary_and_distinct(void) {
    uint64_t rng[4];
    ecs_rng_seed(rng, 5);
    {
        int counts[3] = {25,12,12};
        ecs_bi a, want;
        ecs_bi_init(&a); ecs_bi_init(&want);
        CHECK(ecs_count_valid(counts, NULL, 3, &a) == ECS_OK, "count");
        ecs_bi_set_i64(&want, 2704156);
        CHECK(ecs_bi_cmp(&a, &want) == 0, "(25,12,12) count");
        ecs_bi_free(&a); ecs_bi_free(&want);
        for (int it = 0; it < 100; ++it) {
            ecs_options opt; memset(&opt, 0, sizeof opt); opt.previous = -1; opt.previous_cap = 1;
            int err = 0;
            ecs_sampler *s = ecs_sampler_new(counts, 3, &opt, &err);
            int out[64];
            int n = ecs_sampler_shuffle(s, rng, out, 64);
            CHECK(n == 49, "len");
            for (int j = 0; j < 25; ++j) CHECK(out[2*j] == 0, "not alternating");
            for (int j = 0; j < 24; ++j) CHECK(out[2*j+1] != 0, "not alternating");
            ecs_sampler_free(s);
        }
    }
    {
        int counts[4] = {1,2,3,4}, caps[4] = {1,1,1,1};
        ecs_options opt; memset(&opt, 0, sizeof opt); opt.caps = caps; opt.previous = -1; opt.previous_cap = 1;
        int err = 0;
        ecs_sampler *s = ecs_sampler_new(counts, 4, &opt, &err);
        int out[16];
        int n = ecs_sampler_shuffle(s, rng, out, 16);
        CHECK(n == 10 && seq_valid(out, n, caps), "distinct counts invalid");
        int seen[4] = {0};
        for (int i = 0; i < n; ++i) seen[out[i]]++;
        for (int c = 0; c < 4; ++c) CHECK(seen[c] == c + 1, "distinct counts content");
        ecs_sampler_free(s);
    }
    {
        int counts[2] = {3,1};
        ecs_options opt; memset(&opt, 0, sizeof opt); opt.previous = -1; opt.previous_cap = 1;
        int err = 0;
        ecs_sampler *s = ecs_sampler_new(counts, 2, &opt, &err);
        int out[8];
        int n = ecs_sampler_shuffle(s, rng, out, 8);
        CHECK(n == ECS_EINFEASIBLE, "infeasible (3,1) should fail with ECS_EINFEASIBLE");
        ecs_sampler_free(s);
    }
    {
        int c1[2] = {5,1}, caps[2] = {2,2};
        ecs_bi a; ecs_bi_init(&a);
        ecs_count_valid(c1, caps, 2, &a);
        CHECK(a.sign == 0, "(5,1) cap2 should be 0");
        int c2[2] = {4,1};
        ecs_count_valid(c2, caps, 2, &a);
        ecs_bi one; ecs_bi_init(&one); ecs_bi_set_i64(&one, 1);
        CHECK(ecs_bi_cmp(&a, &one) == 0, "(4,1) cap2 should be 1");
        ecs_bi_free(&a); ecs_bi_free(&one);
    }
}

static void test_unrank_enumerates_exactly(void) {
    struct ucase { int k; int counts[MAXK]; int caps[MAXK]; };
    struct ucase cases[] = {
        {3, {2,2,1}, {1,1,1}}, {4, {2,2,1,1}, {1,1,1,1}}, {3, {3,2,1}, {2,2,1}}, {3, {1,2,3}, {1,1,1}},
    };
    for (size_t ci = 0; ci < sizeof cases / sizeof cases[0]; ++ci) {
        const struct ucase *c = &cases[ci];
        int len = 0; for (int i = 0; i < c->k; ++i) len += c->counts[i];
        int A = brute_words(c->counts, c->caps, c->k);
        static char want[MAXW][MAXLEN];
        for (int i = 0; i < A; ++i) key_of(g_words[i], len, want[i]);
        qsort(want, (size_t)A, MAXLEN, key_cmp);
        ecs_options opt; memset(&opt, 0, sizeof opt); opt.caps = c->caps; opt.previous = -1; opt.previous_cap = 1;
        for (int r = 0; r < A; ++r) {
            ecs_bi rank; ecs_bi_init(&rank); ecs_bi_set_i64(&rank, r);
            int out[MAXLEN];
            int n = ecs_unrank(c->counts, c->k, &opt, &rank, out, MAXLEN);
            CHECK(n == len, "unrank length");
            char key[MAXLEN]; key_of(out, n, key);
            CHECK(strcmp(key, want[r]) == 0, "unrank order mismatch at rank %d: got %s want %s", r, key, want[r]);
            ecs_bi_free(&rank);
        }
        ecs_bi rank; ecs_bi_init(&rank); ecs_bi_set_i64(&rank, A);
        int out[MAXLEN];
        int n = ecs_unrank(c->counts, c->k, &opt, &rank, out, MAXLEN);
        CHECK(n == ECS_ERANGE, "unrank rank==A should return ECS_ERANGE, got %d", n);
        ecs_bi_free(&rank);
    }
}

static void test_unrank_with_continuation(void) {
    int counts[3] = {3,2,1}, caps[3] = {2,2,1};
    ecs_options opt; memset(&opt, 0, sizeof opt);
    opt.caps = caps; opt.previous = 0; opt.previous_run = 2; opt.previous_cap = 1;
    int err = 0;
    ecs_sampler *s = ecs_sampler_new(counts, 3, &opt, &err);
    ecs_bi w[4], z;
    for (int i = 0; i < 4; ++i) ecs_bi_init(&w[i]);
    ecs_bi_init(&z);
    ecs_sampler_weights(s, w, &z);
    ecs_bi limit; ecs_bi_init(&limit); ecs_bi_set_i64(&limit, 200);
    if (ecs_bi_cmp(&z, &limit) < 0) ecs_bi_copy(&limit, &z);
    static char seen[256][MAXLEN];
    int nseen = 0;
    int lim = 0;
    /* limit fits in int for this instance */
    lim = (int)strtol("200", NULL, 10);
    {
        char *zs = ecs_bi_to_string(&z);
        if (strlen(zs) <= 3) lim = atoi(zs) < 200 ? atoi(zs) : 200;
        free(zs);
    }
    for (int r = 0; r < lim; ++r) {
        ecs_bi rank; ecs_bi_init(&rank); ecs_bi_set_i64(&rank, r);
        int out[MAXLEN];
        int n = ecs_unrank(counts, 3, &opt, &rank, out, MAXLEN);
        CHECK(n == 6, "unrank length");
        int seq[MAXLEN + 2];
        seq[0] = 0; seq[1] = 0;
        for (int i = 0; i < n; ++i) seq[2 + i] = out[i];
        CHECK(seq_valid(seq, n + 2, caps), "unranked word violates continuation");
        char key[MAXLEN]; key_of(out, n, key);
        for (int i = 0; i < nseen; ++i) CHECK(strcmp(seen[i], key) != 0, "duplicate word from unrank");
        memcpy(seen[nseen++], key, MAXLEN);
        ecs_bi_free(&rank);
    }
    for (int i = 0; i < 4; ++i) ecs_bi_free(&w[i]);
    ecs_bi_free(&z);
    ecs_bi_free(&limit);
    ecs_sampler_free(s);
}

static void test_assign_tracks(void) {
    uint64_t rng[4];
    ecs_rng_seed(rng, 99);
    int counts[3] = {2,2,1};
    int pool[5] = {10,11,20,21,30};
    int offsets[4] = {0, 2, 4, 5};
    int cat_of[31]; memset(cat_of, 0, sizeof cat_of);
    cat_of[10] = cat_of[11] = 0; cat_of[20] = cat_of[21] = 1; cat_of[30] = 2;
    ecs_options opt; memset(&opt, 0, sizeof opt); opt.previous = -1; opt.previous_cap = 1;
    for (int it = 0; it < 200; ++it) {
        int err = 0;
        ecs_sampler *s = ecs_sampler_new(counts, 3, &opt, &err);
        int word[8], items[8];
        int n = ecs_sampler_shuffle(s, rng, word, 8);
        CHECK(n == 5, "len");
        CHECK(ecs_assign_tracks(items, word, n, pool, offsets, 3, rng) == ECS_OK, "assign failed");
        int seen[31]; memset(seen, 0, sizeof seen);
        for (int i = 0; i < n; ++i) {
            CHECK(items[i] == 10 || items[i] == 11 || items[i] == 20 || items[i] == 21 || items[i] == 30, "bad item");
            CHECK(!seen[items[i]], "duplicate track");
            seen[items[i]] = 1;
            if (i > 0) CHECK(cat_of[items[i-1]] != cat_of[items[i]], "adjacent same artist");
        }
        ecs_sampler_free(s);
    }
}

static void test_large_instances_valid(void) {
    uint64_t rng[4];
    ecs_rng_seed(rng, 2024);
    struct lcase { int k; int counts[MAXK]; int caps[MAXK]; };
    struct lcase cases[] = {
        {10, {10,10,10,10,10,10,10,10,10,10}, {1,1,1,1,1,1,1,1,1,1}},
        {10, {10,10,10,10,10,10,10,10,10,10}, {2,2,2,2,2,2,2,2,2,2}},
        {15, {1,2,3,4,5,6,7,8,9,10,11,12,13,14,15}, {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1}},
        {7, {4,3,2,5,1,6,2}, {2,1,2,1,2,1,2}},
    };
    for (size_t ci = 0; ci < sizeof cases / sizeof cases[0]; ++ci) {
        const struct lcase *c = &cases[ci];
        ecs_bi a; ecs_bi_init(&a);
        CHECK(ecs_count_valid(c->counts, c->caps, c->k, &a) == ECS_OK && a.sign > 0, "count");
        ecs_bi_free(&a);
        for (int rep = 0; rep < 5; ++rep) {
            ecs_options opt; memset(&opt, 0, sizeof opt);
            opt.caps = c->caps; opt.previous = -1; opt.previous_cap = 1;
            int err = 0;
            ecs_sampler *s = ecs_sampler_new(c->counts, c->k, &opt, &err);
            int out[128];
            int n = ecs_sampler_shuffle(s, rng, out, 128);
            int len = 0; for (int i = 0; i < c->k; ++i) len += c->counts[i];
            CHECK(n == len, "large length");
            CHECK(seq_valid(out, n, c->caps), "large invalid word");
            int cnt[MAXK]; memset(cnt, 0, sizeof cnt);
            for (int i = 0; i < n; ++i) cnt[out[i]]++;
            for (int i = 0; i < c->k; ++i) CHECK(cnt[i] == c->counts[i], "large content mismatch");
            ecs_sampler_free(s);
        }
    }
}

int main(void) {
    test_count_matches_brute_force();
    test_weights_match_brute_force();
    test_uniformity();
    test_continuation();
    test_boundary_and_distinct();
    test_unrank_enumerates_exactly();
    test_unrank_with_continuation();
    test_assign_tracks();
    test_large_instances_valid();
    ecs_reset_caches();
    printf("ALL TESTS PASSED (%d checks)\n", g_checks);
    return 0;
}
