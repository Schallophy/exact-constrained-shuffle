# exact-constrained-shuffle (Python reference)

Pure-standard-library reference implementation of **Exact Constrained Shuffle (ECS)**.
It favors readability and serves as the oracle for the differential tests of the Go, C++ and C
implementations. See the [main README](../README.md) for the problem, benchmarks and FAQ.

```python
from ecs import exact_shuffle, assign_tracks, unrank, count_valid

word = exact_shuffle([6, 6, 6, 6, 6])            # 5 artists × 6 tracks, no same artist twice
playlist = assign_tracks(word, tracks_by_artist) # concrete tracks, uniform over valid orders
count_valid([2, 2, 1])                           # 12
unrank([2, 2, 1], rank=0)                        # [0, 1, 0, 1, 2]
```

```sh
python3 test_ecs.py     # exhaustive + chi-square tests
python3 bench_ecs.py    # baselines: rejection sampling, greedy dead-ends and bias
```

Installable as a module: `pip install ./python`.
