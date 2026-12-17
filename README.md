<p align="center">
  <img src="assets/banner.svg" alt="Exact Constrained Shuffle — exact uniform random permutations where neighbours never repeat" width="100%">
</p>

<p align="center">
  <a href="https://github.com/Schallophy/exact-constrained-shuffle/actions/workflows/ci.yml"><img src="https://github.com/Schallophy/exact-constrained-shuffle/actions/workflows/ci.yml/badge.svg" alt="CI"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-MIT-22c55e.svg" alt="License: MIT"></a>
  <img src="https://img.shields.io/badge/Python-3.9%2B-3776AB.svg" alt="Python 3.9+">
  <img src="https://img.shields.io/badge/Go-1.22%2B-00ADD8.svg" alt="Go 1.22+">
  <img src="https://img.shields.io/badge/C%2B%2B20-zero%20deps-00599C.svg" alt="C++20">
  <img src="https://img.shields.io/badge/C11-portable%20%C2%B7%20no%20deps-A8B9CC.svg" alt="C11">
  <img src="https://img.shields.io/badge/PRs-welcome-brightgreen.svg" alt="PRs welcome">
</p>

<h1 align="center">Exact Constrained Shuffle (ECS)</h1>

<p align="center">
  <b>Shuffle without repeats — uniformly, exactly, every time.</b><br>
  No same artist twice in a row. No condition three times in a row.<br>
  No retry loops. No bias. No dead ends. No floating point.
</p>

<p align="center">
  <a href="#quick-start">Quick start</a> ·
  <a href="#benchmarks">Benchmarks</a> ·
  <a href="#how-it-works">How it works</a> ·
  <a href="#faq">FAQ</a> ·
  <a href="README.zh-CN.md">中文 README</a>
</p>

---

**Exact Constrained Shuffle** samples **uniformly at random** from all permutations of a multiset in which no two adjacent items come from the same category — or, more generally, no category repeats more than `r_i` times in a row.

It solves a real problem that "shuffle until it looks right" does not:

| Use case | Constraint |
|---|---|
| 🎵 **Playlists** | Same artist never plays back-to-back; keep playing from the current track with the same guarantee |
| 🧪 **Experiments & trials** | Randomize stimulus / condition order with fixed counts and "no more than 2 in a row" (psychology, neuroscience, clinical, A/B) |
| 🎮 **Game & content pacing** | Interleave categories without clumping, uniformly over all valid sequences |
| 📚 **Learning & scheduling** | Interleave question types or topics under exact counts |

> **Why not just retry?** Rejection sampling needs **6×10¹³** shuffles on one tight 49-item instance. Greedy shuffles dead-end in **8–56%** of runs and stay **biased** when they succeed (TV up to 0.36). MCMC repairs are approximate. ECS computes **exact completion counts** and samples one item at a time with exact integer probabilities. It never retries, never backtracks, and never paints itself into a corner.

<p align="center">
  <img src="assets/bias.svg" alt="Greedy baselines: dead-end rates and bias compared to Exact Constrained Shuffle" width="100%">
</p>

## Contents

