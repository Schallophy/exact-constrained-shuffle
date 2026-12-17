#include "ecs.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* ---------------------------------------------------------------- rng */

static uint64_t rotl64(uint64_t x, int k) { return (x << k) | (x >> (64 - k)); }

static unsigned ecs_clz32(uint32_t x) {
#if defined(__GNUC__) || defined(__clang__)
    return (unsigned)__builtin_clz(x);
#else
    unsigned n = 0;
    if (!(x & 0xFFFF0000u)) { n += 16; x <<= 16; }
    if (!(x & 0xFF000000u)) { n += 8; x <<= 8; }
    if (!(x & 0xF0000000u)) { n += 4; x <<= 4; }
    if (!(x & 0xC0000000u)) { n += 2; x <<= 2; }
    if (!(x & 0x80000000u)) n += 1;
    return n;
#endif
}

uint64_t ecs_rng_next(uint64_t s[4]) {
    uint64_t result = rotl64(s[1] * 5, 7) * 9;
    uint64_t t = s[1] << 17;
    s[2] ^= s[0];
    s[3] ^= s[1];
    s[1] ^= s[2];
    s[0] ^= s[3];
    s[2] ^= t;
    s[3] = rotl64(s[3], 45);
    return result;
}

void ecs_rng_seed(uint64_t st[4], uint64_t seed) {
    uint64_t z = seed;
    for (int i = 0; i < 4; ++i) {
        z += 0x9e3779b97f4a7c15ULL;
        uint64_t x = z;
        x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
        x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
        st[i] = x ^ (x >> 31);
    }
    if ((st[0] | st[1] | st[2] | st[3]) == 0) st[0] = 1;
}

void ecs_rng_seed_random(uint64_t st[4]) {
    uint64_t seed = 0;
    FILE *f = fopen("/dev/urandom", "rb");
    if (f) {
        if (fread(&seed, sizeof seed, 1, f) != 1) seed = 0;
        fclose(f);
    }
    if (seed == 0) {
        seed = (uint64_t)time(NULL) ^ ((uint64_t)clock() << 32) ^ (uint64_t)(uintptr_t)&seed;
    }
    ecs_rng_seed(st, seed);
}

/* ---------------------------------------------------------------- polynomial helpers */

typedef struct {
    ecs_bi *c; /* coefficients, low degree first */
    size_t n;  /* number of coefficients */
} ecs_poly;

static ecs_poly poly_alloc(size_t n) {
    ecs_poly p;
    p.n = n;
    p.c = (ecs_bi *)calloc(n ? n : 1, sizeof(ecs_bi));
    if (!p.c) abort();
    return p;
}

static void poly_free(ecs_poly *p) {
    if (!p->c) return;
    for (size_t i = 0; i < p->n; ++i) ecs_bi_free(&p->c[i]);
    free(p->c);
    p->c = NULL;
    p->n = 0;
}

static void bi_mul(ecs_bi *dst, const ecs_bi *a, const ecs_bi *b) {
    ecs_bi_zero(dst);
    ecs_bi_addmul_assign(dst, a, b, 0);
}

static ecs_poly poly_conv(const ecs_poly *a, const ecs_poly *b) {
    ecs_poly res = poly_alloc(a->n + b->n - 1);
    for (size_t i = 0; i < a->n; ++i) {
        if (a->c[i].sign == 0) continue;
        for (size_t j = 0; j < b->n; ++j) {
            if (b->c[j].sign == 0) continue;
            ecs_bi_addmul_assign(&res.c[i + j], &a->c[i], &b->c[j], 0);
        }
    }
    return res;
}

/* ---------------------------------------------------------------- caches: factorials and T polynomials */

static ecs_bi *g_facts = NULL;
static size_t g_facts_cap = 0; /* number of slots available; valid indices 0..g_facts_built */
static size_t g_facts_built = 0;

