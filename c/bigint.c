#include "bigint.h"
#include <stdlib.h>
#include <string.h>

void ecs_bi_init(ecs_bi *x) { x->sign = 0; x->len = 0; x->cap = 0; x->d = NULL; }
void ecs_bi_free(ecs_bi *x) { free(x->d); ecs_bi_init(x); }
int ecs_bi_is_zero(const ecs_bi *x) { return x->sign == 0; }

void ecs_bi_reserve(ecs_bi *x, size_t n) {
    if (n <= x->cap) return;
    size_t nc = x->cap ? x->cap * 2 : 4;
    while (nc < n) nc *= 2;
    uint32_t *nd = (uint32_t *)realloc(x->d, nc * sizeof(uint32_t));
    if (!nd) abort();
    x->d = nd;
    x->cap = nc;
}

void ecs_bi_zero(ecs_bi *x) { x->sign = 0; x->len = 0; }

static void bi_trim(ecs_bi *x) {
    while (x->len > 0 && x->d[x->len - 1] == 0) x->len--;
    if (x->len == 0) x->sign = 0;
}
void ecs_bi_trim(ecs_bi *x) { bi_trim(x); }

void ecs_bi_set_u64(ecs_bi *x, uint64_t v) {
    x->len = 0;
    x->sign = 0;
    if (v == 0) return;
    ecs_bi_reserve(x, 2);
    x->d[0] = (uint32_t)v;
    x->d[1] = (uint32_t)(v >> 32);
    x->len = x->d[1] ? 2 : 1;
    x->sign = 1;
}

void ecs_bi_set_i64(ecs_bi *x, int64_t v) {
    uint64_t m;
    if (v < 0) m = (uint64_t)(-(v + 1)) + 1ULL; else m = (uint64_t)v;
    ecs_bi_set_u64(x, m);
    if (v < 0 && x->len) x->sign = -1;
}

void ecs_bi_copy(ecs_bi *dst, const ecs_bi *src) {
    if (dst == src) return;
    ecs_bi_reserve(dst, src->len);
    if (src->len) memcpy(dst->d, src->d, src->len * sizeof(uint32_t));
    dst->len = src->len;
    dst->sign = src->sign;
}

void ecs_bi_move(ecs_bi *dst, ecs_bi *src) {
    if (dst == src) return;
    free(dst->d);
    *dst = *src;
    ecs_bi_init(src);
}

int ecs_bi_cmp_mag(const uint32_t *a, size_t an, const uint32_t *b, size_t bn) {
    if (an != bn) return an < bn ? -1 : 1;
    while (an-- > 0) {
        if (a[an] != b[an]) return a[an] < b[an] ? -1 : 1;
    }
    return 0;
}

int ecs_bi_cmp(const ecs_bi *a, const ecs_bi *b) {
    if (a->sign != b->sign) return a->sign < b->sign ? -1 : 1;
    if (a->sign == 0) return 0;
    int c = ecs_bi_cmp_mag(a->d, a->len, b->d, b->len);
    return a->sign > 0 ? c : -c;
}

/* a += b (magnitudes, both nonnegative) */
static void mag_add_inplace(ecs_bi *a, const uint32_t *b, size_t bn) {
    size_t n = a->len > bn ? a->len : bn;
    ecs_bi_reserve(a, n + 1);
    if (a->len < n + 1) {
        memset(a->d + a->len, 0, (n + 1 - a->len) * sizeof(uint32_t));
    }
    uint64_t carry = 0;
    for (size_t i = 0; i < n; ++i) {
        uint64_t cur = (uint64_t)a->d[i] + (i < bn ? b[i] : 0u) + carry;
        a->d[i] = (uint32_t)cur;
        carry = cur >> 32;
    }
    a->d[n] = (uint32_t)carry;
    a->len = n + 1;
    if (a->sign == 0) a->sign = 1;
    bi_trim(a);
}

/* a -= b (magnitudes); requires |a| >= |b| and a->sign > 0 */
static void mag_sub_inplace(ecs_bi *a, const uint32_t *b, size_t bn) {
    int64_t borrow = 0;
    for (size_t i = 0; i < a->len; ++i) {
        int64_t av = (int64_t)a->d[i];
        int64_t bv = i < bn ? (int64_t)b[i] : 0;
        int64_t t = av - bv - borrow;
        if (t < 0) { t += ((int64_t)1 << 32); borrow = 1; } else borrow = 0;
        a->d[i] = (uint32_t)t;
    }
    bi_trim(a);
}

