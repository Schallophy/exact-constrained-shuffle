# Exact Constrained Shuffle — algorithm notes

This document is the full technical description behind [the README](../README.md): the formal
model, the block-polynomial counting oracle, the conditional sampler, correctness proofs,
complexity and worked examples.

## 1. Model

- There are `k` categories. Category `i` has `n_i` **distinct** items (tracks, trials, questions).
  `N = Σ_i n_i`.
- Category `i` has a run cap `r_i ≥ 1`: no maximal consecutive run of category `i` may be longer
  than `r_i`. The default is `r_i = 1` (no two adjacent items share a category); `r_i = 2` means
  "at most two in a row", and so on.
- A **valid word** is a sequence of category ids of length `N` with content `n` (category `i`
  appears `n_i` times) in which every run respects the caps. `A(n)` denotes the number of valid
  words.

A shuffle of the concrete items is obtained by sampling a category word `w` uniformly from all
valid words and then, independently for every category, permuting that category's items uniformly
at random and filling category `i`'s slots in order. Every valid item permutation projects to a
category word with exactly `∏_i n_i!` preimages, so the composite output is uniform over all valid
item permutations. (`assign_tracks` in the libraries does the second step.)

**Feasibility.** A valid word exists only if `n_i ≤ r_i · (N − n_i + 1)` for every `i`: the `n_i`
items of category `i` form at most `N − n_i + 1` runs, each of length at most `r_i`. This
necessity condition is also sufficient in our exhaustive tests (all `k ≤ 4`, `N ≤ 7`,
`r_i ∈ {1, 2}`: 4,464 cases). The implementation does not rely on the criterion: feasibility is
decided exactly by `A(n) > 0`.

## 2. Counting oracle

### 2.1 Run decomposition

Cut a valid word into maximal runs. Replace each run of category `i` and length `s ∈ [1, r_i]` by a
single *block letter* `i` carrying the size `s`:

- the sequence of block letters is a **Smirnov word** (adjacent letters differ);
- for each category `i`, the sizes of its blocks form a composition of `n_i` into `j_i` positive
  parts, each at most `r_i`, where `j_i` is the number of `i`-blocks.

This is a bijection between valid words with content `n` and (Smirnov block word, block sizes).

### 2.2 Smirnov-word generating function

Every word (no constraints) is obtained from a Smirnov word by inflating each letter `i` into a
nonempty run of `i`'s, so with `z_i` marking the number of blocks of letter `i`

```
S(z) = 1 / (1 − Σ_i z_i / (1 + z_i)).
```

Write `u_i = z_i / (1 + z_i)`. Expanding `1 / (1 − Σ u_i)` gives

```
S(z) = Σ_{j_1,…,j_k ≥ 0} multinomial(J; j_1, …, j_k) ∏_i u_i^{j_i},      J = Σ_i j_i.
```

For a single letter, with `s` copies of it, using `u_i = z_i/(1+z_i)` and then substituting the
block-size generating function `z_i → x_i + x_i^2 + … + x_i^{r_i}`:

```
S^(s,r)[j] = Σ_{t=j}^{s} comp_r(s, t) · (−1)^(t−j) · C(t−1, j−1)      (1 ≤ j ≤ s),
S^(0,r)[0] = 1,
```

where `comp_r(s, t)` is the number of compositions of `s` into `t` positive parts each at most
`r` (`comp_r(s,t) = [u^s] (u + … + u^r)^t`). For `r = 1` this collapses to
`S^(s,1)[j] = (−1)^(s−j) C(s−1, j−1)`, the classical Simon Newcomb / Smirnov inclusion–exclusion
coefficient.

Extracting `[x^n]` from `S` multiplied by the block-size factors yields

```
A(n) = Σ_j multinomial(J; j_1, …, j_k) · ∏_i S^(n_i, r_i)[j_i].
```

### 2.3 Scaled integer polynomials

Define, for `0 ≤ j ≤ s`,

```
T^(s,r)[j] = S^(s,r)[j] · s! / j!          (integers;  T^(s,r)[s] = 1, so T is monic),
T^(0,r)    = [1].
```

Then the formula becomes a polynomial product followed by a factorial-weighted sum:

