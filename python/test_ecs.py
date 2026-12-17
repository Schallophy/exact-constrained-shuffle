"""Brute-force and statistical verification for smirnov_shuffle."""
import itertools, random, math
from collections import Counter
from functools import lru_cache
from ecs import count_valid, ExactConstrainedShuffle, exact_shuffle

@lru_cache(maxsize=None)
def brute_words(counts, caps):
    k = len(counts); res = []; cur = []
    def rec(rem, prev, run):
        if sum(rem) == 0:
            res.append(tuple(cur)); return
        for c in range(k):
            if rem[c] == 0: continue
            if c == prev:
                if run >= caps[c]: continue
                rem[c] -= 1; cur.append(c); rec(rem, c, run + 1); cur.pop(); rem[c] += 1
            else:
                rem[c] -= 1; cur.append(c); rec(rem, c, 1); cur.pop(); rem[c] += 1
    rec(list(counts), None, 0)
    return tuple(res)

def gen_contents(k, N):
    if k == 1:
        yield (N,); return
    for first in range(N + 1):
        for rest in gen_contents(k - 1, N - first):
            yield (first,) + rest

def seq_valid(seq, caps):
    run = 0; last = None
    for x in seq:
        if x == last: run += 1
        else: last, run = x, 1
        if run > caps[x]: return False
    return True

def test_counts():
    checked = 0
    for k in (2, 3, 4):
        for N in range(0, 8):
            if k == 4 and N > 6: continue
            for counts in gen_contents(k, N):
                for caps in itertools.product((1, 2), repeat=k):
                    bf = brute_words(counts, caps)
                    cv = count_valid(counts, caps)
                    assert cv == len(bf), ("count mismatch", counts, caps, cv, len(bf))
                    crit = all(counts[i] <= caps[i] * (N - counts[i] + 1) for i in range(k))
                    assert (cv > 0) == crit, ("feasibility mismatch", counts, caps, cv, crit)
                    checked += 1
    print(f"count test: {checked} (counts,caps) cases match brute force; feasibility criterion holds")

def test_weights_vs_bruteforce():
    checked_states = 0; checked_pairs = 0
    cases = [((2,1,1), (1,1,1)), ((2,2,1), (1,1,1)), ((3,1,1), (1,1,1)), ((2,2,2), (1,1,1)),
             ((3,2,1), (1,1,1)), ((2,2,1,1), (1,1,1,1)), ((2,2,2), (2,2,2)), ((3,1,2), (2,1,2)),
             ((1,1,1), (2,2,2)), ((4,2,2), (2,2,2))]
    for counts, caps in cases:
        k = len(counts)
        words = brute_words(counts, caps)
        states = {(tuple(counts), None, 0)}
        for w in words:
            rem = list(counts); run = 0; prev = None
            for c in w:
                rem[c] -= 1
                if c == prev: run += 1
                else: prev, run = c, 1
                states.add((tuple(rem), prev, run))
        for p in range(k):
            states.add((tuple(counts), p, 1))
        for m, prev, ell in states:
            if prev is None:
                S = ExactConstrainedShuffle(m, caps)
            else:
                S = ExactConstrainedShuffle(m, caps, previous=prev, previous_run=ell)
            weights, Z = S.weights()
            prefix = ((prev,) * ell,) if prev is not None else ((),)
            prefix_t = ((prev,) * ell) if prev is not None else ()
            bf = brute_words(m, caps)
            for c in range(k):
                cnt = 0
                for w in bf:
                    if w and w[0] == c and seq_valid(prefix_t + w, caps):
                        cnt += 1
                assert weights[c] == cnt, ("weight mismatch", m, caps, prev, ell, c, weights[c], cnt)
                checked_pairs += 1
            checked_states += 1
    print(f"weight test: {checked_states} states, {checked_pairs} (state,candidate) pairs match brute force completions")