void ecs_bi_add_assign(ecs_bi *acc, const ecs_bi *b) {
    if (b->sign == 0) return;
    if (acc->sign == 0) { ecs_bi_copy(acc, b); return; }
    if (acc->sign == b->sign) { mag_add_inplace(acc, b->d, b->len); return; }
    int c = ecs_bi_cmp_mag(acc->d, acc->len, b->d, b->len);
    if (c == 0) { ecs_bi_zero(acc); }
    else if (c > 0) { mag_sub_inplace(acc, b->d, b->len); }
    else {
        ecs_bi tmp;
        ecs_bi_init(&tmp);
        ecs_bi_copy(&tmp, b);
        mag_sub_inplace(&tmp, acc->d, acc->len);
        ecs_bi_free(acc);
        *acc = tmp;
    }
}

void ecs_bi_sub_assign(ecs_bi *acc, const ecs_bi *b) {
    if (b->sign == 0) return;
    if (acc->sign == 0) { ecs_bi_copy(acc, b); acc->sign = -b->sign; return; }
    if (acc->sign != b->sign) { mag_add_inplace(acc, b->d, b->len); return; }
    int c = ecs_bi_cmp_mag(acc->d, acc->len, b->d, b->len);
    if (c == 0) { ecs_bi_zero(acc); }
    else if (c > 0) { mag_sub_inplace(acc, b->d, b->len); }
    else {
        ecs_bi tmp;
        ecs_bi_init(&tmp);
        ecs_bi_copy(&tmp, b);
        mag_sub_inplace(&tmp, acc->d, acc->len);
        if (tmp.len) tmp.sign = -b->sign;
        ecs_bi_free(acc);
        *acc = tmp;
    }
}

void ecs_bi_addmul_assign(ecs_bi *acc, const ecs_bi *a, const ecs_bi *b, int negate) {
    if (a->sign == 0 || b->sign == 0) return;
    int ps = a->sign * b->sign * (negate ? -1 : 1);
    size_t an = a->len, bn = b->len, pn = an + bn;
    static uint32_t *scratch = NULL;
    static size_t scratch_cap = 0;
    if (scratch_cap < pn) {
        scratch_cap = pn * 2 + 16;
        scratch = (uint32_t *)realloc(scratch, scratch_cap * sizeof(uint32_t));
        if (!scratch) abort();
    }
    memset(scratch, 0, pn * sizeof(uint32_t));
    for (size_t i = 0; i < an; ++i) {
        uint64_t carry = 0;
        uint64_t ai = a->d[i];
        for (size_t j = 0; j < bn; ++j) {
            uint64_t cur = ai * (uint64_t)b->d[j] + scratch[i + j] + carry;
            scratch[i + j] = (uint32_t)cur;
            carry = cur >> 32;
        }
        size_t k = i + bn;
        while (carry) {
            uint64_t cur = (uint64_t)scratch[k] + carry;
            scratch[k] = (uint32_t)cur;
            carry = cur >> 32;
            ++k;
        }
    }
    while (pn > 0 && scratch[pn - 1] == 0) pn--;
    if (pn == 0) return;
    if (acc->sign == 0) {
        ecs_bi_reserve(acc, pn);
        memcpy(acc->d, scratch, pn * sizeof(uint32_t));
        acc->len = pn;
        acc->sign = ps;
        return;
    }
    if (acc->sign == ps) { mag_add_inplace(acc, scratch, pn); return; }
    int c = ecs_bi_cmp_mag(acc->d, acc->len, scratch, pn);
    if (c == 0) { ecs_bi_zero(acc); }
    else if (c > 0) { mag_sub_inplace(acc, scratch, pn); }
    else {
        ecs_bi tmp;
        ecs_bi_init(&tmp);
        ecs_bi_reserve(&tmp, pn);
        memcpy(tmp.d, scratch, pn * sizeof(uint32_t));
        tmp.len = pn;
        tmp.sign = ps;
        mag_sub_inplace(&tmp, acc->d, acc->len);
        if (tmp.len) tmp.sign = ps;
        ecs_bi_free(acc);
        *acc = tmp;
    }
}