static void ensure_facts(size_t n) {
    /* guarantees g_facts[0..n] are valid */
    if (g_facts_built > n) return;
    size_t need = n + 1;
    if (need > g_facts_cap) {
        size_t nc = g_facts_cap ? g_facts_cap * 2 : 32;
        while (nc < need) nc *= 2;
        ecs_bi *nf = (ecs_bi *)realloc(g_facts, nc * sizeof(ecs_bi));
        if (!nf) abort();
        for (size_t i = g_facts_cap; i < nc; ++i) ecs_bi_init(&nf[i]);
        g_facts = nf;
        g_facts_cap = nc;
    }
    if (g_facts_built == 0) {
        ecs_bi_set_i64(&g_facts[0], 1);
        g_facts_built = 1;
    }
    while (g_facts_built <= n) {
        ecs_bi_copy(&g_facts[g_facts_built], &g_facts[g_facts_built - 1]);
        ecs_bi_mul_small(&g_facts[g_facts_built], (uint32_t)g_facts_built);
        g_facts_built++;
    }
}

typedef struct {
    int n, r;
    ecs_poly *poly;
} t_entry;

static t_entry *g_tcache = NULL;
static size_t g_tcache_len = 0, g_tcache_cap = 0;

void ecs_reset_caches(void) {
    for (size_t i = 0; i < g_tcache_len; ++i) {
        poly_free(g_tcache[i].poly);
        free(g_tcache[i].poly);
    }
    g_tcache_len = 0;
    for (size_t i = 0; i < g_facts_cap; ++i) ecs_bi_free(&g_facts[i]);
    g_facts_built = 0;
}

/* comp[t] = number of compositions of s into t positive parts, each <= r. Caller frees. */
static ecs_bi *comp_row(int s, int r) {
    ecs_bi *res = (ecs_bi *)calloc((size_t)s + 1, sizeof(ecs_bi));
    if (!res) abort();
    if (s == 0) {
        ecs_bi_set_i64(&res[0], 1);
        return res;
    }
    if (r >= s) {
        ecs_bi binom;
        ecs_bi_init(&binom);
        ecs_bi_set_i64(&binom, 1);
        for (int t = 1; t <= s; ++t) {
            ecs_bi_copy(&res[t], &binom);
            if (t < s) {
                ecs_bi_mul_small(&binom, (uint32_t)(s - t));
                uint32_t rem = ecs_bi_div_small(&binom, (uint32_t)t);
                (void)rem;
            }
        }
        ecs_bi_free(&binom);
        return res;
    }
    ecs_bi *prev = (ecs_bi *)calloc((size_t)s + 1, sizeof(ecs_bi));
    ecs_bi *cur = (ecs_bi *)calloc((size_t)s + 1, sizeof(ecs_bi));
    if (!prev || !cur) abort();
    ecs_bi_set_i64(&prev[0], 1);
    ecs_bi window;
    ecs_bi_init(&window);
    for (int t = 1; t <= s; ++t) {
        for (int i = 0; i <= s; ++i) ecs_bi_zero(&cur[i]);
        ecs_bi_zero(&window);
        for (int total = 1; total <= s; ++total) {
            ecs_bi_add_assign(&window, &prev[total - 1]);
            if (total - r - 1 >= 0) ecs_bi_sub_assign(&window, &prev[total - r - 1]);
            ecs_bi_copy(&cur[total], &window);
        }
        ecs_bi_copy(&res[t], &cur[s]);
        ecs_bi *tmp = prev;
        prev = cur;
        cur = tmp;
    }
    ecs_bi_free(&window);
    for (int i = 0; i <= s; ++i) {
        ecs_bi_free(&prev[i]);
        ecs_bi_free(&cur[i]);
    }
    free(prev);
    free(cur);
    return res;
}

