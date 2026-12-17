# Contributing

Thanks for taking the time to improve Exact Constrained Shuffle!

## Project layout

| Path | What it is |
|---|---|
| `python/` | Reference implementation (readable, slow, exact) and test suite |
| `go/` | Go library, CLI (`cmd/ecs`), benchmark (`cmd/ecsbench`) |
| `cpp/` | C++20 library + CLI, zero external dependencies |
| `c/` | Portable ISO C11 library + CLI, zero external dependencies |
| `bench/` | Benchmark driver (`run_all.py`) and results (`results.json`) |
| `docs/` | Algorithm derivation, benchmarks, novelty audit, launch kit |
| `scripts/` | SVG asset generator |

## Ground rules

- **The sampling weights must stay exact integers.** No floating point in any decision path.
  If you add an optimized code path, it must produce bit-identical `Weights` output.
- **Every implementation must pass the same suite** and agree with the Python reference
  (`difftest.py` in each language directory) and with each other (`crosscheck.py`).
- **New behaviour needs tests first.** Useful oracles: brute-force enumeration on small
  contents, exact completion counts per state, chi-square tests, lexicographic unrank.
- Keep C11 portable: no compiler extensions (no `__int128`, no VLAs, no POSIX-only APIs in
  the library). C++20 must compile with `-Wall -Wextra`.

## Running everything

```sh
make test          # Python, Go, C, C++ suites + cross-language differential tests
make bench         # interleaved benchmarks -> bench/results.json
make assets        # regenerate SVG assets from results
```

## Adding a language binding

Implement `countValid`, a sampler exposing exact `Weights`, and `Unrank`, then add a
`difftest.py` (against `python/ecs.py`) and wire it into `crosscheck.py`. Open an issue
first if you are unsure about the API shape.

## Commit messages

Short imperative subject, then a body explaining *why*. Mention which suites you ran.