void ecs_bi_mul_small(ecs_bi *x, uint32_t m) {
    if (x->sign == 0 || m == 1) return;
    if (m == 0) { ecs_bi_zero(x); return; }
    uint64_t carry = 0;
    for (size_t i = 0; i < x->len; ++i) {
        uint64_t cur = (uint64_t)x->d[i] * m + carry;
        x->d[i] = (uint32_t)cur;
        carry = cur >> 32;
    }
    while (carry) {
        ecs_bi_reserve(x, x->len + 1);
        x->d[x->len++] = (uint32_t)carry;
        carry >>= 32;
    }
}

void ecs_bi_add_small(ecs_bi *x, uint32_t v) {
    if (v == 0) return;
    if (x->sign == 0) { ecs_bi_set_u64(x, v); return; }
    uint64_t carry = v;
    size_t i = 0;
    while (carry) {
        if (i == x->len) { ecs_bi_reserve(x, x->len + 1); x->d[x->len++] = 0; }
        uint64_t cur = (uint64_t)x->d[i] + carry;
        x->d[i] = (uint32_t)cur;
        carry = cur >> 32;
        ++i;
    }
}

uint32_t ecs_bi_div_small(ecs_bi *x, uint32_t d) {
    uint64_t rem = 0;
    for (size_t i = x->len; i-- > 0;) {
        uint64_t cur = (rem << 32) | x->d[i];
        x->d[i] = (uint32_t)(cur / d);
        rem = cur % d;
    }
    bi_trim(x);
    return (uint32_t)rem;
}

static unsigned clz32_portable(uint32_t x) {
#if defined(__GNUC__) || defined(__clang__)
    return (unsigned)__builtin_clz(x);
#else
    unsigned n = 0;
    if (!(x & 0xFFFF0000u)) { n += 16; x <<= 16; }
    if (!(x & 0xFF000000u)) { n += 8; x <<= 8; }
    if (!(x & 0xF0000000u)) { n += 4; x <<= 4; }
    if (!(x & 0xC0000000u)) { n += 2; x <<= 2; }
    if (!(x & 0x80000000u)) { n += 1; }
    return n;
#endif
}

int ecs_bi_divmod_pos(const ecs_bi *a, const ecs_bi *b, ecs_bi *q, ecs_bi *r) {
    if (a->sign < 0 || b->sign <= 0) return -1;
    ecs_bi_zero(q);
    ecs_bi_zero(r);
    if (a->sign == 0 || ecs_bi_cmp_mag(a->d, a->len, b->d, b->len) < 0) {
        ecs_bi_copy(r, a);
        return 0;
    }
    const size_t n = b->len;
    const size_t m = a->len - n;
    uint32_t *u = (uint32_t *)calloc(m + n + 1, sizeof(uint32_t));
    uint32_t *v = (uint32_t *)calloc(n, sizeof(uint32_t));
    uint32_t *qd = (uint32_t *)calloc(m + 1, sizeof(uint32_t));
    if (!u || !v || !qd) abort();
    memcpy(u, a->d, a->len * sizeof(uint32_t));
    memcpy(v, b->d, n * sizeof(uint32_t));
    const unsigned s = clz32_portable(v[n - 1]);
    if (s) {
        uint32_t carry = 0;
        for (size_t i = 0; i < n; ++i) {
            uint32_t nc = v[i] >> (32 - s);
            v[i] = (v[i] << s) | carry;
            carry = nc;
        }
        carry = 0;
        for (size_t i = 0; i < m + n + 1; ++i) {
            uint32_t nc = u[i] >> (32 - s);
            u[i] = (u[i] << s) | carry;
            carry = nc;
        }
    }
    const uint64_t B = 1ULL << 32;
    const uint32_t vtop1 = v[n - 1];
    const uint32_t vtop2 = n >= 2 ? v[n - 2] : 0;
    for (size_t jj = m + 1; jj-- > 0;) {
        const size_t j = jj;
        uint64_t num = ((uint64_t)u[j + n] << 32) | u[j + n - 1];
        uint64_t qhat = num / vtop1;
        uint64_t rhat = num % vtop1;
        if (qhat >= B) {
            qhat = B - 1;
            rhat = num - qhat * vtop1;
        }
        while (rhat < B && n >= 2 && qhat * (uint64_t)vtop2 > (rhat << 32) + u[j + n - 2]) {
            qhat--;
            rhat += vtop1;
        }
        uint64_t carry = 0;
        int64_t borrow = 0;
        for (size_t i = 0; i < n; ++i) {
            uint64_t p = qhat * (uint64_t)v[i] + carry;
            carry = p >> 32;
            int64_t t = (int64_t)u[j + i] - (int64_t)(uint32_t)p - borrow;
            if (t < 0) { t += ((int64_t)1 << 32); borrow = 1; } else borrow = 0;
            u[j + i] = (uint32_t)t;
        }
        int64_t t = (int64_t)u[j + n] - (int64_t)carry - borrow;
        int neg = t < 0;
        if (neg) t += ((int64_t)1 << 32);
        u[j + n] = (uint32_t)t;
        if (neg) {
            qhat--;
            uint64_t c2 = 0;
            for (size_t i = 0; i < n; ++i) {
                uint64_t sum = (uint64_t)u[j + i] + v[i] + c2;
                u[j + i] = (uint32_t)sum;
                c2 = sum >> 32;
            }
            u[j + n] = (uint32_t)((uint64_t)u[j + n] + c2);
        }
        qd[j] = (uint32_t)qhat;
    }
    /* q from qd */
    size_t qlen = m + 1;
    while (qlen > 0 && qd[qlen - 1] == 0) qlen--;
    ecs_bi_reserve(q, qlen);
    if (qlen) memcpy(q->d, qd, qlen * sizeof(uint32_t));
    q->len = qlen;
    q->sign = qlen ? 1 : 0;
    /* remainder: (u[0..n) >> s) */
    ecs_bi_reserve(r, n);
    if (s == 0) {
        for (size_t i = 0; i < n; ++i) r->d[i] = u[i];
    } else {
        for (size_t i = 0; i < n; ++i) {
            uint32_t hi = i + 1 < n ? u[i + 1] : 0;
            r->d[i] = (u[i] >> s) | (hi << (32 - s));
        }
    }
    r->len = n;
    r->sign = n ? 1 : 0;
    bi_trim(r);
    free(u);
    free(v);
    free(qd);
    return 0;
}

