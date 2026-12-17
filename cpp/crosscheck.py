#!/usr/bin/env python3
"""Cross-check the C++ and Go binaries on medium instances (count + all weights)."""
import os, random, subprocess

HERE = os.path.dirname(os.path.abspath(__file__))
GO = os.path.join(HERE, "..", "go", "ecs")
CPP = os.path.join(HERE, "ecs")

def run(binary, args):
    return subprocess.run([binary] + args, capture_output=True, text=True, check=True).stdout.strip()

rng = random.Random(777)
checked = 0
for it in range(25):
    k = rng.randint(2, 12)
    if it % 3 == 0:
        counts = [rng.randint(8, 25) for _ in range(rng.randint(2, 5))]
    else:
        counts = sorted([rng.randint(1, 12) for _ in range(k)], reverse=True)
        # make sure it is feasible for cap 1
        if max(counts) > (sum(counts) + 1) // 2:
            counts = [rng.randint(1, 7) for _ in range(k)]
    caps = None if rng.random() < 0.6 else [rng.randint(1, 3) for _ in counts]
    args = ["count", "--counts", ",".join(map(str, counts))]
    wargs = ["weights", "--counts", ",".join(map(str, counts))]
    if caps is not None:
        args += ["--caps", ",".join(map(str, caps))]
        wargs += ["--caps", ",".join(map(str, caps))]
    if rng.random() < 0.4:
        p = rng.randrange(len(counts) + 1)
        r = rng.randint(1, 2)
        for a in (args, wargs):
            a += ["--prev", str(p), "--run", str(r), "--prev-cap", str(r)]
    gc, cc = run(GO, args), run(CPP, args)
    assert gc == cc, ("count mismatch", counts, caps, gc, cc)
    checked += 1
    if int(gc) > 0:
        gw, cw = run(GO, wargs), run(CPP, wargs)
        assert gw == cw, ("weights mismatch", counts, caps, gw[:120], cw[:120])
print(f"cross-check OK: {checked} medium instances, counts and first-step weights match between Go and C++")
