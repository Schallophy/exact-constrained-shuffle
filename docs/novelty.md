# Novelty audit & related work

We want to be precise about what is **classical**, what **already existed**, and what this
repository **adds**. "Nobody has ever written this" is not something we can prove; here is the
honest landscape as of December 2026.

## 1. Classical ingredients (not invented here)

- **Smirnov words** (words over an alphabet with no two equal adjacent letters) and their
  enumeration: classical combinatorics (Smirnov 1900s-era; Carlitz–Scoville–Vaughan 1976 run
  theorem; Goulden–Jackson cluster method). The generating function
  `S(z) = 1/(1 − Σ z_i/(1+z_i))` is textbook analytic combinatorics.
- **Simon Newcomb's problem**: counting multiset permutations with prescribed multiplicities and
  forbidden adjacencies, via inclusion–exclusion over glued blocks (`Σ_j multinomial · ∏ (−1)…
  C(n_i−1, j_i−1)`). Standard in enumerative combinatorics; also a well-known competitive
  programming exercise ("Counting Reorders", CSES Additional Problems) where a single inclusion–
  exclusion DP counts such strings.
- **Sequential conditional sampling / unranking**: if you can count completions of a state, you can
  sample uniformly by drawing each next symbol with probability proportional to the number of
  completions starting with it. This is a general paradigm (used for permutations, trees, words).
- **Run-cap inflation**: representing a word with bounded run lengths as a Smirnov word whose
  letters are inflated by runs of size ≤ r is the standard Goulden–Jackson / run-theorem
  substitution `z_i → z_i + … + z_i^r`.

## 2. Closest prior work we found

### 2.1 Exact sampler on Stack Overflow (2023)

Stack Overflow question 77050437, *"A shuffling algorithm that limits the number of consecutive
repetitions?"* (answer by user "tad" / community wiki, 2023) gives a correct **exact** sampler for
the global-cap case:

- State: the partition (histogram) of remaining letter frequencies + the remaining frequency of
  the previously used letter (+ remaining repeat allowance).
- Memoised recursion counts completions; sampling walks the counts and picks a category.
- Complexity: proportional to the number of reachable histogram states, which grows rapidly when
  the frequency **values** are distinct. Measured: 10×10 needs 923,771 states and 26.5 s;
  counts `1..10` (N=55) need 293,921 states and 6.5 s; counts `1..12` (N=78) did not finish within
  75 s. Only a single global cap is supported; there is no continuation state.

Small-instance counts agree with brute force and with ECS. This is the closest exact prior
algorithm we found.

### 2.2 Practical shufflers and randomization recipes (heuristic)

- **Rejection / retry** ("shuffle until no two adjacent are equal"): standard answers on Stack
  Overflow; works only when the valid fraction is not tiny.
- **Greedy with restarts** ("pick among allowed categories, redo if stuck"): common in playlist
  code; biased and fails often (see [benchmarks](benchmarks.md)).
- **R. van Asseldonk, "An algorithm for shuffling playlists" (2023)**: constructive algorithm for
  artist-cooldown shuffles that aims to be "optimal" in never repeating when avoidable and in
  spreading artists evenly. It is a heuristic in distribution terms (not uniform over all valid
  orders) and does not count completions.
