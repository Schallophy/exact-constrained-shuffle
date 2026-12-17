#!/usr/bin/env python3
"""Cross-check the C binary against the Go and C++ binaries on medium instances (count + all weights)."""
import os, random, subprocess

HERE = os.path.dirname(os.path.abspath(__file__))
PEERS = [p for p in ("../go/ecs", "../cpp/ecs") if os.path.exists(os.path.join(HERE, p))]
C_BIN = os.path.join(HERE, "ecs")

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
    cval = run(C_BIN, args)
    for peer in PEERS:
        pval = run(os.path.join(HERE, peer), args)
        assert pval == cval, ("count mismatch vs", peer, counts, caps, pval, cval)
    checked += 1
    if int(cval) > 0:
        cw = run(C_BIN, wargs)
        for peer in PEERS:
            pw = run(os.path.join(HERE, peer), wargs)
            assert pw == cw, ("weights mismatch vs", peer, counts, caps, pw[:120], cw[:120])
print(f"cross-check OK: {checked} medium instances; C matches {', '.join(PEERS)} (counts and first-step weights)")