```
A(n) = ( Σ_J J! · [x^J] ∏_i T^(n_i, r_i)(x) ) / ∏_i n_i!.                    (★)
```

Every operation in (★) can be carried out in exact integers; the division by `∏ n_i!` is exact.
Equivalently, writing `F_i(x) = T^(n_i, r_i)(x) / n_i!` (an exponential generating function),
`A(n) = Σ_J J! · [x^J] ∏_i F_i(x)`.

**Worked example.** `n = (2, 1, 1)`, caps all 1. `T^(2,1)(x) = −2x + x^2`, `T^(1,1)(x) = x`.
Product: `−2x^3 + x^4`. Weighted sum: `3!·(−2) + 4!·1 = 12`. Divide by `2!·1!·1! = 2`:
`A = 6` (the valid words are `ABAC, ABCA, ACAB, ACBA, BACA, CABA`).

**Computation.** `comp_r` is computed by a sliding-window DP in `O(s^2)`; `S` and `T` in `O(s^2)`
small operations; the product of the `k` polynomials is an ordinary convolution of total degree
`N`. The polynomials `T^(s, r)` are cached per `(s, r)` (`r` clamped to `min(r, s)`), so repeated
counts and caps are cheap.

## 3. Sampling

### 3.1 Conditional weights

Maintain the remaining counts `m`, plus the continuation state `(p, ℓ)`: the prefix already ends
with category `p` repeated `ℓ` times (`p` may be absent when starting fresh, `ℓ = 0`).

For every candidate category `c` with `m_c > 0`, compute the chain (all counts except `c`'s fixed
to `m`):

```
W_c(s) = A( … , m_{c−1}, s, m_{c+1}, … )          for s = 0, 1, …, m_c
R_c(0) = W_c(0)
R_c(s) = W_c(s) − Σ_{j=1..min(r_c, s)} R_c(s − j)      (s = 1, …, m_c)
```

`W_c(s)` counts valid words with `c`-multiplicity `s`; `R_c(s)` counts those whose first letter is
**not** `c`. Indeed, a word starting with `c` begins with a run of `j ∈ [1, min(r_c, s)]` copies
of `c`, and deleting that run leaves a valid word with `c`-multiplicity `s − j` that does not
start with `c` (the empty remainder is counted by `R_c(0)`). Hence the number of words starting
with `c` is `W_c(s) − R_c(s) = Σ_j R_c(s − j)`.

The weight of drawing category `c` next is:

```
weight(c) = Σ_{j=1..min(r_c, m_c)} R_c(m_c − j)                 if c ≠ p  (or no continuation state),
weight(c) = Σ_{j=1..r_c − ℓ}       R_c(m_c − j)                 if c = p  (0 when ℓ ≥ r_c).
```

`weight(c)` is exactly the number of valid completions of the current state whose next letter is
`c`; `Z = Σ_c weight(c)` is the number of valid completions of the state (when no continuation
state is present, `Z = A(m)`).

### 3.2 The sampler

1. Validate feasibility (`A(n) > 0`); set `(p, ℓ) = (⊥, 0)` or the caller's continuation state.
2. While items remain: compute `weight(c)` for all `c` (exact integers); draw
   `u ∈ [0, Z)` uniformly; pick the category `c` whose weight interval contains `u`; emit `c`,
   decrement `m_c`, update `(p, ℓ)` (`ℓ ← ℓ+1` if `c = p`, else `(p, ℓ) ← (c, 1)`).
3. To fill concrete items, call `assign_tracks`.

**Correctness (uniformity).** At each step,

```
P(next = c | prefix) = weight(c) / Z
                     = (# valid completions starting with c) / (# valid completions of the state).
```

Multiplying over the `N` steps telescopes: the probability of a valid word `w` is
`1 / A(n) · 1 · 1 · …` — precisely `1/A(n)`. Since every emitted choice has `weight(c) > 0` only
when a valid completion exists, the sampler never reaches a state with `Z = 0` from a feasible
start: it never retries, never backtracks and cannot dead-end.