- **Psychophysics / experiment builders** (PsychoPy forum threads, Testable "constrained condition
  order" recipe, E-Prime/PST "No Repeats on Consecutive Trials" samples, `chrplr/shuffle`):
  randomized-trial tools use "quasi-random" retries, swapping repairs or rejection; none of them
  offer exact uniform sampling with run caps.
- **MCMC / Metropolis repair** (e.g. the 2026 "vibe-shuffle" essay, which reports a total
  variation distance of ≈ 0.058 from its target on six-song libraries): approximate, and with an
  explicit statistical error.

### 2.3 Approximate / theoretical sampling

- **Sampling permutations satisfying constraints within the lopsided local lemma regime**
  (arXiv:2411.02750, 2024): polynomial-time *approximate* sampling for permutations with
  restricted positions / dense forbidden matrices — a different constraint type (positions, not
  adjacent equal categories), and approximate.
- **Exact sampling of permutations with a prescribed longest increasing subsequence length**
  (arXiv:2606.02263, 2026): exact sampling for another permutation statistic, showing that exact
  samplers are an active topic — not the adjacency-constrained multiset problem.
- **Boltzmann samplers / analytic combinatorics**: sample unconstrained Smirnov words by content
  *weights*, not by prescribed multiplicities; conditioning on exact content is expensive.
- **Pooled testing / group-testing queueing literature** and similar "batch" enumeration: unrelated.

## 3. What ECS adds

1. **A polynomial-time exact uniform sampler for content-prescribed run-capped words** (any
   `k`, any counts, per-category caps `r_i`), independent of the number of distinct frequency
   values. The oracle is the scaled-integer block-polynomial formula (★), computed from scratch in
   `O(N^2)` and maintained incrementally.
2. **The `R_c` chain trick**: for a candidate `c`, the whole sequence `W_c(0..m_c)` yields both
   "starts with `c`" weights and "does not start with `c`" counts through a short linear
   recurrence; coupled with `H = Q / T_c` (exact monic division of the cached product `Q`) and the
   factorial contraction `V_c[b] = Σ_a H[a](a+b)!`, all candidate weights follow in `O(N^2)`
   big-integer operations per step (`O(N^3)` per shuffle).
3. **Per-signature deduplication**: candidates with equal `(remaining count, cap)` share one
   completion chain (they have identical `T`, `H`, `V`, `W`, `R`). On symmetric instances this is
   up to a `k`-fold reduction; e.g. 10×10 drops from 306 ms to 47 ms (Python) and to ~8–10 ms
   (native).
4. **Per-category run caps** (not just one global maximum), **continuation state** `(previous
   category, trailing run length)` with support for a previous category outside the content, and
   **deterministic lexicographic unrank** with the same oracle.
5. **Exhaustive verification and four cross-checked implementations** (Python, Go, C++20, C11)
   with identical exact outputs and differential tests, plus a direct performance comparison with
   the 2023 exact sampler showing the state-explosion gap.

## 4. What we cannot claim

- We cannot prove that no paper or unpublished implementation contains a similar combination.
- The counting formula for the `r = 1` case is classical; the `r > 1` block-inflation form and
  the integer scaling are straightforward corollaries, not deep new mathematics.
- "Exact sampling by counting completions" is a standard paradigm; the contribution is making it
  **practical, polynomial, exact-integer, and general enough** (caps, continuation, unrank,
  deduplicated chains) with verified implementations.

## 5. References

- L. Carlitz, R. Scoville, T. Vaughan, *Enumeration of pairs of permutations and sequences*,
  Bull. AMS 80 (1974) / *Enumeration of pairs of sequences by rises, falls and levels* (1976).
- I. P. Goulden, D. M. Jackson, *Combinatorial Enumeration* (1983) — cluster method.
- P. Flajolet, R. Sedgewick, *Analytic Combinatorics* (2009), §II.4.2 (Smirnov words), §I.5.3.
- Simon Newcomb problem / MacMahon's inclusion–exclusion formulas for multiset derangements
  (words with no adjacent equal letters).
- CSES Additional Problems, *Counting Reorders* — counting such words by inclusion–exclusion DP.
- Stack Overflow #77050437, *"A shuffling algorithm that limits the number of consecutive
  repetitions?"* (2023) — closest exact sampler (histogram-memoised DP).
- R. van Asseldonk, *"An algorithm for shuffling playlists"* (2023),
  https://ruudvanasseldonk.com/2023/an-algorithm-for-shuffling-playlists
- *"vibe-shuffle"* (2026), https://iampreetdave.me/research/vibe-shuffle.pdf — Metropolis
  refinement for playlist shuffle; reports TV ≈ 0.058.
- arXiv:2411.02750 (2024), *Sampling permutations satisfying constraints within the lopsided
  local lemma regime*.
- arXiv:2606.02263 (2026), *Exact Sampling of Permutations with a Prescribed Longest Increasing
  Subsequence Length*.
- PsychoPy discourse, *"Randomize trial order without repeating stimuli twice in a row"*;
  Testable docs, *"Constrained condition order"*; PST support articles 30025 / 30028.