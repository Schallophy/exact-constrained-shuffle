#include "bigint.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint64_t rng_state = 88172645463325252ULL;
static uint64_t rnd64(void) {
    rng_state ^= rng_state << 13; rng_state ^= rng_state >> 7; rng_state ^= rng_state << 17;
    return rng_state;
}
static void rnd_bi(ecs_bi *x, size_t limbs) {
    ecs_bi_reserve(x, limbs);
    for (size_t i = 0; i < limbs; ++i) x->d[i] = (uint32_t)rnd64();
    if (limbs) { x->d[limbs - 1] |= (uint32_t)(rnd64() | 1); x->len = limbs; x->sign = 1; }
    else ecs_bi_zero(x);
}

int main(void) {
    ecs_bi a, b, c, q, r, t;
    ecs_bi_init(&a); ecs_bi_init(&b); ecs_bi_init(&c); ecs_bi_init(&q); ecs_bi_init(&r); ecs_bi_init(&t);
    for (int it = 0; it < 5000; ++it) {
        size_t la = 1 + (size_t)(rnd64() % 9), lb = 1 + (size_t)(rnd64() % 5);
        rnd_bi(&a, la); rnd_bi(&b, lb);
        if (ecs_bi_cmp(&a, &b) < 0) ecs_bi_move(&t, &a), ecs_bi_move(&a, &b), ecs_bi_move(&b, &t);
        /* divmod identity */
        ecs_bi_divmod_pos(&a, &b, &q, &r);
        ecs_bi_copy(&c, &q);
        ecs_bi_mul_small(&c, 1u); /* noop */
        ecs_bi_copy(&t, &q);
        ecs_bi_mul_small(&t, 1u);
        /* q*b + r == a via addmul */
        ecs_bi_zero(&t);
        ecs_bi_addmul_assign(&t, &q, &b, 0);
        ecs_bi_add_assign(&t, &r);
        if (ecs_bi_cmp(&t, &a) != 0 || ecs_bi_cmp(&r, &b) >= 0) { printf("divmod identity FAIL\n"); return 1; }
        /* exact division: (a*b)/b == a */
        ecs_bi_zero(&c);
        ecs_bi_addmul_assign(&c, &a, &b, 0);
        if (ecs_bi_div_exact(&t, &c, &b) != 0 || ecs_bi_cmp(&t, &a) != 0) { printf("exact div FAIL\n"); return 1; }
        /* string roundtrip */
        char *s = ecs_bi_to_string(&a);
        ecs_bi c2; ecs_bi_init(&c2);
        if (ecs_bi_from_string(&c2, s) != 0 || ecs_bi_cmp(&c2, &a) != 0) { printf("string roundtrip FAIL\n"); return 1; }
        ecs_bi_free(&c2);
        free(s);
        /* add/sub identities */
        ecs_bi_copy(&c, &a); ecs_bi_add_assign(&c, &b); ecs_bi_sub_assign(&c, &b);
        if (ecs_bi_cmp(&c, &a) != 0) { printf("add/sub FAIL\n"); return 1; }
    }
    /* known values */
    {
        ecs_bi f; ecs_bi_init(&f); ecs_bi_set_i64(&f, 1);
        for (uint32_t i = 2; i <= 100; ++i) ecs_bi_mul_small(&f, i);
        char *s = ecs_bi_to_string(&f);
        const char *want = "93326215443944152681699238856266700490715968264381621468592963895217599993229915608941463976156518286253697920827223758251185210916864000000000000000000000000";
        if (strcmp(s, want) != 0) { printf("100! FAIL\n"); return 1; }
        free(s); ecs_bi_free(&f);
    }
    {
        ecs_bi x, y, z; ecs_bi_init(&x); ecs_bi_init(&y); ecs_bi_init(&z);
        ecs_bi_from_string(&x, "123456789012345678901234567890");
        ecs_bi_from_string(&y, "98765432109876543210");
        ecs_bi_addmul_assign(&z, &x, &y, 0);
        char *s = ecs_bi_to_string(&z);
        if (strcmp(s, "12193263113702179522496570642237463801111263526900") != 0) { printf("known mul FAIL: %s\n", s); return 1; }
        free(s); ecs_bi_free(&x); ecs_bi_free(&y); ecs_bi_free(&z);
    }
    ecs_bi_free(&a); ecs_bi_free(&b); ecs_bi_free(&c); ecs_bi_free(&q); ecs_bi_free(&r); ecs_bi_free(&t);
    printf("bigint selftest OK\n");
    return 0;
}