/* Scaled monic block polynomial T^(n,r); cached. The returned pointer is stable until ecs_reset_caches(). */
static const ecs_poly *tpoly(int n, int r) {
    if (n == 0) {
        r = 0;
    } else {
        if (r < 1) r = 1;
        if (r > n) r = n;
    }
    for (size_t i = 0; i < g_tcache_len; ++i) {
        if (g_tcache[i].n == n && g_tcache[i].r == r) return g_tcache[i].poly;
    }
    ecs_poly *res = (ecs_poly *)malloc(sizeof(ecs_poly));
    if (!res) abort();
    if (n == 0) {
        *res = poly_alloc(1);
        ecs_bi_set_i64(&res->c[0], 1);
    } else {
        ensure_facts((size_t)n);
        ecs_bi *comp = comp_row(n, r);
        /* S[j] */
        ecs_bi *S = (ecs_bi *)calloc((size_t)n + 1, sizeof(ecs_bi));
        if (!S) abort();
        for (int t = 1; t <= n; ++t) {
            if (comp[t].sign == 0) continue;
            ecs_bi binom;
            ecs_bi_init(&binom);
            ecs_bi_set_i64(&binom, 1); /* C(t-1, 0) */
            for (int j = 1; j <= t; ++j) {
                ecs_bi_addmul_assign(&S[j], &comp[t], &binom, ((t - j) & 1) ? 1 : 0);
                if (j < t) {
                    ecs_bi_mul_small(&binom, (uint32_t)(t - j));
                    ecs_bi_div_small(&binom, (uint32_t)j);
                }
            }
            ecs_bi_free(&binom);
        }
        for (int i = 0; i <= n; ++i) ecs_bi_free(&comp[i]);
        free(comp);
        *res = poly_alloc((size_t)n + 1);
        for (int j = 0; j <= n; ++j) {
            if (S[j].sign == 0) continue;
            ecs_bi ratio;
            ecs_bi_init(&ratio);
            ecs_bi_set_i64(&ratio, 1);
            for (int x = j + 1; x <= n; ++x) ecs_bi_mul_small(&ratio, (uint32_t)x);
            bi_mul(&res->c[j], &S[j], &ratio);
            ecs_bi_free(&ratio);
        }
        for (int i = 0; i <= n; ++i) ecs_bi_free(&S[i]);
        free(S);
    }
    if (g_tcache_len == g_tcache_cap) {
        size_t nc = g_tcache_cap ? g_tcache_cap * 2 : 16;
        t_entry *nt = (t_entry *)realloc(g_tcache, nc * sizeof(t_entry));
        if (!nt) abort();
        g_tcache = nt;
        g_tcache_cap = nc;
    }
    g_tcache[g_tcache_len].n = n;
    g_tcache[g_tcache_len].r = r;
    g_tcache[g_tcache_len].poly = res;
    g_tcache_len++;
    return res;
}

/* Exact division of a (monic divisor b) polynomial. Caller frees via poly_free + free. */
static ecs_poly *poly_div_exact_monic(const ecs_poly *a, const ecs_poly *b) {
    const int db = (int)b->n - 1;
    const int dq = (int)a->n - 1 - db;
    if (db < 0 || b->c[db].sign != 1 || b->c[db].len != 1 || b->c[db].d[0] != 1 || dq < 0) return NULL;
    ecs_bi *R = (ecs_bi *)calloc(a->n, sizeof(ecs_bi));
    if (!R) abort();
    for (size_t i = 0; i < a->n; ++i) ecs_bi_copy(&R[i], &a->c[i]);
    ecs_poly *Q = (ecs_poly *)malloc(sizeof(ecs_poly));
    if (!Q) abort();
    *Q = poly_alloc((size_t)dq + 1);
    for (int i = dq; i >= 0; --i) {
        if (R[i + db].sign != 0) {
            for (int j = 0; j < db; ++j) {
                if (b->c[j].sign == 0) continue;
                ecs_bi_addmul_assign(&R[i + j], &R[i + db], &b->c[j], 1);
            }
        }
        ecs_bi_move(&Q->c[i], &R[i + db]);
    }
    for (int kk = 0; kk < db; ++kk) {
        if (R[kk].sign != 0) {
            for (int i = 0; i < db; ++i) ecs_bi_free(&R[i]);
            free(R);
            poly_free(Q);
            free(Q);
            return NULL;
        }
    }
    for (int i = 0; i < db; ++i) ecs_bi_free(&R[i]);
    free(R);
    return Q;
}

/* ---------------------------------------------------------------- countValid */

