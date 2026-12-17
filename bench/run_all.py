#!/usr/bin/env python3
"""Run all native benchmarks (interleaved, identical binaries) + the Python reference timings.

Writes bench/results.json and prints a markdown table.
Run from anywhere:  python3 bench/run_all.py [rounds]
"""
import json
import os
import random
import statistics
import subprocess
import sys
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
NATIVE = {"go": os.path.join(ROOT, "go", "ecsbench"),
          "cpp": os.path.join(ROOT, "cpp", "ecsbench"),
          "c": os.path.join(ROOT, "c", "ecsbench")}

INSTANCES = [
    ("6x5", 30, 1), ("6x10", 60, 1), ("10x10 cap1", 100, 1), ("(25,12,12)", 49, 1),
    ("10x10 cap2", 100, 2), ("1..8", 36, 1), ("1..10", 55, 1), ("1..12", 78, 1),
    ("1..15", 120, 1), ("1..20", 210, 1), ("1..25", 325, 1),
]


def parse_native(out):
    res = {}
    for line in out.strip().splitlines()[1:]:
        parts = line.split()
        name = " ".join(parts[:-4])
        res[name] = (float(parts[-2]), float(parts[-1]))
    return res


def counts_for(name):
    if name.startswith("6x"):
        return [6] * int(name.split("x")[1])
    if name.startswith("10x10"):
        return [10] * 10
    if name == "(25,12,12)":
        return [25, 12, 12]
    if name.startswith("1.."):
        return list(range(1, int(name.split("..")[1]) + 1))
    raise KeyError(name)


def python_timings(reps=3):
    sys.path.insert(0, os.path.join(ROOT, "python"))
    import ecs
    rng = random.Random(42)
    out = {}
    for name, _, cap in INSTANCES:
        counts = counts_for(name)
        caps = [cap] * len(counts)
        colds, warms = [], []
        for _ in range(reps):
            ecs._T_CACHE.clear()
            ecs._S_CACHE.clear()
            t = time.perf_counter()
            ecs.exact_shuffle(counts, caps, rng=rng)
            colds.append((time.perf_counter() - t) * 1000)
        for _ in range(reps):
            t = time.perf_counter()
            ecs.exact_shuffle(counts, caps, rng=rng)
            warms.append((time.perf_counter() - t) * 1000)
        out[name] = (statistics.median(colds), statistics.median(warms))
    return out


def main():
    rounds = int(sys.argv[1]) if len(sys.argv) > 1 else 3
    native_runs = {k: [] for k in NATIVE}
    for _ in range(rounds):
        for k, binary in NATIVE.items():
            out = subprocess.run([binary], capture_output=True, text=True, check=True).stdout
            native_runs[k].append(parse_native(out))
    results = {"instances": [], "note": "median over %d interleaved rounds; each value is a median of 3 single-shuffle timings (ms)" % rounds}
    py = python_timings()
    names = [n for n, _, _ in INSTANCES]
    for name, N, cap in INSTANCES:
        row = {"name": name, "N": N, "caps": cap, "python_cold": round(py[name][0], 2), "python_warm": round(py[name][1], 2)}
        for k in NATIVE:
            cold = statistics.median(r[name][0] for r in native_runs[k] if name in r)
            warm = statistics.median(r[name][1] for r in native_runs[k] if name in r)
            row[k + "_cold"] = round(cold, 2)
            row[k + "_warm"] = round(warm, 2)
        results["instances"].append(row)
    out_path = os.path.join(ROOT, "bench", "results.json")
    with open(out_path, "w") as f:
        json.dump(results, f, indent=2)
    print("| instance | N | caps | Python cold | Go cold | C++ cold | C cold |")
    print("|---|---:|---:|---:|---:|---:|---:|")
    for r in results["instances"]:
        print(f"| {r['name']} | {r['N']} | {r['caps']} | {r['python_cold']:.1f} ms | {r['go_cold']:.2f} ms | {r['cpp_cold']:.2f} ms | {r['c_cold']:.2f} ms |")
    print("wrote", out_path)


if __name__ == "__main__":
    main()
