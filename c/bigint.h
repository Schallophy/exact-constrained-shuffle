/* Portable ISO C11 arbitrary-precision signed integers (base 2^32 limbs).
 * Schoolbook multiplication, Knuth Algorithm D division. No extensions, no dependencies. */
#ifndef ECS_BIGINT_H
#define ECS_BIGINT_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
    int sign;        /* -1, 0, +1 */
    size_t len;      /* limbs in use */
    size_t cap;      /* allocated limbs */
    uint32_t *d;     /* little-endian base 2^32, no trailing zero limbs; NULL iff cap == 0 */
} ecs_bi;

void ecs_bi_init(ecs_bi *x);
void ecs_bi_free(ecs_bi *x);
void ecs_bi_reserve(ecs_bi *x, size_t n);
void ecs_bi_zero(ecs_bi *x);
void ecs_bi_set_i64(ecs_bi *x, int64_t v);
void ecs_bi_set_u64(ecs_bi *x, uint64_t v);
void ecs_bi_copy(ecs_bi *dst, const ecs_bi *src);
void ecs_bi_move(ecs_bi *dst, ecs_bi *src);
int ecs_bi_is_zero(const ecs_bi *x);
int ecs_bi_cmp(const ecs_bi *a, const ecs_bi *b);
int ecs_bi_cmp_mag(const uint32_t *a, size_t an, const uint32_t *b, size_t bn);
void ecs_bi_add_assign(ecs_bi *acc, const ecs_bi *b);
void ecs_bi_sub_assign(ecs_bi *acc, const ecs_bi *b);
/* acc += (negate ? -1 : +1) * a * b  (single-threaded scratch buffer inside) */
void ecs_bi_addmul_assign(ecs_bi *acc, const ecs_bi *a, const ecs_bi *b, int negate);
void ecs_bi_mul_small(ecs_bi *x, uint32_t m);
void ecs_bi_add_small(ecs_bi *x, uint32_t v);
uint32_t ecs_bi_div_small(ecs_bi *x, uint32_t d); /* on |x| in place; returns |x| mod d */
int ecs_bi_divmod_pos(const ecs_bi *a, const ecs_bi *b, ecs_bi *q, ecs_bi *r); /* a>=0, b>0 */
int ecs_bi_div_exact(ecs_bi *q, const ecs_bi *a, const ecs_bi *b); /* 0 ok, -1 not exact/invalid */
char *ecs_bi_to_string(const ecs_bi *x); /* malloc'ed; caller frees */
int ecs_bi_from_string(ecs_bi *x, const char *s); /* 0 ok, -1 bad */

#endif