def chi2_test(freq, allowed, trials, label):
    exp = trials / len(allowed)
    chi2 = sum((freq[w] - exp) ** 2 / exp for w in allowed)
    df = len(allowed) - 1
    thr = df + 4.5 * math.sqrt(2 * df) + 20
    print(f"{label}: allowed={len(allowed)} trials={trials} chi2={chi2:.1f} df={df} (threshold~{thr:.0f})")
    assert chi2 < thr, (chi2, df)
    extra = set(freq) - set(allowed)
    assert not extra, extra

def test_continuation():
    rng = random.Random(7)
    trials = 20000
    # r=1, external previous track
    counts = (2, 2, 1); caps = (1, 1, 1)
    freq = Counter()
    for _ in range(trials):
        w = tuple(exact_shuffle(counts, caps, previous=0, rng=rng))
        assert w[0] != 0
        freq[w] += 1
    allowed = [w for w in brute_words(counts, caps) if w[0] != 0]
    chi2_test(freq, allowed, trials, "continuation r=1 prev=0")

    # run cap 2 with trailing run 1 or 2 (previous category is also in counts)
    for ell in (1, 2):
        counts = (3, 2, 1); caps = (2, 2, 1)
        freq = Counter()
        for _ in range(trials):
            w = tuple(exact_shuffle(counts, caps, previous=0, previous_run=ell, rng=rng))
            seq = (0,) * ell + w
            assert seq_valid(seq, caps), (seq,)
            freq[w] += 1
        allowed = [w for w in brute_words(counts, caps) if seq_valid((0,) * ell + w, caps)]
        chi2_test(freq, allowed, trials, f"continuation cap=2 ell={ell}")

def test_uniformity():
    rng = random.Random(12345)
    cases = [((2, 2, 1), (1, 1, 1), 20000),
             ((3, 1, 1), (1, 1, 1), 12000),
             ((2, 2, 2), (1, 1, 1), 30000),
             ((2, 2, 1, 1), (1, 1, 1, 1), 40000),
             ((3, 2, 1), (2, 2, 1), 25000),
             ((3, 3), (2, 2), 20000)]
    for counts, caps, trials in cases:
        words = brute_words(counts, caps)
        idx = {w: i for i, w in enumerate(words)}
        freq = Counter()
        for _ in range(trials):
            w = tuple(exact_shuffle(counts, caps, rng=rng))
            assert w in idx, (w, counts, caps)
            freq[w] += 1
        chi2_test(freq, words, trials, f"uniformity counts={counts} caps={caps}")

def test_extra():
    rng = random.Random(5)
    from math import comb as _comb
    # boundary instance: max count == (N+1)/2 forces alternation
    assert count_valid((25, 12, 12)) == _comb(24, 12) == 2704156
    for _ in range(100):
        w = exact_shuffle((25, 12, 12), rng=rng)
        assert all(w[2 * i] == 0 for i in range(25)) and all(w[2 * i + 1] != 0 for i in range(24))
    # boundary instance small enough to test uniformity exactly
    counts = (7, 3, 3)
    bf = brute_words(counts, (1, 1, 1))
    assert count_valid(counts) == len(bf) == 20
    trials = 20000
    freq = Counter(tuple(exact_shuffle(counts, rng=rng)) for _ in range(trials))
    assert set(freq) <= set(bf)
    chi2_test(freq, bf, trials, "boundary uniformity (7,3,3)")
    # distinct counts
    counts = (1, 2, 3)
    bf = brute_words(counts, (1, 1, 1))
    assert count_valid(counts) == len(bf) == 10
    freq = Counter(tuple(exact_shuffle(counts, rng=rng)) for _ in range(20000))
    assert set(freq) <= set(bf)
    chi2_test(freq, bf, 20000, "uniformity distinct counts (1,2,3)")
    # infeasible raises
    try:
        exact_shuffle((3, 1))
        raise AssertionError("should have raised")
    except ValueError:
        pass
    assert count_valid((5, 1), (2, 2)) == 0 and count_valid((4, 1), (2, 2)) == 1
    print("extra tests passed (boundary (25,12,12)/(7,3,3), distinct counts, infeasibility)")

if __name__ == "__main__":
    test_counts()
    test_weights_vs_bruteforce()
    test_continuation()
    test_uniformity()
    test_extra()
    print("ALL TESTS PASSED")