int ecs_count_valid(const int *counts, const int *caps, int k, ecs_bi *out) {
    if (k < 0 || (k > 0 && (!counts))) return ECS_EINVAL;
    long total = 0;
    for (int i = 0; i < k; ++i) {
        if (counts[i] < 0) return ECS_EINVAL;
        int cp = caps ? caps[i] : 1;
        if (cp < 1) return ECS_EINVAL;
        total += counts[i];
    }
    if (total == 0) {
        ecs_bi_set_i64(out, 1);
        return ECS_OK;
    }
    ensure_facts((size_t)total);
    ecs_poly prod = poly_alloc(1);
    ecs_bi_set_i64(&prod.c[0], 1);
    ecs_bi den;
    ecs_bi_init(&den);
    ecs_bi_set_i64(&den, 1);
    for (int i = 0; i < k; ++i) {
        int cp = caps ? caps[i] : 1;
        const ecs_poly *tf = tpoly(counts[i], cp);
        ecs_poly np = poly_conv(&prod, tf);
        poly_free(&prod);
        prod = np;
        ecs_bi tmp;
        ecs_bi_init(&tmp);
        bi_mul(&tmp, &den, &g_facts[counts[i]]);
        ecs_bi_move(&den, &tmp);
    }
    ecs_bi num;
    ecs_bi_init(&num);
    for (size_t J = 0; J < prod.n; ++J) {
        if (prod.c[J].sign == 0) continue;
        ecs_bi_addmul_assign(&num, &prod.c[J], &g_facts[J], 0);
    }
    int rc = ecs_bi_div_exact(out, &num, &den);
    ecs_bi_free(&num);
    ecs_bi_free(&den);
    poly_free(&prod);
    return rc == 0 ? ECS_OK : ECS_EINVAL;
}

/* ---------------------------------------------------------------- sampler */

struct ecs_sampler {
    int *m, *r;
    int k, prev, ell, rem;
    ecs_poly *hall;
    ecs_poly **hminus;
    int *hminus_valid;
};

ecs_sampler *ecs_sampler_new(const int *counts, int k, const ecs_options *opt, int *err) {
    if (err) *err = ECS_OK;
    ecs_options o;
    if (opt) o = *opt; else { o.caps = NULL; o.previous = -1; o.previous_run = 0; o.previous_cap = 1; }
    if (k < 0 || (k > 0 && !counts)) { if (err) *err = ECS_EINVAL; return NULL; }
    int kk = k;
    int extra = (o.previous >= kk) ? 1 : 0;
    if (o.previous >= 0 && o.previous < kk) extra = 0;
    if (o.previous < -1) { if (err) *err = ECS_EINVAL; return NULL; }
    ecs_sampler *s = (ecs_sampler *)calloc(1, sizeof(ecs_sampler));
    if (!s) abort();
    s->k = kk + extra;
    s->m = (int *)calloc((size_t)s->k + 1, sizeof(int));
    s->r = (int *)calloc((size_t)s->k + 1, sizeof(int));
    s->prev = -1;
    long total = 0;
    for (int i = 0; i < kk; ++i) {
        if (counts[i] < 0) { if (err) *err = ECS_EINVAL; goto fail; }
        int cp = o.caps ? o.caps[i] : 1;
        if (cp < 1) { if (err) *err = ECS_EINVAL; goto fail; }
        s->m[i] = counts[i];
        s->r[i] = cp;
        total += counts[i];
    }
    s->rem = (int)total;
    if (o.previous >= 0) {
        if (extra) {
            s->m[kk] = 0;
            s->r[kk] = o.previous_cap < 1 ? 1 : o.previous_cap;
        }
        s->prev = o.previous;
        s->ell = o.previous_run > 0 ? o.previous_run : 1;
    }
    s->hminus = (ecs_poly **)calloc((size_t)s->k + 1, sizeof(ecs_poly *));
    s->hminus_valid = (int *)calloc((size_t)s->k + 1, sizeof(int));
    ensure_facts((size_t)total + 1);
    return s;
fail:
    free(s->m);
    free(s->r);
    free(s);
    return NULL;
}

void ecs_sampler_free(ecs_sampler *s) {
    if (!s) return;
    if (s->hall) { poly_free(s->hall); free(s->hall); }
    for (int i = 0; i < s->k; ++i) {
        if (s->hminus_valid[i] && s->hminus[i]) { poly_free(s->hminus[i]); free(s->hminus[i]); }
    }
    free(s->hminus);
    free(s->hminus_valid);
    free(s->m);
    free(s->r);
    free(s);
}

static const ecs_poly *sampler_hall(ecs_sampler *s) {
    if (s->hall) return s->hall;
    ecs_poly *h = (ecs_poly *)malloc(sizeof(ecs_poly));
    if (!h) abort();
    *h = poly_alloc(1);
    ecs_bi_set_i64(&h->c[0], 1);
    for (int i = 0; i < s->k; ++i) {
        ecs_poly np = poly_conv(h, tpoly(s->m[i], s->r[i]));
        poly_free(h);
        *h = np;
    }
    s->hall = h;
    return h;
}