**Deterministic unranking.** Because the weights are exact integers, replacing the random draw by
a rank `rank ∈ [0, A(n))` and subtracting the weights preceding the chosen category yields the
`rank`-th valid word in lexicographic order (`unrank`). Sampling a uniform random rank and
unranking it is equivalent to the random sampler, and is reproducible and auditable.

## 4. Efficient weight computation

Naively evaluating (★) for every `(c, s)` at every step would be slow. The implementation uses:

**Scaled polynomials per signature.** For the current state, let `P_i = T^(m_i, r_i)`. Candidates
`c` and `c′` with the same `(m_c, r_c) = (m_{c′}, r_{c′})` have the same `P`, the same product of
the other factors `H = ∏_{i≠c} P_i`, and therefore the same `V`, `W_c(s)` and `R_c` chain. Compute
one chain per distinct signature `(m, r)` per step and reuse it for all candidates in the group
(only the `runLeft = r_c − ℓ` in the last weight formula differs).

**Exact monic division for `H`.** The full product `Q = ∏_i P_i` (scaled integer coefficients) is
maintained between steps. For each signature representative `c`, `H = Q / P_c` is computed by
exact long division; every `P_c` is monic (`P_c[deg] = 1`), so the quotient is an integer
polynomial. After emitting `c`, the product is updated as `Q ← H · T^(m_c − 1, r_c)` (an `O(N·m_c)`
convolution) and the `H` cache is cleared.

**Factorial contraction.** With `H = Q / P_c` (coefficients `H[a]`, degree `≤ N − m_c`), define

```
V_c[b] = Σ_a H[a] · (a + b)!           for b = 0 … m_c.
```

Then for every `s = 0 … m_c`,

```
W_c(s) = ( Σ_b T^(s, r_c)[b] · V_c[b] ) / ( s! · ∏_{i≠c} m_i! ).
```

The division is exact. With

```
T^(s, r_c)[j] = S^(s, r_c)[j] · s!/j!,
```

the formula is exactly (★) applied to the content with `c`-count `s`.

**Cost.** Per step and per distinct signature: `O((N − m_c)·m_c)` for `V`, `O(m_c^2)` for all
`W_c(s)`, `O(m_c · r_c)` for the `R_c` chain, plus `O(N·m_c)` for the polynomial division and
update. Summing over candidates gives `O(N^2)` big-integer multiplications per step and `O(N^3)`
per full shuffle, with `O(N)` divisions per step. Polynomials and factorials are memoised
(`O(N^2)` memory worst case). Integers have `O(N log k)` bits (plus `log N!` factors inside the
scaled representation).

## 5. Complexity summary

| Quantity | Cost |
|---|---|
| `A(n)` from scratch | `O(N^2)` multiplications (plus `T` polynomial construction, cached) |
| One `Weights` call | `O(N^2)` big-int multiplications, `O(N)` exact divisions |
| Full shuffle of `N` items | `O(N^3)` big-int operations, `O(N^2)` memory (polynomial cache) |
| `unrank` | same as a full shuffle |
| Feasibility | `A(n) > 0` (one counting call) |

## 6. Continuation state details

`previous` may be a category that is **not** among the categories with remaining items (for
example, the currently playing artist has no tracks left in the queue). In that case the sampler
appends a pseudo category with count `0` and cap `previous_cap` (default 1) so the run-cap rule
for `previous` is well-defined. With `previous_run = ℓ`, the category `previous` can be emitted
at most `max(0, r_previous − ℓ)` more times in a row; every other category is unrestricted except
by its own cap.

Verification: for every reachable state `(m, p, ℓ)` of the small test instances (482 states,
1,519 state/candidate pairs), the computed `weight(c)` equals the brute-force completion count
exactly.

## 7. Worked example with caps and continuation

`counts = (3, 2, 1)`, `caps = (2, 2, 1)`, `previous = 0` (category A), `previous_run = 1`.
Starting weights (completion counts) are reported by

```sh
ecs weights --counts 3,2,1 --caps 2,2,1 --prev 0 --run 1
```

Each weight is the number of valid words of content `(3,2,1)` that respect caps `(2,2,1)`, do not
begin with more than one additional `A`, and begin with the candidate category. The test suite
checks that these weights sum to the number of valid completions and that sampling according to
them is uniform (χ² tests for `ell = 1` and `ell = 2`).