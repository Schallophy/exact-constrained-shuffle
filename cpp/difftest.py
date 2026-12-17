#!/usr/bin/env python3
"""Differential test: Go native CLI (./ecs) against the Python reference (../smirnov_shuffle.py).

Compares CountValid on every instance and all first-step weights (including caps and
continuation options) on every feasible instance.

Run from this directory after: go build -o ecs ./cmd/ecs
"""
import os
import random
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(HERE), "python"))
from ecs import count_valid, ExactConstrainedShuffle  # noqa: E402

ECS = os.path.join(HERE, "ecs")


def fmt(xs):
    return ",".join(str(x) for x in xs)


def run(args):
    return subprocess.run([ECS] + args, capture_output=True, text=True, check=True).stdout.strip()


def main():
    rng = random.Random(20261217)
    checked = feasible_checked = 0
    for _ in range(80):
        k = rng.randint(1, 6)
        counts = [rng.randint(0, 7) for _ in range(k)]
        if sum(counts) == 0:
            counts[rng.randrange(k)] = rng.randint(1, 5)
        caps = None if rng.random() < 0.4 else [rng.randint(1, 3) for _ in range(k)]
        prev = None
        run_len = 0
        prev_cap = 1
        if rng.random() < 0.4:
            if rng.random() < 0.5:
                prev = rng.randrange(k)
            else:
                prev = k + rng.randint(0, 1)  # category not in counts
                prev_cap = rng.randint(1, 2)
            run_len = rng.randint(1, caps[prev] if (caps and prev < k) else 2)

        caps_eff = caps if caps is not None else [1] * k
        want_count = count_valid(counts, caps_eff)
        args = ["count", "--counts", fmt(counts)]
        if caps is not None:
            args += ["--caps", fmt(caps)]
        got_count = int(run(args))
        assert got_count == want_count, (counts, caps, got_count, want_count)
        checked += 1

        if want_count == 0:
            continue
        s = ExactConstrainedShuffle(counts, caps, previous=prev, previous_run=run_len, previous_cap=prev_cap)
        want_w, want_z = s.weights()
        wargs = ["weights", "--counts", fmt(counts)]
        if caps is not None:
            wargs += ["--caps", fmt(caps)]
        if prev is not None:
            wargs += ["--prev", str(prev), "--run", str(run_len if run_len > 0 else 1), "--prev-cap", str(prev_cap)]
        got_w = [int(x) for x in run(wargs).split()]
        assert got_w == want_w, ("weights mismatch", counts, caps, prev, run_len, prev_cap, got_w, want_w)
        assert sum(got_w) == want_z
        feasible_checked += 1
    print(f"differential test OK: {checked} counts match, {feasible_checked} first-step weight vectors match")


if __name__ == "__main__":
    main()