static const ecs_poly *sampler_hminus(ecs_sampler *s, int c) {
    if (s->hminus_valid[c]) return s->hminus[c];
    const ecs_poly *H = sampler_hall(s);
    ecs_poly *q = poly_div_exact_monic(H, tpoly(s->m[c], s->r[c]));
    if (!q) abort();
    s->hminus[c] = q;
    s->hminus_valid[c] = 1;
    return q;
}

static void sampler_invalidate_hminus(ecs_sampler *s) {
    for (int i = 0; i < s->k; ++i) {
        if (s->hminus_valid[i] && s->hminus[i]) {
            poly_free(s->hminus[i]);
            free(s->hminus[i]);
            s->hminus[i] = NULL;
        }
        s->hminus_valid[i] = 0;
    }
}

/* R chain for candidate c: output poly R (mc+1 coefficients) */
static int compute_chain(ecs_sampler *s, int c, const ecs_bi *prodFact, ecs_poly *out) {
    const int mc = s->m[c];
    const int rc = s->r[c];
    const ecs_poly *H = sampler_hminus(s, c);
    ecs_bi *V = (ecs_bi *)calloc((size_t)mc + 1, sizeof(ecs_bi));
    if (!V) abort();
    for (size_t a = 0; a < H->n; ++a) {
        if (H->c[a].sign == 0) continue;
        for (int b = 0; b <= mc; ++b) {
            ecs_bi_addmul_assign(&V[b], &H->c[a], &g_facts[a + (size_t)b], 0);
        }
    }
    ecs_bi D;
    ecs_bi_init(&D);
    if (ecs_bi_div_exact(&D, prodFact, &g_facts[mc]) != 0) abort();
    ecs_bi *Ws = (ecs_bi *)calloc((size_t)mc + 1, sizeof(ecs_bi));
    if (!Ws) abort();
    for (int sv = 0; sv <= mc; ++sv) {
        const ecs_poly *T = tpoly(sv, rc);
        ecs_bi num, den;
        ecs_bi_init(&num);
        ecs_bi_init(&den);
        for (size_t b = 0; b < T->n; ++b) {
            if (T->c[b].sign == 0) continue;
            ecs_bi_addmul_assign(&num, &T->c[b], &V[b], 0);
        }
        bi_mul(&den, &g_facts[sv], &D);
        if (ecs_bi_div_exact(&Ws[sv], &num, &den) != 0) abort();
        ecs_bi_free(&num);
        ecs_bi_free(&den);
    }
    for (int b = 0; b <= mc; ++b) ecs_bi_free(&V[b]);
    free(V);
    *out = poly_alloc((size_t)mc + 1);
    ecs_bi_copy(&out->c[0], &Ws[0]);
    for (int sv = 1; sv <= mc; ++sv) {
        ecs_bi_copy(&out->c[sv], &Ws[sv]);
        int lo = sv - rc;
        if (lo < 0) lo = 0;
        for (int j = lo; j < sv; ++j) ecs_bi_sub_assign(&out->c[sv], &out->c[j]);
    }
    for (int b = 0; b <= mc; ++b) ecs_bi_free(&Ws[b]);
    free(Ws);
    ecs_bi_free(&D);
    return ECS_OK;
}

