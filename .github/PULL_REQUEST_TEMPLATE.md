## Summary

<!-- What does this PR change and why? -->

## Checklist

- [ ] Weights are still exact integers (no floating point in any decision path)
- [ ] `make test` passes locally (Python, Go, C, C++ suites + differential tests)
- [ ] New behaviour has tests (brute force / exact weights / chi-square / unrank)
- [ ] `docs/algorithm.md` or `docs/benchmarks.md` updated if the algorithm or numbers changed
- [ ] `bench/results.json` and `assets/benchmark.svg` regenerated if performance changed