int ecs_bi_div_exact(ecs_bi *q, const ecs_bi *a, const ecs_bi *b) {
    ecs_bi r;
    ecs_bi_init(&r);
    int rc = ecs_bi_divmod_pos(a, b, q, &r);
    if (rc != 0 || r.len != 0) { ecs_bi_free(&r); return -1; }
    ecs_bi_free(&r);
    return 0;
}

char *ecs_bi_to_string(const ecs_bi *x) {
    if (x->sign == 0) {
        char *s = (char *)malloc(2);
        if (!s) abort();
        s[0] = '0'; s[1] = '\0';
        return s;
    }
    ecs_bi t;
    ecs_bi_init(&t);
    ecs_bi_copy(&t, x);
    /* a 32-bit limb holds up to 10 decimal digits; the chunk loop can emit 9 digits per chunk */
    char *buf = (char *)malloc(t.len * 10 + 16);
    if (!buf) abort();
    size_t pos = 0;
    while (t.len > 0) {
        uint32_t rem = ecs_bi_div_small(&t, 1000000000u);
        for (int k = 0; k < 9; ++k) {
            buf[pos++] = (char)('0' + rem % 10);
            rem /= 10;
        }
    }
    while (pos > 1 && buf[pos - 1] == '0') pos--;
    if (x->sign < 0) buf[pos++] = '-';
    for (size_t i = 0; i < pos / 2; ++i) {
        char c = buf[i]; buf[i] = buf[pos - 1 - i]; buf[pos - 1 - i] = c;
    }
    buf[pos] = '\0';
    ecs_bi_free(&t);
    return buf;
}

int ecs_bi_from_string(ecs_bi *x, const char *s) {
    ecs_bi_zero(x);
    const char *p = s;
    int sg = 1;
    if (*p == '+' || *p == '-') { if (*p == '-') sg = -1; ++p; }
    if (!*p) return -1;
    for (; *p; ++p) if (*p < '0' || *p > '9') return -1;
    size_t n = strlen(s);
    const char *q = s;
    if (*q == '+' || *q == '-') ++q;
    size_t remdigits = n - (size_t)(q - s);
    while (remdigits > 0) {
        size_t take = remdigits > 9 ? 9 : remdigits;
        uint32_t chunk = 0, mul = 1;
        for (size_t k = 0; k < take; ++k) {
            chunk = chunk * 10 + (uint32_t)(q[k] - '0');
            mul *= 10;
        }
        ecs_bi_mul_small(x, mul);
        ecs_bi_add_small(x, chunk);
        q += take;
        remdigits -= take;
    }
    if (x->len) x->sign = sg;
    return 0;
}