int ecs_sampler_weights(ecs_sampler *s, ecs_bi *w, ecs_bi *z) {
    const int k = s->k;
    ecs_bi prodFact;
    ecs_bi_init(&prodFact);
    ecs_bi_set_i64(&prodFact, 1);
    for (int i = 0; i < k; ++i) {
        ecs_bi tmp;
        ecs_bi_init(&tmp);
        bi_mul(&tmp, &prodFact, &g_facts[s->m[i]]);
        ecs_bi_move(&prodFact, &tmp);
    }
    /* group candidates by (count, cap) signature: same T => same chain */
    int *rep = (int *)malloc((size_t)k * sizeof(int));
    int *has_chain = (int *)calloc((size_t)k, sizeof(int));
    ecs_poly *chains = (ecs_poly *)calloc((size_t)k, sizeof(ecs_poly));
    if (!rep || !has_chain || !chains) abort();
    for (int c = 0; c < k; ++c) {
        rep[c] = c;
        if (s->m[c] == 0) continue;
        for (int j = 0; j < c; ++j) {
            if (s->m[j] == s->m[c] && s->r[j] == s->r[c]) { rep[c] = j; break; }
        }
    }
    for (int c = 0; c < k; ++c) {
        if (s->m[c] == 0 || rep[c] != c) continue;
        compute_chain(s, c, &prodFact, &chains[c]);
        has_chain[c] = 1;
    }
    for (int c = 0; c < k; ++c) {
        ecs_bi_zero(&w[c]);
        const int mc = s->m[c];
        if (mc == 0) continue;
        const ecs_poly *R = &chains[rep[c]];
        int runLeft = (s->prev >= 0 && c == s->prev) ? s->r[c] - s->ell : s->r[c];
        if (runLeft > 0) {
            int lo = mc - runLeft;
            if (lo < 0) lo = 0;
            for (int j = lo; j < mc; ++j) ecs_bi_add_assign(&w[c], &R->c[j]);
        }
    }
    ecs_bi_zero(z);
    for (int c = 0; c < k; ++c) ecs_bi_add_assign(z, &w[c]);
    for (int c = 0; c < k; ++c) if (has_chain[c]) poly_free(&chains[c]);
    free(chains);
    free(has_chain);
    free(rep);
    ecs_bi_free(&prodFact);
    return ECS_OK;
}

int ecs_random_below(const ecs_bi *n, uint64_t st[4], ecs_bi *out) {
    if (n->sign <= 0) return ECS_EINVAL;
    size_t bits = (n->len - 1) * 32 + (size_t)(32 - ecs_clz32(n->d[n->len - 1]));
    size_t limbs = (bits + 31) / 32;
    unsigned topBits = (unsigned)(bits % 32);
    uint32_t mask = topBits ? ((1u << topBits) - 1u) : 0xffffffffu;
    ecs_bi r;
    ecs_bi_init(&r);
    ecs_bi_reserve(&r, limbs);
    for (;;) {
        for (size_t i = 0; i < limbs; ++i) r.d[i] = (uint32_t)ecs_rng_next(st);
        r.d[limbs - 1] &= mask;
        r.len = limbs;
        r.sign = 1;
        while (r.len > 0 && r.d[r.len - 1] == 0) r.len--;
        if (r.len == 0) { ecs_bi_zero(out); ecs_bi_free(&r); return ECS_OK; }
        if (ecs_bi_cmp(&r, n) < 0) {
            ecs_bi_move(out, &r);
            return ECS_OK;
        }
    }
}

static int choose_and_advance(ecs_sampler *s, ecs_bi *w, const ecs_bi *Z, const ecs_bi *u, ecs_bi *rest) {
    if (Z->sign <= 0) {
        if (s->rem == 0) return ECS_ERANGE; /* exhausted */
        return ECS_EINFEASIBLE;
    }
    if (u->sign < 0 || ecs_bi_cmp(u, Z) >= 0) return ECS_ERANGE;
    int chosen = -1;
    ecs_bi_copy(rest, u);
    for (int c = 0; c < s->k; ++c) {
        if (ecs_bi_cmp(rest, &w[c]) < 0) { chosen = c; break; }
        ecs_bi_sub_assign(rest, &w[c]);
    }
    if (chosen < 0) return ECS_EINVAL;
    const ecs_poly *hm = sampler_hminus(s, chosen);
    s->m[chosen]--;
    const ecs_poly *newP = tpoly(s->m[chosen], s->r[chosen]);
    ecs_poly nh = poly_conv(hm, newP);
    sampler_invalidate_hminus(s);
    poly_free(s->hall);
    free(s->hall);
    s->hall = (ecs_poly *)malloc(sizeof(ecs_poly));
    if (!s->hall) abort();
    *s->hall = nh;
    s->rem--;
    if (s->prev == chosen) s->ell++;
    else { s->prev = chosen; s->ell = 1; }
    return chosen;
}