- [Quick start](#quick-start)
- [Benchmarks](#benchmarks)
- [How it works](#how-it-works)
- [Verification](#verification)
- [API overview](#api-overview)
- [FAQ](#faq)
- [Roadmap & limits](#roadmap--limits)
- [Documentation](#documentation)
- [Citation](#citation)
- [Contributing](#contributing)

## Quick start

<p align="center">
  <img src="assets/terminal.svg" alt="Terminal demo: ecs count, ecs shuffle, ecs unrank" width="100%">
</p>

The three native builds share one CLI (`ecs`). Build them with a C/C++ compiler and Go:

```sh
git clone https://github.com/Schallophy/exact-constrained-shuffle
cd exact-constrained-shuffle

# Go (stdlib only)
cd go && go build -o ecs ./cmd/ecs

# C++20 (zero dependencies)
cd cpp && make

# C11 (portable ISO C, zero dependencies)
cd c && make
```

Then:

```sh
./ecs count   --counts 7,3,3                       # 20 valid category words
./ecs shuffle --counts 6,6,6,6,6 --seed 1          # 5 artists × 6 tracks, no repeat
./ecs shuffle --counts 10,10,10,10,10 --caps 2,2,2,2,2 --prev 0 --run 1
./ecs unrank  --counts 2,2,1 --rank 0              # 0 1 0 1 2
```

Or use the Python reference (no install needed, pure standard library):

```python
from ecs import exact_shuffle, assign_tracks, unrank, count_valid

# "No same artist twice in a row" for 5 artists with 6 tracks each
word = exact_shuffle([6, 6, 6, 6, 6])                  # e.g. [1, 4, 2, 3, 1, 0, ...]
tracks = [[f"artist{i}-track{j}" for j in range(6)] for i in range(5)]
playlist = assign_tracks(word, tracks)                 # 30 concrete tracks, uniform over all valid orders

count_valid([2, 2, 1])                                 # 12 valid category words
unrank([2, 2, 1], rank=0)                              # [0, 1, 0, 1, 2]  (lexicographic unranking)
```

```sh
cd python && python3 test_ecs.py                       # exhaustive + chi-square tests
```

## Benchmarks

Cold-cache time for **one complete shuffle** (median of 3 interleaved rounds; each round is a median of 3 shuffles; Apple Silicon arm64, single thread; Go 1.26 / Apple clang / C11 `-O3`). Full methodology and warm-cache numbers: [docs/benchmarks.md](docs/benchmarks.md).

| Instance | N | caps | Python | Go | C++ | C |
|---|---:|---:|---:|---:|---:|---:|
| 6 artists × 5 | 30 | 1 | 2.2 ms | 0.30 ms | 0.40 ms | 0.30 ms |
| 10 artists × 6 | 60 | 1 | 9.9 ms | 1.40 ms | 1.80 ms | 1.50 ms |
| 10 artists × 10 | 100 | 1 | 47.1 ms | 9.50 ms | 8.00 ms | 9.10 ms |
| (25, 12, 12), tight | 49 | 1 | 10.8 ms | 2.10 ms | 1.80 ms | 1.60 ms |
| 10 artists × 10 | 100 | 2 | 41.3 ms | 7.90 ms | 7.40 ms | 8.30 ms |
| counts 1..15, all distinct | 120 | 1 | 127 ms | 26.7 ms | 25.8 ms | 33.3 ms |
| counts 1..20 | 210 | 1 | 896 ms | 166 ms | 186 ms | 333 ms |
| counts 1..25 | 325 | 1 | 4.74 s | 0.83 s | 1.13 s | 2.45 s |

<p align="center">
  <img src="assets/benchmark.svg" alt="Benchmark chart: Python vs Go vs C++ vs C single shuffle timings" width="100%">
</p>

For comparison on the same instances:

- **Rejection sampling** (shuffle uniformly, retry if invalid) needs **238** shuffles on average for 5 artists × 6, **12,486** for 10 artists × 10, and **6.3×10¹³** for the tight (25, 12, 12) instance.
- **Greedy shuffles** dead-end on 8–56% of runs and are biased (TV distance from uniform up to 0.36 even when they succeed).
- The closest exact prior implementation (a memory-memoized histogram DP posted on Stack Overflow in 2023) needs 26.5 s and 923,771 states for 10 artists × 10, and does not finish counts 1..12 (N=78) within 75 s. ECS handles counts 1..25 (N=325) in 0.83 s (Go).

## How it works

<p align="center">
  <img src="assets/pipeline.svg" alt="ECS pipeline: content and caps, completion oracle, candidate weights, sample and update" width="100%">
</p>

Let category `i` have `n_i` items, `N = Σ n_i`, and run cap `r_i` (default `r_i = 1`: no two adjacent items from the same category). The number of valid category words is

```
A(n) = ( Σ_J J! · [x^J] ∏_i T^(n_i, r_i)(x) ) / ∏_i n_i!
T^(s,r)[j] = S^(s,r)[j] · s!/j!,    S^(s,r)[j] = Σ_{t=j..s} comp_r(s,t) (−1)^(t−j) C(t−1, j−1)
```

where `comp_r(s,t)` counts compositions of `s` into `t` parts of size at most `r`. This is classical Smirnov-word / Simon Newcomb enumeration, generalised to per-category run caps via block inflation. Every coefficient is an **integer** (the polynomial `T` is monic), so everything is exact arbitrary-precision arithmetic — no floats anywhere.

**Sampling, one category at a time.** For each candidate category `c`, the algorithm needs the number of valid completions that start with `c`. Fix all counts except `c`'s and let `W_c(s)` be the number of valid words when `c` appears `s` times. Then

```
R_c(0) = W_c(0),   R_c(s) = W_c(s) − Σ_{j=1..min(r_c,s)} R_c(s−j)
```

counts valid words whose first category is **not** `c`. The weight of placing `c` next is `Σ_j R_c(m_c − j)`, and given continuation state `(previous category p, trailing run ℓ)` the state allows at most `r_p − ℓ` more copies of `p`. Drawing the next category with probability proportional to its exact weight makes the conditional probability equal to `(# completions starting with c) / (# completions of this state)`; telescoping over `N` steps gives probability exactly `1 / A(n)` to every valid word. Again: exact integers only.

**Fast updates.** The products `Q = ∏ T_i` are kept between steps; `Q / T_c` is an exact division by a monic polynomial; `V_c[b] = Σ_a H[a]·(a+b)!` contracts the remaining product with factorials; categories with the same `(remaining count, cap)` share the same chain (computed once per signature). Cost is `O(N³)` big-integer operations overall (a few milliseconds to ~1 second for playlists of 30–325 items).

Full derivation, proofs, worked examples and complexity analysis: **[docs/algorithm.md](docs/algorithm.md)**. Novelty audit and prior art: **[docs/novelty.md](docs/novelty.md)**.

## Verification

All implementations pass the same test suite and agree with each other bit for bit:

- **4,464** exhaustive `(counts, caps)` cases (k ≤ 4, N ≤ 7, caps ∈ {1,2}) match brute-force enumeration exactly.
- **482 states / 1,519 (state, candidate) pairs**: every `Weights` entry equals the brute-force completion count (including mixed caps and continuation states).
- **χ² uniformity tests** (`(2,2,1)`, `(2,2,2)`, `(2,2,1,1)`, `(3,2,1)` with mixed caps, `(3,3)` cap 2, boundary `(7,3,3)`, distinct counts `(1,2,3)`) and continuation tests — all pass.
- **Boundary instance** `(25,12,12)`: `A(n) = C(24,12) = 2,704,156`; 100 samples are all forced-alternating as required.
- **`unrank`** enumerates ranks `0..A−1` to the brute-force word set in lexicographic order.
- **Differential tests**: Go, C++ and C CLIs vs the Python reference on 80 randomised instances (counts + 54 exact first-step weight vectors); cross-checks between Go, C++ and C on 25 medium instances.
- **C and C++ BigInt self-tests**: Knuth Algorithm D division vs a bit-at-a-time reference on 20,000 random cases; the C test suite is clean under ASan, UBSan and LeakSanitizer.

```sh
make test      # every suite + all cross-language checks
```

## API overview

| | Python (`python/ecs.py`) | Go (`go/`) | C++ (`cpp/ecs.hpp`) | C (`c/ecs.h`) |
|---|---|---|---|---|
| Count valid words | `count_valid(counts, caps)` | `CountValid(counts, caps)` | `ecs::countValid` | `ecs_count_valid` |
| Feasibility | `count_valid(...) > 0` | `Feasible` | `ecs::feasible` | `ecs_count_valid > 0` |
| Sampler | `ExactConstrainedShuffle` | `NewSampler` | `ecs::Sampler` | `ecs_sampler_new` |
| Exact weights | `sampler.weights()` | `Sampler.Weights()` | `Sampler::weights` | `ecs_sampler_weights` |
| Shuffle | `exact_shuffle(counts, caps, previous, previous_run)` | `ExactShuffle(counts, Options{...}, rng)` | `ecs::exactShuffle` | `ecs_sampler_shuffle` |
| Deterministic unrank | `unrank(counts, caps, rank)` | `Unrank` | `ecs::unrank` | `ecs_unrank` |
| Fill concrete items | `assign_tracks(word, tracks)` | `AssignTracks[T]` | `assignTracks<T>` | `ecs_assign_tracks` |

Options accepted by every sampler: `caps` (per-category max run length, default all 1), `previous` (category of the item already at the end of the prefix; may be outside the categories), `previous_run` (trailing run length), `previous_cap`.

Go library usage:

```go
s, _ := ecs.NewSampler([]int{6, 6, 6, 6, 6}, ecs.Options{})
rng := rand.New(rand.NewSource(1))
word, err := s.Shuffle(rng)                // []int category ids, exact uniform
items, err := ecs.AssignTracks(word, tracks, rng)
```

C library usage:

```c
uint64_t rng[4];
ecs_rng_seed(rng, 1);
int counts[5] = {6, 6, 6, 6, 6};
ecs_options opt = {0};
opt.previous = -1;
ecs_sampler *s = ecs_sampler_new(counts, 5, &opt, NULL);
int out[32];
int n = ecs_sampler_shuffle(s, rng, out, 32);
ecs_sampler_free(s);
```

## FAQ

**How do I shuffle a playlist so the same artist never plays twice in a row?**
Count the tracks per artist, call `exact_shuffle([n_1, …, n_k])`, then `assign_tracks(word, tracks_by_artist)`. Each artist's tracks are placed with a random intra-artist permutation, so every valid track order is equally likely. To keep the current track playing without conflict, pass `previous=<artist of current track>, previous_run=1`.

**Is `random.shuffle` + retry until valid good enough?**
No. The probability that a random shuffle is already valid decays quickly: 0.42% for 5 artists × 6 tracks (≈238 retries on average), 0.008% for 10 artists × 10 (≈12,486 retries), and 1.6×10⁻¹⁴ (≈6.3×10¹³ retries) for the tight `(25,12,12)` instance. On feasible but tight counts it practically never terminates.

**What about greedy shuffles ("pick a random allowed artist weighted by remaining tracks")?**
They get stuck: dead-end rates are 19–56% on small/medium instances depending on the variant, and the distribution after retrying until success is still biased (total variation distance up to 0.36 at N=8, 0.12–0.28 even for the weighted variant). ECS never gets stuck and is exactly uniform.

**How do I randomize trials with "no more than two in a row of the same condition"?**
Pass `caps=[2, 2, …]` (or per-category caps). This generalises Smirnov words to run-capped words; the count oracle and sampler handle it natively (χ²-tested for `(3,2,1)` with caps `(2,2,1)`).

**Is the output *really* uniform, or just "random-looking"?**
Exactly uniform over all valid category sequences. The sampler draws each next category with probability = (number of valid completions starting with that category) / (number of valid completions of the current state), computed with exact integers. The product of these conditionals is 1/A(n) for every valid word — no floating-point rounding and no rejections. Tests compare weights against brute-force completions on every reachable state and run χ² tests end to end.

**Can I reproduce a specific shuffle or audit it?**
Yes. `unrank(counts, caps, rank)` maps any integer `0 ≤ rank < A(n)` to the corresponding valid word in lexicographic order, deterministically. Draw a uniform random `rank` and unrank it for an auditable, reproducible randomization; each native CLI also accepts `--seed`.

**Does it support continuing the queue from the current track?**
Yes: `previous` (optionally with `previous_run`, `previous_cap`) puts the sampler in the state "the prefix already ends with `previous` repeated `previous_run` times". If the previous category is not among `counts` (e.g., that artist has no remaining tracks), `previous_cap` sets its run cap.

**What is the complexity? Which language should I use?**
`O(N³)` big-integer operations for one full shuffle (O(N²) per item), exact integers of roughly `O(N log k)`-bit size. For typical playlists/experiments (N ≤ a few hundred) the native versions finish in milliseconds to under a second; the Python reference is 5–20× slower and mainly exists for readability and as the test oracle. Go is fastest on large inputs in our measurements; C++ is close; the C version is portable ISO C11 and usually within 2–3× of Go.

**Why is there no weighted (non-uniform) variant, or "at least `d` apart" spacing?**
Out of scope for v0.1 (see roadmap). Run caps constrain adjacent repeats (any `r_i`); general distance-`d` constraints, weighted sampling and partial playlists are natural follow-ups.

**Can I sample only `L < N` items out of the pool?**
Not yet (roadmap). The current API uses fixed content: every item is placed exactly once.

## Roadmap & limits

- [x] Exact uniform sampling, per-category caps, continuation state, deterministic unrank, track assignment
- [x] Python, Go, C++20, C11 implementations, all cross-checked
- [x] Per-signature weight deduplication (`(count, cap)` groups share chains)
- [ ] Uniform sampling of partial sequences (choose `L < N` items without replacement, no-repeat constraint)
- [ ] Weighted distributions (Boltzmann / size-biased items)
- [ ] Constraints beyond adjacency (e.g., minimum separation `d > 1` between equal categories)
- [ ] Language bindings (Rust, WASM, Swift, Kotlin) and PyPI / crates.io / pkg.go.dev releases

Known limits: the integer model counts category sequences, so distinct items within a category are interchangeable until `assign_tracks`; feasibility is decided by `A(n) > 0` (no separate closed-form check is needed); package-level caches are not thread-safe; the C/C++/Go native CLI flags are compatible, but seeded sequences differ across languages because each uses its own PRNG.

## Documentation

- [docs/algorithm.md](docs/algorithm.md) — formal model, block-polynomial derivation, R-chain sampler, correctness proofs, complexity, worked examples
- [docs/benchmarks.md](docs/benchmarks.md) — methodology, full cold/warm tables, baselines, prior-art comparison
- [docs/novelty.md](docs/novelty.md) — what is classical, closest prior art, what ECS adds, references
- [docs/launch-kit.md](docs/launch-kit.md) — repository description, topics, SEO keyword map, announcement drafts

## Citation

```bibtex
@software{exact_constrained_shuffle,
  title  = {Exact Constrained Shuffle (ECS): exact uniform sampling of run-capped multiset permutations},
  author = {Schallophy},
  year   = {2026},
  url    = {https://github.com/Schallophy/exact-constrained-shuffle},
  note   = {Version 0.1.0, MIT License}
}
```

Machine-readable metadata is in [CITATION.cff](CITATION.cff).

## Contributing

Issues and PRs are welcome — see [CONTRIBUTING.md](CONTRIBUTING.md). The ground rules are short: weights stay exact integers, every new code path must produce identical weights, and every implementation must pass the same suite plus the differential checks.

If this saved you from a retry loop or a biased shuffle, **a ⭐ helps other people find it.**

## License

[MIT](LICENSE) © 2026 Schallophy