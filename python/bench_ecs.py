"""Benchmarks and baseline comparisons for the exact constrained shuffle."""
import random, time, math
from collections import Counter
from math import factorial
from ecs import count_valid, exact_shuffle, ExactConstrainedShuffle

def time_config(counts, caps, reps=5, seed=0):
    rng = random.Random(seed)
    times = []
    for _ in range(reps):
        t = time.perf_counter()
        w = exact_shuffle(counts, caps, rng=rng)
        times.append(time.perf_counter() - t)
    times.sort()
    med = times[len(times) // 2]
    # validate
    r = caps if caps is not None else [1]*len(counts)
    run = 0; last = None
    for x in w:
        if x == last: run += 1
        else: last, run = x, 1
        assert run <= r[x]
    assert Counter(w) == Counter({i: c for i, c in enumerate(counts) if c})
    return med

def rejection_prob(counts, caps):
    N = sum(counts)
    A = count_valid(counts, caps)
    num = A
    for n in counts: num *= factorial(n)
    return num / factorial(N)

def greedy_run(counts, caps, rng, mode="prop"):
    k = len(counts); rem = list(counts); out = []; last = None; run = 0
    while sum(rem) > 0:
        cand = []
        for c in range(k):
            if rem[c] == 0: continue
            if c == last and run >= caps[c]: continue
            cand.append(c)
        if not cand:
            return None  # dead end
        if mode == "prop":
            tot = sum(rem[c] for c in cand)
            u = rng.randrange(tot); acc = 0
            for c in cand:
                acc += rem[c]
                if u < acc: break
        else:  # uniform among allowed categories
            c = cand[rng.randrange(len(cand))]
        out.append(c); rem[c] -= 1
        if c == last: run += 1
        else: last, run = c, 1
    return tuple(out)

def greedy_stats(counts, caps, trials=40000, seed=1):
    rng = random.Random(seed)
    res = {}
    for mode in ("prop", "uniform"):
        freq = Counter(); dead = 0; ok = 0
        for _ in range(trials):
            w = greedy_run(counts, caps, rng, mode)
            if w is None: dead += 1
            else: freq[w] += 1; ok += 1
        # biased distribution over accepted words; TV distance to uniform on accepted support
        from test_ecs import brute_words
        valid = brute_words(tuple(counts), tuple(caps))
        tv = 0.0
        if ok:
            for w in valid:
                tv += abs(freq[w] / ok - 1.0 / len(valid))
            tv /= 2
        res[mode] = (dead / trials, tv, ok)
    return res

if __name__ == "__main__":
    print("== timing (median seconds per full shuffle; exact bigint reference) ==")
    configs = [
        ((5,5,5,5), None),
        ((6,6,6,6,6), None),
        ((5,)*8, None),
        ((6,)*10, None),
        ((5,)*12, None),
        ((10,)*10, None),
        ((5,)*20, None),
        ((10,)*15, None),
        ((25,12,12), None),      # tight boundary max = (N+1)/2
        ((6,)*10, (2,)*10),
    ]
    for counts, caps in configs:
        caps_eff = caps if caps is not None else [1]*len(counts)
        t = time_config(counts, caps, reps=3)
        N = sum(counts)
        print(f"N={N:3d} k={len(counts):2d} caps={'1' if caps is None else '2'} max={max(counts):2d}  median={t*1000:9.1f} ms")

    print("== rejection sampling survival probability P(valid) ==")
    for counts, caps in [((5,5,5,5), None), ((6,)*5, None), ((6,)*10, None), ((10,)*10, None), ((5,)*20, None), ((25,12,12), None)]:
        caps_eff = caps if caps is not None else [1]*len(counts)
        p = rejection_prob(counts, caps_eff)
        print(f"counts={counts}: P(valid)={p:.3e}  expected shuffles per success={1/p:,.1f}")

    print("== greedy baselines ==")
    for counts, caps in [((2,1,1), None), ((3,2,2), None), ((2,2,1,1), None), ((4,3,2,2), None), ((5,3,3,3), None), ((6,)*5, None)]:
        caps_eff = caps if caps is not None else [1]*len(counts)
        st = greedy_stats(counts, caps_eff, trials=20000)
        for mode, (dead, tv, ok) in st.items():
            print(f"counts={counts} mode={mode:7s}: dead-end={dead*100:6.2f}%  TV(greedy|accepted vs uniform)={tv:.3f}")