int ecs_sampler_next(ecs_sampler *s, uint64_t rng[4]) {
    ecs_bi *w = (ecs_bi *)calloc((size_t)s->k + 1, sizeof(ecs_bi));
    if (!w) abort();
    ecs_bi Z, u, rest;
    ecs_bi_init(&Z);
    ecs_bi_init(&u);
    ecs_bi_init(&rest);
    ecs_sampler_weights(s, w, &Z);
    int rc;
    if (Z.sign <= 0) {
        rc = (s->rem == 0) ? ECS_ERANGE : ECS_EINFEASIBLE;
    } else {
        ecs_random_below(&Z, rng, &u);
        rc = choose_and_advance(s, w, &Z, &u, &rest);
    }
    ecs_bi_free(&Z);
    ecs_bi_free(&u);
    ecs_bi_free(&rest);
    for (int c = 0; c < s->k; ++c) ecs_bi_free(&w[c]);
    free(w);
    return rc;
}

int ecs_sampler_shuffle(ecs_sampler *s, uint64_t rng[4], int *out, int out_cap) {
    int n = 0;
    while (s->rem > 0) {
        if (n >= out_cap) return ECS_ERANGE;
        int c = ecs_sampler_next(s, rng);
        if (c < 0) return c;
        out[n++] = c;
    }
    return n;
}

int ecs_unrank(const int *counts, int k, const ecs_options *opt, const ecs_bi *rank, int *out, int out_cap) {
    int err = 0;
    ecs_sampler *s = ecs_sampler_new(counts, k, opt, &err);
    if (!s) return err ? err : ECS_EINVAL;
    ecs_bi *w = (ecs_bi *)calloc((size_t)s->k + 1, sizeof(ecs_bi));
    if (!w) abort();
    ecs_bi Z, r, rest;
    ecs_bi_init(&Z);
    ecs_bi_init(&r);
    ecs_bi_init(&rest);
    int rc = 0, n = 0;
    if (s->rem == 0) {
        if (rank->sign != 0) rc = ECS_ERANGE;
        goto done;
    }
    ecs_bi_copy(&r, rank);
    for (int step = 0; step < 100000000; ++step) {
        ecs_sampler_weights(s, w, &Z);
        if (Z.sign <= 0) { rc = (n == 0) ? ECS_EINFEASIBLE : ECS_EINVAL; goto done; }
        if (n == 0 && (r.sign < 0 || ecs_bi_cmp(&r, &Z) >= 0)) { rc = ECS_ERANGE; goto done; }
        int c = choose_and_advance(s, w, &Z, &r, &rest);
        if (c < 0) { rc = c; goto done; }
        if (n >= out_cap) { rc = ECS_ERANGE; goto done; }
        out[n++] = c;
        ecs_bi_move(&r, &rest);
        if (s->rem == 0) break;
    }
    rc = n;
done:
    ecs_bi_free(&Z);
    ecs_bi_free(&r);
    ecs_bi_free(&rest);
    for (int c = 0; c < k + 1; ++c) ecs_bi_free(&w[c]);
    free(w);
    ecs_sampler_free(s);
    return rc;
}

int ecs_assign_tracks(int *out_items, const int *word, int n, const int *pool, const int *offsets, int k, uint64_t rng[4]) {
    if (k < 0 || n < 0 || !word || !out_items || !offsets) return ECS_EINVAL;
    int total = offsets[k];
    int *perm = (int *)malloc((size_t)(total > 0 ? total : 1) * sizeof(int));
    int *used = (int *)calloc((size_t)k + 1, sizeof(int));
    if (!perm || !used) abort();
    for (int i = 0; i < total; ++i) perm[i] = i;
    for (int c = 0; c < k; ++c) {
        int lo = offsets[c], hi = offsets[c + 1];
        for (int i = hi - 1; i > lo; --i) {
            int j = lo + (int)(ecs_rng_next(rng) % (uint64_t)(i - lo + 1));
            int t = perm[i]; perm[i] = perm[j]; perm[j] = t;
        }
    }
    int rc = ECS_OK;
    for (int i = 0; i < n; ++i) {
        int c = word[i];
        if (c < 0 || c >= k) { rc = ECS_EINVAL; break; }
        int cnt = offsets[c + 1] - offsets[c];
        if (used[c] >= cnt) { rc = ECS_EINVAL; break; }
        out_items[i] = pool[perm[offsets[c] + used[c]]];
        used[c]++;
    }
    free(perm);
    free(used);
    return rc;
}
